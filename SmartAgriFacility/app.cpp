/*
 * app.cpp  -  users, login and all CLI screens
 * (see app.h for what each part does)
 * 
 * Screen rules (the same in every screen):
 *   - a screen starts with showSubHeader(TITLE)
 *   - information as aligned  "name : value"  lines
 *   - slow work shows  "[....] Saving account ... done"
 *   - every action ends with ONE result line: [ OK ] / [FAIL] / [WARN] / [INFO]
 *   - the menu that started it then shows "Send any key to continue"
 *   - in every menu, 0 = Back
 */
#include "app.h"

// #####################################################################
//  USERS
// #####################################################################
/*
 * users.cpp  -  user accounts (data only, no screens)
 */


static const uint8_t USER_USED = 0xA5;

static UserCache     uCache[MAX_USERS];
static uint8_t       uFails[MAX_USERS];
static unsigned long uLockedAt[MAX_USERS];
static bool          uLocked[MAX_USERS];

// ---- security questions ----
static const char Q0[] PROGMEM = "Name of your first school?";
static const char Q1[] PROGMEM = "Your favourite food?";
static const char Q2[] PROGMEM = "City where you were born?";
static const char Q3[] PROGMEM = "Name of your first pet?";
static const char Q4[] PROGMEM = "Your best friend's name?";
static const char *const QUESTIONS[] PROGMEM = { Q0, Q1, Q2, Q3, Q4 };
static const uint8_t QUESTION_COUNT = sizeof(QUESTIONS) / sizeof(QUESTIONS[0]);

uint8_t questionCount() { return QUESTION_COUNT; }
const __FlashStringHelper *questionText(uint8_t q) {
  if (q >= QUESTION_COUNT) q = 0;
  return (const __FlashStringHelper *)pgm_read_ptr(&QUESTIONS[q]);
}

// =====================================================================
//  Helpers
// =====================================================================
static uint16_t usersAddr(uint8_t idx) { return EE_USERS_ADDR + (uint16_t)idx * EE_USER_SIZE; }

static uint8_t usersChecksum(const UserRecord &r) {
  const uint8_t *p = (const uint8_t *)&r;
  uint8_t crc = 0x5A;
  for (uint8_t i = 0; i < sizeof(UserRecord) - 1; i++) {      // CRC-8
    crc ^= p[i];
    for (uint8_t b = 0; b < 8; b++) crc = (crc & 0x80) ? (crc << 1) ^ 0x07 : (crc << 1);
  }
  return crc;
}

static void usersLoad(uint8_t idx, UserRecord &r) { storageRead(usersAddr(idx), &r, sizeof r); }

static void usersSave(uint8_t idx, UserRecord &r) {
  r.check = usersChecksum(r);
  storageWrite(usersAddr(idx), &r, sizeof r);
  uCache[idx].used = (r.used == USER_USED);
  uCache[idx].role = r.role;
  memcpy(uCache[idx].name, r.name, sizeof r.name);
  uCache[idx].question = r.question;
}

static char usersLower(char c) { return (c >= 'A' && c <= 'Z') ? c + 32 : c; }

static bool usersSameName(const char *a, const char *b) {
  while (*a && *b) { if (usersLower(*a++) != usersLower(*b++)) return false; }
  return *a == *b;
}

// answers: lower case, single spaces, so "  Dhaka " == "dhaka"
static void usersNormalizeAnswer(const char *in, char *out, uint8_t size) {
  uint8_t n = 0;
  bool space = false;
  while (*in == ' ') in++;
  for (; *in && n < size - 1; in++) {
    if (*in == ' ') { space = true; continue; }
    if (space && n > 0 && n < size - 1) out[n++] = ' ';
    space = false;
    if (n < size - 1) out[n++] = usersLower(*in);
  }
  out[n] = '\0';
}

// =====================================================================
//  Start-up
// =====================================================================
void usersBegin() {
  for (uint8_t i = 0; i < MAX_USERS; i++) {
    UserRecord r;
    usersLoad(i, r);
    uFails[i] = 0;
    uLocked[i] = false;
    memset(&uCache[i], 0, sizeof uCache[i]);
    if (r.used != USER_USED) continue;

    if (r.check != usersChecksum(r) || r.name[USERNAME_MAX] != '\0') {
      char slot[10];
      snprintf_P(slot, sizeof slot, PSTR("slot %u"), i + 1);
      memset(&r, 0, sizeof r);
      usersSave(i, r);                          // remove the damaged record
      logEvent(LOG_USER_DAMAGED, slot);
      continue;
    }
    uCache[i].used = true;
    uCache[i].role = r.role;
    memcpy(uCache[i].name, r.name, sizeof r.name);
    uCache[i].question = r.question;
  }
}

// =====================================================================
//  Reading
// =====================================================================
uint8_t usersCount() {
  uint8_t n = 0;
  for (uint8_t i = 0; i < MAX_USERS; i++) if (uCache[i].used) n++;
  return n;
}

uint8_t usersAdminCount() {
  uint8_t n = 0;
  for (uint8_t i = 0; i < MAX_USERS; i++) if (uCache[i].used && uCache[i].role == ROLE_ADMIN) n++;
  return n;
}

bool userExists(uint8_t idx)        { return idx < MAX_USERS && uCache[idx].used; }
const char *userName(uint8_t idx)   { return userExists(idx) ? uCache[idx].name : ""; }
Role userRole(uint8_t idx)          { return userExists(idx) ? (Role)uCache[idx].role : ROLE_USER; }
uint8_t userQuestion(uint8_t idx)   { return userExists(idx) ? uCache[idx].question : 0; }

int8_t userFind(const char *name) {
  for (uint8_t i = 0; i < MAX_USERS; i++)
    if (uCache[i].used && usersSameName(uCache[i].name, name)) return i;
  return -1;
}

// =====================================================================
//  Checks
// =====================================================================
bool userCheckPassword(uint8_t idx, const char *password) {
  if (!userExists(idx)) return false;
  UserRecord r;
  usersLoad(idx, r);
  uint8_t h[32];
  secretHash(r.salt, 'P', password, h);
  bool ok = secretSame(h, r.passHash);
  memset(h, 0, sizeof h);
  return ok;
}

bool userCheckAnswer(uint8_t idx, const char *answer) {
  if (!userExists(idx)) return false;
  UserRecord r;
  usersLoad(idx, r);
  char norm[ANSWER_MAX + 1];
  usersNormalizeAnswer(answer, norm, sizeof norm);
  uint8_t h[32];
  secretHash(r.salt, 'A', norm, h);
  bool ok = secretSame(h, r.answerHash);
  memset(norm, 0, sizeof norm);
  return ok;
}

const __FlashStringHelper *passwordProblem(const char *password, const char *name) {
  size_t len = strlen(password);
  if (len < PASSWORD_MIN) return F("Password is too short.");
  if (len > PASSWORD_MAX) return F("Password is too long.");
  bool letter = false, digit = false;
  for (const char *p = password; *p; p++) {
    if ((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z')) letter = true;
    if (*p >= '0' && *p <= '9') digit = true;
    if (*p == ' ') return F("Password cannot contain spaces.");
  }
  if (!letter || !digit) return F("Password needs at least one letter and one digit.");
  if (name && usersSameName(password, name)) return F("Password cannot be the same as the username.");
  return nullptr;
}

// =====================================================================
//  Changes
// =====================================================================
int8_t userCreate(const char *name, const char *password, Role role, uint8_t question, const char *answer) {
  if (userFind(name) >= 0) return -1;
  int8_t idx = -1;
  for (uint8_t i = 0; i < MAX_USERS; i++) if (!uCache[i].used) { idx = i; break; }
  if (idx < 0) return -1;

  UserRecord r;
  memset(&r, 0, sizeof r);
  r.used = USER_USED;
  r.role = role;
  strncpy(r.name, name, USERNAME_MAX);
  secretMakeSalt(r.salt, storageBootCount());
  secretHash(r.salt, 'P', password, r.passHash);
  r.question = question < QUESTION_COUNT ? question : 0;
  char norm[ANSWER_MAX + 1];
  usersNormalizeAnswer(answer, norm, sizeof norm);
  secretHash(r.salt, 'A', norm, r.answerHash);
  memset(norm, 0, sizeof norm);
  usersSave(idx, r);
  uFails[idx] = 0;
  uLocked[idx] = false;
  return idx;
}

// The salt stays the same (the security answer hash depends on it).
bool userSetPassword(uint8_t idx, const char *password) {
  if (!userExists(idx)) return false;
  UserRecord r;
  usersLoad(idx, r);
  secretHash(r.salt, 'P', password, r.passHash);
  usersSave(idx, r);
  userClearFails(idx);
  return true;
}

bool userSetQuestion(uint8_t idx, uint8_t question, const char *answer) {
  if (!userExists(idx) || question >= QUESTION_COUNT) return false;
  UserRecord r;
  usersLoad(idx, r);
  r.question = question;
  char norm[ANSWER_MAX + 1];
  usersNormalizeAnswer(answer, norm, sizeof norm);
  secretHash(r.salt, 'A', norm, r.answerHash);
  memset(norm, 0, sizeof norm);
  usersSave(idx, r);
  return true;
}

bool userSetRole(uint8_t idx, Role role) {
  if (!userExists(idx)) return false;
  UserRecord r;
  usersLoad(idx, r);
  r.role = role;
  usersSave(idx, r);
  return true;
}

bool userDelete(uint8_t idx) {
  if (!userExists(idx)) return false;
  UserRecord r;
  memset(&r, 0, sizeof r);
  usersSave(idx, r);
  uFails[idx] = 0;
  uLocked[idx] = false;
  return true;
}

void usersEraseAll() {
  for (uint8_t i = 0; i < MAX_USERS; i++) {
    memset(&uCache[i], 0, sizeof uCache[i]);
    uFails[i] = 0;
    uLocked[i] = false;
  }
  storageFill(EE_USERS_ADDR, 0x00, MAX_USERS * EE_USER_SIZE);
}

// =====================================================================
//  Wrong-password lock
// =====================================================================
bool userIsLocked(uint8_t idx) {
  if (idx >= MAX_USERS || !uLocked[idx]) return false;
  if (msSince(uLockedAt[idx]) >= LOGIN_LOCK_MS) {   // lock time is over
    uLocked[idx] = false;
    uFails[idx] = 0;
    return false;
  }
  return true;
}

unsigned long userLockSecondsLeft(uint8_t idx) {
  if (!userIsLocked(idx)) return 0;
  return (LOGIN_LOCK_MS - (msSince(uLockedAt[idx])) + 999) / 1000;
}

bool userAddFail(uint8_t idx) {
  if (idx >= MAX_USERS) return false;
  if (uFails[idx] < 255) uFails[idx]++;
  if (uFails[idx] >= LOGIN_MAX_TRIES) {
    uLocked[idx] = true;
    uLockedAt[idx] = millis();
    return true;
  }
  return false;
}

void userClearFails(uint8_t idx) {
  if (idx >= MAX_USERS) return;
  uFails[idx] = 0;
  uLocked[idx] = false;
}

uint8_t userTriesLeft(uint8_t idx) {
  if (idx >= MAX_USERS || uFails[idx] >= LOGIN_MAX_TRIES) return 0;
  return LOGIN_MAX_TRIES - uFails[idx];
}

// #####################################################################
//  SESSION
// #####################################################################
/*
 * session.cpp  -  who is logged in
 */

static bool          sesActive = false;
static uint8_t       sesUser = 0;
static unsigned long sesLoginAt = 0;
static unsigned long sesLastActivity = 0;

void sessionStart(uint8_t userIdx) {
  sesActive = true;
  sesUser = userIdx;
  sesLoginAt = millis();
  sesLastActivity = sesLoginAt;
  logEvent(LOG_LOGIN, userName(userIdx));
}

void sessionEnd() {
  if (!sesActive) return;
  logEvent(LOG_LOGOUT, userName(sesUser));
  sesActive = false;
}

bool sessionActive() {
  if (!sesActive) return false;
  if (!userExists(sesUser)) {                   // account was removed
    sesActive = false;
    return false;
  }
  if (msSince(sesLastActivity) >= SESSION_TIMEOUT_MS) {
    logEvent(LOG_AUTO_LOGOUT, userName(sesUser));
    sesActive = false;
    Serial.println();
    printWarn(F("You were logged out: no activity for 5 minutes."));
    return false;
  }
  return true;
}

void sessionTouch() { if (sesActive) sesLastActivity = millis(); }

int8_t      sessionUser()    { return sessionActive() ? (int8_t)sesUser : -1; }
const char *sessionName()    { return sessionActive() ? userName(sesUser) : ""; }
bool        sessionIsAdmin() { return sessionActive() && userRole(sesUser) == ROLE_ADMIN; }

bool requireLogin() {
  if (!sessionActive()) {
    printError(F("Please log in first."));
    return false;
  }
  sessionTouch();
  return true;
}

bool requireAdmin() {
  if (!requireLogin()) return false;
  if (userRole(sesUser) != ROLE_ADMIN) {
    printError(F("Only an ADMIN can do this."));
    return false;
  }
  return true;
}

void sessionShowInfo() {
  if (!sessionActive()) { printInfo(F("Nobody is logged in.")); return; }
  char t[12];
  printKeyValue(F("User"), userName(sesUser));
  printKeyValue(F("Role"), userRole(sesUser) == ROLE_ADMIN ? F("ADMIN") : F("USER"));
  formatDuration(t, sesLoginAt / 1000UL);
  printKeyValue(F("Logged in at"), t);
  formatDuration(t, msSince(sesLoginAt) / 1000UL);
  printKeyValue(F("Session time"), t);
  unsigned long idle = msSince(sesLastActivity);
  unsigned long left = idle >= SESSION_TIMEOUT_MS ? 0 : SESSION_TIMEOUT_MS - idle;
  formatDuration(t, left / 1000UL);
  printKeyValue(F("Auto logout in"), t);
}

// #####################################################################
//  AUTH
// #####################################################################
/*
 * auth.cpp  -  account screens
 * ---------------------------------------------------------------------
 *  Screen rules (same in every screen file):
 *    - a screen starts with showSubHeader(TITLE)
 *    - information as aligned  "name : value"  lines
 *    - slow work shows  "[....] Saving account ... done"
 *    - every action ends with ONE result line: [ OK ] / [FAIL] / [WARN] / [INFO]
 *    - the MENU that started the action then shows "Send any key to continue"
 *    - in every menu, 0 = Back
 */

// =====================================================================
//  Small helpers used by several screens
// =====================================================================
static void authWipe(char *buf, uint8_t size) { memset(buf, 0, size); }

// asks for a new password twice and checks the rules
static bool authAskNewPassword(const char *name, char *pw) {
  char again[PASSWORD_MAX + 1];
  printInfo(F("Password: 6-20 characters, at least one letter and one digit."));
  while (true) {
    if (!readPassword(F("New password: "), pw, PASSWORD_MAX + 1, 1)) return false;
    const __FlashStringHelper *problem = passwordProblem(pw, name);
    if (problem) { printError(problem); continue; }
    if (!readPassword(F("Enter the password again: "), again, sizeof again, 1)) {
      authWipe(pw, PASSWORD_MAX + 1);
      return false;
    }
    bool same = strcmp(pw, again) == 0;
    authWipe(again, sizeof again);
    if (same) return true;
    printError(F("The two passwords are different. Enter the new password again."));
  }
}

// choose a security question and type the answer
static bool authAskQuestion(uint8_t &question, char *answer) {
  printInfo(F("Choose a security question (used if you forget the password):"));
  for (uint8_t i = 0; i < questionCount(); i++) printMenuItem(i + 1, questionText(i));
  int c = readMenuChoice(1, questionCount());
  if (c < 0) return false;
  question = c - 1;
  printKeyValue(F("Question"), questionText(question));
  return readText(F("Answer: "), answer, ANSWER_MAX + 1, 2);
}

static bool authAskUsername(char *name) {
  return readText(F("Username: "), name, USERNAME_MAX + 1, USERNAME_MIN, TXT_NAME);
}

static void authListUsers() {
  Serial.print(F("  "));
  printPadded(F("NO"), 5);
  printPadded(F("USERNAME"), 18);
  printPadded(F("ROLE"), 8);
  Serial.println(F("STATUS"));
  Serial.print(F("  "));
  printRepeat('-', CLI_WIDTH - 2);
  Serial.println();
  for (uint8_t i = 0; i < MAX_USERS; i++) {
    if (!userExists(i)) continue;
    char no[6];
    snprintf_P(no, sizeof no, PSTR("%u"), i + 1);
    Serial.print(F("  "));
    printPadded(no, 5);
    printPadded(userName(i), 18);
    printPadded(userRole(i) == ROLE_ADMIN ? F("ADMIN") : F("USER"), 8);
    if (sessionUser() == (int8_t)i) Serial.print(F("you "));
    if (userIsLocked(i))            Serial.print(F("LOCKED"));
    Serial.println();
  }
  char line[8];
  snprintf_P(line, sizeof line, PSTR("%u / %u"), usersCount(), MAX_USERS);
  printKeyValue(F("Accounts"), line);
}

static int8_t authPickUser() {
  authListUsers();
  Serial.println();
  int n;
  if (!readInt(F("User number (0 = cancel): "), n, 0, MAX_USERS)) return -1;
  if (n == 0) { printInfo(F("Cancelled.")); return -1; }
  if (!userExists(n - 1)) { printError(F("No user with that number.")); return -1; }
  return n - 1;
}

static void authPrintLocked(int8_t idx) {
  char msg[48];
  snprintf_P(msg, sizeof msg, PSTR("Account locked. Try again in %lu s."), userLockSecondsLeft(idx));
  printError(msg);
}

// create an account; role is chosen by the caller
static void authCreateAccount(Role role) {
  if (usersCount() >= MAX_USERS) {
    printError(F("No space for more accounts (maximum reached)."));
    return;
  }
  char name[USERNAME_MAX + 1], pw[PASSWORD_MAX + 1], answer[ANSWER_MAX + 1];
  uint8_t question;

  printInfo(F("Username: 3-15 letters, digits or _"));
  while (true) {
    if (!authAskUsername(name)) return;
    if (userFind(name) < 0) break;
    printError(F("That username is already taken. Enter another one."));
  }
  if (!authAskNewPassword(name, pw)) return;
  if (!authAskQuestion(question, answer)) { authWipe(pw, sizeof pw); return; }

  workStart(F("Saving account"));
  int8_t idx = userCreate(name, pw, role, question, answer);
  workDone(idx >= 0);
  authWipe(pw, sizeof pw);
  authWipe(answer, sizeof answer);
  if (idx < 0) { printError(F("Could not save the account.")); return; }

  logEvent(LOG_REGISTER, name);
  printOk(role == ROLE_ADMIN ? F("ADMIN account created. You can log in now.")
                             : F("Account created. You can log in now."));
}

// =====================================================================
//  Screens for everyone
// =====================================================================
// Simulator: an empty EEPROM gets a test ADMIN (see SIMULATOR_TEST_ACCOUNT in config.h)
bool authCreateTestAccount() {
#if SIMULATOR_TEST_ACCOUNT
  if (usersCount() > 0) return false;
  if (userCreate(TEST_ADMIN_NAME, TEST_ADMIN_PASSWORD, ROLE_ADMIN, 0, "test") < 0) return false;
  logEvent(LOG_REGISTER, TEST_ADMIN_NAME);
  printWarn(F("Test account created:  admin / admin123  (ADMIN)"));
  printWarn(F("Set SIMULATOR_TEST_ACCOUNT to 0 in config.h for real use."));
  return true;
#else
  return false;
#endif
}

void screenFirstSetup() {
  showSubHeader(F("FIRST SETUP"));
  printInfo(F("No accounts yet. Create the first account."));
  printInfo(F("It will be the ADMIN (can manage all users)."));
  authCreateAccount(ROLE_ADMIN);
}

void screenRegister() {
  showSubHeader(F("CREATE ACCOUNT"));
  authCreateAccount(ROLE_USER);
}

void screenLogin() {
  showSubHeader(F("LOGIN"));
  char name[USERNAME_MAX + 1], pw[PASSWORD_MAX + 1];
  if (!authAskUsername(name)) return;

  int8_t idx = userFind(name);
  if (idx >= 0 && userIsLocked(idx)) { authPrintLocked(idx); return; }
  if (!readPassword(F("Password: "), pw, sizeof pw, 1)) return;

  workStart(F("Checking password"));
  bool ok = idx >= 0 && userCheckPassword(idx, pw);
  workDone(true);
  authWipe(pw, sizeof pw);

  if (ok) {
    userClearFails(idx);
    sessionStart(idx);
    char msg[40];
    snprintf_P(msg, sizeof msg, PSTR("Welcome, %s!"), userName(idx));
    printOk(msg);
    return;
  }

  if (idx < 0) {
    logEvent(LOG_UNKNOWN_USER, name);
  } else {
    logEvent(LOG_LOGIN_FAIL, userName(idx));
    if (userAddFail(idx)) {
      logEvent(LOG_LOCKED, userName(idx));
      printError(F("Too many wrong passwords. Account locked for 60 s."));
      return;
    }
  }
  printError(F("Wrong username or password."));      // same message: does not reveal names
}

void screenForgotPassword() {
  showSubHeader(F("FORGOT PASSWORD"));
  char name[USERNAME_MAX + 1], answer[ANSWER_MAX + 1], pw[PASSWORD_MAX + 1];
  if (!authAskUsername(name)) return;
  int8_t idx = userFind(name);
  if (idx < 0) { printError(F("No account with that username.")); return; }
  if (userIsLocked(idx)) { authPrintLocked(idx); return; }

  printKeyValue(F("Question"), questionText(userQuestion(idx)));
  if (!readText(F("Answer: "), answer, sizeof answer, 1)) return;

  workStart(F("Checking answer"));
  bool ok = userCheckAnswer(idx, answer);
  workDone(true);
  authWipe(answer, sizeof answer);
  if (!ok) {
    logEvent(LOG_ANSWER_FAIL, userName(idx));
    if (userAddFail(idx)) {
      logEvent(LOG_LOCKED, userName(idx));
      printError(F("Too many wrong answers. Account locked for 60 s."));
    } else {
      printError(F("Wrong answer."));
    }
    return;
  }

  printInfo(F("Correct answer. Choose a new password."));
  if (!authAskNewPassword(userName(idx), pw)) return;
  workStart(F("Saving password"));
  userSetPassword(idx, pw);
  workDone(true);
  authWipe(pw, sizeof pw);
  logEvent(LOG_PW_FORGOT, userName(idx));
  printOk(F("Password changed. You can log in now."));
}

// =====================================================================
//  My account (logged in)
// =====================================================================
// asks for the current password; 3 wrong answers -> locked + logged out
static bool authConfirmPassword() {
  int8_t me = sessionUser();
  if (me < 0) return false;
  char pw[PASSWORD_MAX + 1];
  if (!readPassword(F("Your current password: "), pw, sizeof pw, 1)) return false;
  workStart(F("Checking password"));
  bool ok = userCheckPassword(me, pw);
  workDone(true);
  authWipe(pw, sizeof pw);
  if (ok) { userClearFails(me); return true; }

  logEvent(LOG_LOGIN_FAIL, userName(me));
  if (userAddFail(me)) {
    logEvent(LOG_LOCKED, userName(me));
    printError(F("Too many wrong passwords. Logged out, account locked for 60 s."));
    sessionEnd();
  } else {
    printError(F("Wrong password."));
  }
  return false;
}

static void authChangePassword() {
  if (!requireLogin()) return;
  showSubHeader(F("CHANGE PASSWORD"));
  if (!authConfirmPassword()) return;
  int8_t me = sessionUser();
  char pw[PASSWORD_MAX + 1];
  if (!authAskNewPassword(userName(me), pw)) return;
  workStart(F("Saving password"));
  userSetPassword(me, pw);
  workDone(true);
  authWipe(pw, sizeof pw);
  logEvent(LOG_PW_CHANGED, userName(me));
  printOk(F("Password changed."));
}

static void authChangeQuestion() {
  if (!requireLogin()) return;
  showSubHeader(F("CHANGE SECURITY QUESTION"));
  if (!authConfirmPassword()) return;
  uint8_t q;
  char answer[ANSWER_MAX + 1];
  if (!authAskQuestion(q, answer)) return;
  workStart(F("Saving"));
  int8_t me = sessionUser();
  userSetQuestion(me, q, answer);
  workDone(true);
  authWipe(answer, sizeof answer);
  logEvent(LOG_QUESTION_CHANGED, userName(me));
  printOk(F("Security question changed."));
}

static void authSessionInfo() {
  if (!requireLogin()) return;
  showSubHeader(F("SESSION INFO"));
  sessionShowInfo();
}

void screenMyAccount() {
  if (!requireLogin()) return;
  while (sessionActive()) {
    showSubHeader(F("MY ACCOUNT"));
    printKeyValue(F("User"), sessionName());
    printKeyValue(F("Role"), sessionIsAdmin() ? F("ADMIN") : F("USER"));
    Serial.println();
    printMenuItem(1, F("Session info"));
    printMenuItem(2, F("Change password"));
    printMenuItem(3, F("Change security question"));
    printMenuItem(0, F("Back"));
    int c = readMenuChoice(0, 3, true);
    if (c <= 0) return;
    if (c == 1) authSessionInfo();
    if (c == 2) authChangePassword();
    if (c == 3) authChangeQuestion();
    pauseScreen();
  }
}

void screenActivityLog() {
  if (!requireLogin()) return;
  while (sessionActive()) {
    showSubHeader(F("ACTIVITY LOG"));
    printKeyValue(F("RUN #"), F("how many times the system was switched on"));
    Serial.println();
    printMenuItem(1, F("Recent events"), F("since power-on"));
    printMenuItem(2, F("Saved events"), F("ADMIN, kept after power-off"));
    printMenuItem(0, F("Back"));
    int c = readMenuChoice(0, 2, true);
    if (c <= 0) return;
    if (c == 1 && requireLogin()) { showSubHeader(F("RECENT EVENTS (NEWEST FIRST)")); logShowRecent(); }
    if (c == 2 && requireAdmin()) { showSubHeader(F("SAVED EVENTS (NEWEST FIRST)"));  logShowSaved(); }
    pauseScreen();
  }
}

// =====================================================================
//  User management (ADMIN)
// =====================================================================
static void authAdminList() {
  if (!requireAdmin()) return;
  showSubHeader(F("USERS"));
  authListUsers();
}

static void authAdminDelete() {
  if (!requireAdmin()) return;
  showSubHeader(F("DELETE USER"));
  int8_t idx = authPickUser();
  if (idx < 0) return;
  if (idx == sessionUser()) { printError(F("You cannot delete your own account.")); return; }
  if (userRole(idx) == ROLE_ADMIN && usersAdminCount() <= 1) {
    printError(F("Cannot delete the last ADMIN."));
    return;
  }
  char name[USERNAME_MAX + 1];
  strcpy(name, userName(idx));
  printKeyValue(F("Delete user"), name);
  bool yes;
  if (!readYesNo(F("Delete this user for ever?"), yes)) return;
  if (!yes) { printInfo(F("Nothing deleted.")); return; }
  workStart(F("Deleting"));
  userDelete(idx);
  workDone(true);
  logEvent(LOG_USER_DELETED, name);
  printOk(F("User deleted."));
}

static void authAdminResetPassword() {
  if (!requireAdmin()) return;
  showSubHeader(F("RESET A USER'S PASSWORD"));
  int8_t idx = authPickUser();
  if (idx < 0) return;
  char pw[PASSWORD_MAX + 1];
  printKeyValue(F("Password for"), userName(idx));
  if (!authAskNewPassword(userName(idx), pw)) return;
  workStart(F("Saving password"));
  userSetPassword(idx, pw);                     // also unlocks the account
  workDone(true);
  authWipe(pw, sizeof pw);
  logEvent(LOG_PW_RESET_ADMIN, userName(idx));
  printOk(F("Password reset. Tell the user the new password."));
}

static void authAdminChangeRole() {
  if (!requireAdmin()) return;
  showSubHeader(F("CHANGE ROLE"));
  int8_t idx = authPickUser();
  if (idx < 0) return;
  bool toAdmin = userRole(idx) != ROLE_ADMIN;
  if (!toAdmin && usersAdminCount() <= 1) {
    printError(F("Cannot remove the last ADMIN."));
    return;
  }
  printKeyValue(F("User"), userName(idx));
  printKeyValue(F("Change"), toAdmin ? F("USER -> ADMIN") : F("ADMIN -> USER"));
  bool yes;
  if (!readYesNo(F("Change the role?"), yes)) return;
  if (!yes) { printInfo(F("Nothing changed.")); return; }
  workStart(F("Saving"));
  userSetRole(idx, toAdmin ? ROLE_ADMIN : ROLE_USER);
  workDone(true);
  logEvent(LOG_ROLE_CHANGED, userName(idx));
  printOk(F("Role changed."));
}

static void authAdminAddUser() {
  if (!requireAdmin()) return;
  showSubHeader(F("ADD USER"));
  bool admin;
  if (!readYesNo(F("Make this user an ADMIN?"), admin)) return;
  authCreateAccount(admin ? ROLE_ADMIN : ROLE_USER);
}

static void authAdminFactoryReset() {
  if (!requireAdmin()) return;
  showSubHeader(F("FACTORY RESET"));
  printWarn(F("This deletes ALL accounts, the saved activity log,"));
  printWarn(F("all settings and the door code (back to 1234)."));
  char word[8];
  if (!readText(F("Type RESET to continue: "), word, sizeof word, 1)) return;
  if (strcmp(word, "RESET") != 0) { printInfo(F("Cancelled. Nothing was deleted.")); return; }
  if (!authConfirmPassword()) return;

  workStart(F("Erasing"));
  usersEraseAll();
  logClearAll();
  doorResetCode();                              // keypad code back to the default
  settingsReset();                              // settings back to config.h values
  workDone(true);
  logEvent(LOG_FACTORY_RESET);
  printOk(F("Factory reset done. Everyone is logged out."));
}

void screenUserManagement() {
  if (!requireAdmin()) return;
  while (sessionIsAdmin()) {
    showSubHeader(F("USER MANAGEMENT (ADMIN)"));
    char line[8];
    snprintf_P(line, sizeof line, PSTR("%u / %u"), usersCount(), MAX_USERS);
    printKeyValue(F("Accounts"), line);
    Serial.println();
    printMenuItem(1, F("List users"));
    printMenuItem(2, F("Add user"));
    printMenuItem(3, F("Delete user"));
    printMenuItem(4, F("Reset a user's password"));
    printMenuItem(5, F("Change role"), F("USER <-> ADMIN"));
    printMenuItem(6, F("Factory reset"), F("erase everything"));
    printMenuItem(0, F("Back"));
    int c = readMenuChoice(0, 6, true);
    if (c <= 0) return;
    switch (c) {
      case 1: authAdminList();          break;
      case 2: authAdminAddUser();       break;
      case 3: authAdminDelete();        break;
      case 4: authAdminResetPassword(); break;
      case 5: authAdminChangeRole();    break;
      case 6: authAdminFactoryReset();  break;
    }
    pauseScreen();
    if (usersCount() == 0) return;              // after factory reset
  }
  if (sessionActive() && !sessionIsAdmin()) printInfo(F("You are not an ADMIN any more."));
}

// #####################################################################
//  MENU
// #####################################################################
/*
 * menu.cpp  -  welcome menu and main menu
 */

void menuShowTitle() {
  showMainHeader(F("SMART AGRICULTURAL FACILITY"), F("MANAGEMENT SYSTEM"));
}

static void menuClear() {
  clearScreen();
  menuShowTitle();
}

static const __FlashStringHelper *menuClearNote() {
  return CLI_REAL_CLEAR ? F("") : F("scrolls old text away");
}

// ---------------------------------------------------------------------
//  Not logged in
// ---------------------------------------------------------------------
static void menuGuest() {
  showSubHeader(F("WELCOME"));
  printKeyValue(F("Logged in"), F("no"));
  Serial.println();
  printMenuItem(1, F("Login"));
  printMenuItem(2, F("Create account"));
  printMenuItem(3, F("Forgot password"));
  printMenuItem(4, F("Clear screen"), menuClearNote());

  int c = readMenuChoice(1, 4, true);
  if (c < 0) return;                       // cancelled / timed out / alarm: show again
  switch (c) {
    case 1: screenLogin();          break;
    case 2: screenRegister();       break;
    case 3: screenForgotPassword(); break;
    case 4: menuClear();            return;
  }
  pauseScreen();
}

// ---------------------------------------------------------------------
//  Logged in
// ---------------------------------------------------------------------
static void menuMain() {
  showSubHeader(F("MAIN MENU"));
  printKeyValue(F("Logged in"), sessionName());
  printKeyValue(F("Role"), sessionIsAdmin() ? F("ADMIN") : F("USER"));
  printAlarmSummary();
  Serial.println();
  printMenuItem(1,  F("Live dashboard"));
  printMenuItem(2,  F("Safety"),          F("fire + gas"));
  printMenuItem(3,  F("Climate"),         F("temperature, AC, heater"));
  printMenuItem(4,  F("Weather"),         F("rain"));
  printMenuItem(5,  F("Door lock"),       F("keypad + servo"));
  printMenuItem(6,  F("Garage gate"),     F("AUTO / MANUAL"));
  printMenuItem(7,  F("Irrigation"),      F("soil + pump, AUTO / MANUAL"));
  printMenuItem(8,  F("Solar tracker"),   F("light sensors + motors"));
  printMenuItem(9,  F("Settings"),        F("limits and times (ADMIN)"));
  printMenuItem(10, F("Diagnostics"),     F("raw values, tests (ADMIN)"));
  printMenuItem(11, F("My account"));
  printMenuItem(12, F("Activity log"));
  printMenuItem(13, F("User management"), F("ADMIN"));
  printMenuItem(14, F("Clear screen"),    menuClearNote());
  printMenuItem(0,  F("Logout"));

  int c = readMenuChoice(0, 14, true);
  if (c < 0) return;                       // cancelled / timed out / alarm
  if (!sessionActive()) return;            // took too long: already logged out
  sessionTouch();
  switch (c) {
    case 1:  screenDashboard();      break;
    case 2:  screenSafety();         break;
    case 3:  screenClimate();        break;
    case 4:  screenWeather();        break;
    case 5:  screenDoor();           break;
    case 6:  screenGate();           break;
    case 7:  screenIrrigation();     break;
    case 8:  screenSolar();          break;
    case 9:  screenSettings();       break;
    case 10: screenDiagnostics();    break;
    case 11: screenMyAccount();      break;
    case 12: screenActivityLog();    break;
    case 13: screenUserManagement(); break;
    case 14: menuClear();            break;
    case 0:
      sessionEnd();
      printOk(F("Logged out. Goodbye!"));
      pauseScreen();
      break;
  }
}

// ---------------------------------------------------------------------
void menuRun() {
  if (usersCount() == 0) {
    if (authCreateTestAccount()) return;   // simulator: admin / admin123
    screenFirstSetup();
    pauseScreen();
    return;
  }
  if (sessionActive()) menuMain();
  else                 menuGuest();
}

// #####################################################################
//  DEVICE_SCREENS
// #####################################################################
/*
 * device_screens.cpp  -  dashboard, safety, climate, weather screens
 * ---------------------------------------------------------------------
 *  Same screen rules as everywhere (see auth.cpp):
 *  title -> aligned values -> blank -> menu (0 = Back) -> prompt;
 *  an action prints ONE result line, then "Send any key to continue".
 */

// =====================================================================
//  Status line (dashboard)
//  [00:01:23] Fire=1023 OK  Gas=12 OK  Rain=1023 DRY  T=25.0C H=40% Climate=OFF
//             | Soil=64% Pump=OFF | Gate=CLOSED Dist=98 | Door=LOCKED | Solar=ALIGNED dH=0 dV=0
// =====================================================================
void printStatusLine() {
  char t[12];
  formatDuration(t, millis() / 1000UL);
  Serial.print('[');  Serial.print(t);  Serial.print(F("] "));

  Serial.print(F("Fire="));  Serial.print(fireValue());
  Serial.print(fireDetected() ? F(" FIRE!") : F(" OK"));

  Serial.print(F("  Gas=")); Serial.print(gasValue());
  if (gasWarmingUp())      Serial.print(F(" WARMUP"));
  else if (gasDetected())  Serial.print(F(" LEAK!"));
  else                     Serial.print(F(" OK"));

  Serial.print(F("  Rain=")); Serial.print(rainValue());
  Serial.print(isRaining() ? F(" RAIN") : F(" DRY"));

  float temp = climateTemperature(), hum = climateHumidity();
  Serial.print(F("  T="));
  if (!climateSensorOk() || isnan(temp)) Serial.print(F("--")); else Serial.print(temp, 1);
  Serial.print(F("C H="));
  if (!climateSensorOk() || isnan(hum))  Serial.print(F("--")); else Serial.print((int)(hum + 0.5));
  Serial.print(F("% Climate="));
  Serial.print(climateMode() == CLIMATE_AC ? F("AC") : climateMode() == CLIMATE_HEAT ? F("HEAT") : F("OFF"));

  Serial.print(F(" | Soil="));
  if (soilPercent() < 0) Serial.print(F("ERR")); else { Serial.print(soilPercent()); Serial.print('%'); }
  Serial.print(F(" Pump=")); Serial.print(pumpStateName());
  if (irrigationMode() == MODE_MANUAL) Serial.print(F("(M)"));

  Serial.print(F(" | Gate=")); Serial.print(gateStateName());
  if (gateMode() == MODE_MANUAL) Serial.print(F("(M)"));
  Serial.print(F(" Dist="));
  if (gateDistanceCm() < 0) Serial.print(F("--")); else Serial.print(gateDistanceCm());

  Serial.print(F(" | Door=")); Serial.print(doorIsOpen() ? F("OPEN") : F("LOCKED"));

  Serial.print(F(" | Solar=")); Serial.print(solarStateName());
  Serial.print(F(" dH=")); Serial.print(solarDiffH());
  Serial.print(F(" dV=")); Serial.print(solarDiffV());
  Serial.println();
}

void printAlarmSummary() {
  Serial.print(F("  "));
  printPadded(F("Status"), CLI_KEY_WIDTH);
  Serial.print(F(": "));
  bool any = false;
  // problems first
  if (alertActive(AL_FIRE))         { printBadge(F("FIRE!"));           Serial.print(' '); any = true; }
  if (alertActive(AL_GAS))          { printBadge(F("GAS LEAK!"));       Serial.print(' '); any = true; }
  if (alertActive(AL_RAIN))         { printBadge(F("RAIN"));            Serial.print(' '); any = true; }
  if (alertActive(AL_TEMP_ERR))     { printBadge(F("TEMP SENSOR"));     Serial.print(' '); any = true; }
  if (alertActive(AL_WRONG_PW))     { printBadge(F("WRONG DOOR CODE")); Serial.print(' '); any = true; }
  if (alertActive(AL_SOIL_ERR))     { printBadge(F("SOIL SENSOR"));     Serial.print(' '); any = true; }
  if (alertActive(AL_PUMP_TIMEOUT)) { printBadge(F("PUMP RESTING"));    Serial.print(' '); any = true; }
  if (alertActive(AL_SOLAR_FAULT))  { printBadge(F("SOLAR FAULT"));     Serial.print(' '); any = true; }
  if (!any)                         { printBadge(F("ALL OK"));          Serial.print(' '); }
  // then information
  if (doorIsOpen())                 { printBadge(F("DOOR OPEN"));       Serial.print(' '); }
  if (alarmMuted())                 { printBadge(F("BUZZERS MUTED"));   Serial.print(' '); }
  Serial.println();
}

// =====================================================================
//  Live dashboard
//  Timing is kept in whole seconds of uptime (the number printed at the
//  start of each line), so two lines can never have the same time.
// =====================================================================
void screenDashboard() {
  if (!requireLogin()) return;
  showSubHeader(F("LIVE DASHBOARD"));
  printKeyValue(F("New line"), F("every 5 s"));
  printKeyValue(F("To stop"), F("send any key (for example 0)"));
  printKeyValue(F("Stops alone"), F("after 2 minutes"));
  Serial.println();

  const unsigned long everySec = DASHBOARD_REFRESH_MS / 1000UL ? DASHBOARD_REFRESH_MS / 1000UL : 1;
  const unsigned long maxSec   = DASHBOARD_MAX_MS / 1000UL;
  unsigned long startSec = millis() / 1000UL, lastSec = startSec;
  uint8_t lines = 1;
  printStatusLine();

  while (true) {
    cliIdle();                                   // sensors keep running
    if (cliKeyPressed()) break;                  // any key stops
    if (!sessionActive()) return;                // auto logout
    alertsPrintPending();                        // messages between status lines

    unsigned long nowSec = millis() / 1000UL;
    if (nowSec < lastSec)  lastSec = nowSec;     // clock went back: wait again
    if (nowSec < startSec) startSec = nowSec;
    if (nowSec - startSec >= maxSec) {
      printInfo(F("Dashboard closed after 2 minutes."));
      break;
    }
    if (nowSec - lastSec >= everySec) {
      lastSec = nowSec;
      printStatusLine();
      if (++lines % DASHBOARD_HINT_EVERY == 0) Serial.println(F("   ... send any key to stop ..."));
    }
  }
  sessionTouch();
  printInfo(F("Dashboard stopped."));
}

// =====================================================================
//  Safety: fire + gas
// =====================================================================
static void devShowSafety() {
  char v[12], note[28];
  showSubHeader(F("SAFETY: FIRE + GAS"));

  snprintf_P(v, sizeof v, PSTR("%d"), fireValue());
  snprintf_P(note, sizeof note, PSTR("alarm below %d"), setting(SET_FIRE));
  printKeyValueNote(F("Fire sensor"), v, note);
  printKeyValue(F("Fire status"), fireDetected() ? F("FIRE DETECTED!") : F("SAFE"));

  snprintf_P(v, sizeof v, PSTR("%d"), gasValue());
  snprintf_P(note, sizeof note, PSTR("alarm at %d or more"), setting(SET_GAS));
  printKeyValueNote(F("Gas sensor"), v, note);
  if (gasWarmingUp()) {
    snprintf_P(note, sizeof note, PSTR("WARMING UP (%lu s)"), gasWarmupSecondsLeft());
    printKeyValue(F("Gas status"), note);
  } else {
    printKeyValue(F("Gas status"), gasDetected() ? F("GAS LEAKAGE!") : F("SAFE"));
  }

  if (alarmMuted()) {
    snprintf_P(note, sizeof note, PSTR("SILENCED (%lu s left)"), alarmMuteSecondsLeft());
    printKeyValue(F("Buzzers"), note);
  } else {
    bool sounding = alarmIsOn(ALARM_FIRE) || alarmIsOn(ALARM_GAS) || alarmIsOn(ALARM_RAIN);
    printKeyValue(F("Buzzers"), sounding ? F("SOUNDING") : F("QUIET"));
  }
}

void screenSafety() {
  if (!requireLogin()) return;
  while (sessionActive()) {
    devShowSafety();
    Serial.println();
    printMenuItem(1, F("Refresh"));
    printMenuItem(2, F("Silence buzzers"), F("2 min, LEDs stay on"));
    printMenuItem(3, F("Buzzers back on"));
    printMenuItem(0, F("Back"));
    int c = readMenuChoice(0, 3, true);
    if (c <= 0) return;
    if (c == 1 || !requireLogin()) continue;
    if (c == 2) {
      if (!alarmIsOn(ALARM_FIRE) && !alarmIsOn(ALARM_GAS) && !alarmIsOn(ALARM_RAIN)) {
        printInfo(F("No buzzer is sounding. Nothing to silence."));
      } else {
        alarmMute();
        logEvent(LOG_BUZZER_MUTED, sessionName());
        printOk(F("Buzzers silenced for 2 minutes. A new alarm turns them on again."));
      }
    }
    if (c == 3) {
      alarmUnmute();
      printOk(F("Buzzers are on again."));
    }
    pauseScreen();
  }
}

// =====================================================================
//  Climate
// =====================================================================
void screenClimate() {
  if (!requireLogin()) return;
  while (sessionActive()) {
    char v[12];
    showSubHeader(F("CLIMATE"));
    if (!climateSensorOk()) {
      printKeyValue(F("Sensor"), F("NOT RESPONDING (check DHT22 on pin 8)"));
    } else {
      printKeyFloat(F("Temperature"), climateTemperature(), 1, F("C"));
      printKeyFloat(F("Humidity"), climateHumidity(), 0, F("%"));
    }
    printKeyValue(F("Now"), climateModeName());
    settingFormat(SET_AC_ON_X10, setting(SET_AC_ON_X10), v, sizeof v);
    printKeyValueNote(F("AC on above"), v, F("C, blue LED"));
    settingFormat(SET_HEAT_ON_X10, setting(SET_HEAT_ON_X10), v, sizeof v);
    printKeyValueNote(F("Heater below"), v, F("C, red LED"));
    if (climateHeaterBlocked()) printWarn(F("Heater is blocked because of a fire / gas alarm."));
    Serial.println();
    printMenuItem(1, F("Refresh"));
    printMenuItem(0, F("Back"));
    int c = readMenuChoice(0, 1, true);
    if (c <= 0) return;
  }
}

// =====================================================================
//  Weather (rain)
// =====================================================================
void screenWeather() {
  if (!requireLogin()) return;
  while (sessionActive()) {
    char v[12], note[20];
    showSubHeader(F("WEATHER: RAIN"));
    snprintf_P(v, sizeof v, PSTR("%d"), rainValue());
    snprintf_P(note, sizeof note, PSTR("wet below %d"), setting(SET_RAIN));
    printKeyValueNote(F("Rain sensor"), v, note);
    printKeyValue(F("Status"), isRaining() ? F("RAINING") : F("DRY"));
    printKeyValue(F("Rain LED"), alarmIsOn(ALARM_RAIN) ? F("ON") : F("OFF"));
    Serial.println();
    printMenuItem(1, F("Refresh"));
    printMenuItem(0, F("Back"));
    int c = readMenuChoice(0, 1, true);
    if (c <= 0) return;
  }
}

// #####################################################################
//  CONTROL_SCREENS
// #####################################################################
/*
 * control_screens.cpp  -  door lock, garage gate, irrigation, solar screens
 * ---------------------------------------------------------------------
 *  Same screen rules as everywhere (see auth.cpp):
 *  title -> aligned values -> blank -> menu (0 = Back) -> prompt;
 *  an action prints ONE result line, then "Send any key to continue".
 */

// "AUTO" or "MANUAL (1:45 left)"
static void csPrintMode(ControlMode mode, unsigned long secondsLeft) {
  char buf[28];
  if (mode == MODE_AUTO) { printKeyValue(F("Mode"), F("AUTO")); return; }
  snprintf_P(buf, sizeof buf, PSTR("MANUAL (%lu:%02lu left)"), secondsLeft / 60, secondsLeft % 60);
  printKeyValue(F("Mode"), buf);
}

static bool csAskOwnPassword() {
  int8_t me = sessionUser();
  if (me < 0) return false;
  char pw[PASSWORD_MAX + 1];
  if (!readPassword(F("Your current password: "), pw, sizeof pw, 1)) return false;
  workStart(F("Checking password"));
  bool ok = userCheckPassword(me, pw);
  workDone(true);
  memset(pw, 0, sizeof pw);
  if (!ok) printError(F("Wrong password. Nothing changed."));
  return ok;
}

// =====================================================================
//  Door lock
// =====================================================================
static void csShowDoor() {
  char buf[32];
  showSubHeader(F("DOOR LOCK"));
  if (doorIsOpen()) {
    snprintf_P(buf, sizeof buf, PSTR("UNLOCKED (locks in %lu s)"), doorSecondsToLock());
    printKeyValue(F("Door"), buf);
  } else {
    printKeyValue(F("Door"), F("LOCKED"));
  }
  if (doorKeypadLocked()) {
    snprintf_P(buf, sizeof buf, PSTR("LOCKED (%lu s)"), doorKeypadLockSeconds());
    printKeyValue(F("Keypad"), buf);
  } else {
    printKeyValue(F("Keypad"), F("READY"));
  }
  snprintf_P(buf, sizeof buf, PSTR("%d s"), setting(SET_DOOR_LOCK_S));
  printKeyValue(F("Locks after"), buf);
  printKeyNumber(F("Servo angle"), doorServoAngle(), F("deg"));
  printKeyValue(F("Door code"), doorUsingDefaultCode() ? F("DEFAULT 1234 (please change)") : F("custom, stored hashed"));
}

static void csChangeDoorCode() {
  if (!requireAdmin()) return;
  showSubHeader(F("CHANGE KEYPAD CODE"));
  if (!csAskOwnPassword()) return;
  char code[DOOR_CODE_MAX + 1], again[DOOR_CODE_MAX + 1];
  printInfo(F("New code: 4-8 digits (0-9)."));
  while (true) {
    if (!readText(F("New code: "), code, sizeof code, DOOR_CODE_MIN, TXT_DIGITS)) return;
    if (!readText(F("Enter the code again: "), again, sizeof again, 1, TXT_DIGITS)) {
      memset(code, 0, sizeof code);
      return;
    }
    bool same = strcmp(code, again) == 0;
    memset(again, 0, sizeof again);
    if (same) break;
    printError(F("The two codes are different. Enter the new code again."));
  }
  workStart(F("Saving code"));
  bool ok = doorSetCode(code);
  workDone(ok);
  memset(code, 0, sizeof code);
  if (!ok) { printError(F("Could not save the code.")); return; }
  logEvent(LOG_DOOR_CODE_CHANGED, sessionName());
  printOk(F("Keypad code changed."));
}

void screenDoor() {
  if (!requireLogin()) return;
  while (sessionActive()) {
    csShowDoor();
    Serial.println();
    printMenuItem(1, F("Refresh"));
    printMenuItem(2, F("Unlock door"), F("locks again by itself"));
    printMenuItem(3, F("Lock door now"));
    printMenuItem(4, F("Change keypad code"), F("ADMIN"));
    printMenuItem(0, F("Back"));
    int c = readMenuChoice(0, 4, true);
    if (c <= 0) return;
    if (c == 1 || !requireLogin()) continue;
    switch (c) {
      case 2: doorUnlock(sessionName()); printOk(F("Door unlocked."));  break;
      case 3:
        if (doorIsOpen()) { doorLock(); printOk(F("Door locked.")); }
        else printInfo(F("The door is already locked."));
        break;
      case 4: csChangeDoorCode(); break;
    }
    pauseScreen();
  }
}

// =====================================================================
//  Garage gate
// =====================================================================
static void csShowGate() {
  char buf[20];
  showSubHeader(F("GARAGE GATE"));
  printKeyValue(F("Gate"), gateStateName());
  csPrintMode(gateMode(), gateManualSecondsLeft());
  long d = gateDistanceCm();
  if (d < 0) printKeyValue(F("Distance"), F("-- (nothing in range)"));
  else       printKeyNumber(F("Distance"), d, F("cm"));
  snprintf_P(buf, sizeof buf, PSTR("closer than %d cm"), setting(SET_CAR_CM));
  printKeyValueNote(F("Vehicle"), gateCarPresent() ? F("YES") : F("no"), buf);
  int left = gateSecondsToClose();
  if (left > 0) printKeyNumber(F("Closes in"), left, F("s"));
  printKeyNumber(F("Servo angle"), gateServoAngle(), F("deg"));
}

void screenGate() {
  if (!requireLogin()) return;
  while (sessionActive()) {
    csShowGate();
    Serial.println();
    printMenuItem(1, F("Refresh"));
    printMenuItem(2, F("Open gate"), F("MANUAL for 2 min"));
    printMenuItem(3, F("Close gate"), F("MANUAL for 2 min"));
    printMenuItem(4, F("Back to AUTO"));
    printMenuItem(0, F("Back"));
    int c = readMenuChoice(0, 4, true);
    if (c <= 0) return;
    if (c == 1 || !requireLogin()) continue;
    const __FlashStringHelper *why = nullptr;
    switch (c) {
      case 2: gateManualOpen(sessionName()); printOk(F("Gate opening (MANUAL for 2 min).")); break;
      case 3:
        if (gateManualClose(sessionName(), &why)) printOk(F("Gate closing (MANUAL for 2 min)."));
        else printError(why);
        break;
      case 4:
        if (gateMode() == MODE_AUTO) printInfo(F("The gate is already in AUTO mode."));
        else { gateBackToAuto(); printOk(F("Gate is in AUTO mode.")); }
        break;
    }
    pauseScreen();
  }
}

// =====================================================================
//  Irrigation
// =====================================================================
static void csShowIrrigation() {
  char buf[32];
  showSubHeader(F("IRRIGATION"));
  int pct = soilPercent();
  snprintf_P(buf, sizeof buf, PSTR("raw %d"), soilRaw());
  if (pct < 0) printKeyValueNote(F("Soil moisture"), F("ERROR"), buf);
  else {
    char v[8];
    snprintf_P(v, sizeof v, PSTR("%d %%"), pct);
    printKeyValueNote(F("Soil moisture"), v, buf);
  }
  printKeyValue(F("Pump"), pumpStateName());
  if (pumpState() == PUMP_ON) {
    snprintf_P(buf, sizeof buf, PSTR("%lu s (max %d s)"), pumpRunSeconds(), setting(SET_PUMP_RUN_S));
    printKeyValue(F("Running for"), buf);
  }
  if (pumpState() == PUMP_REST) printKeyNumber(F("Rest left"), pumpRestSecondsLeft(), F("s"));
  csPrintMode(irrigationMode(), irrigationManualSecondsLeft());
  snprintf_P(buf, sizeof buf, PSTR("on below %d %%, off at %d %%"), setting(SET_PUMP_ON_PCT), setting(SET_PUMP_OFF_PCT));
  printKeyValue(F("AUTO waters"), buf);
}

void screenIrrigation() {
  if (!requireLogin()) return;
  while (sessionActive()) {
    csShowIrrigation();
    Serial.println();
    printMenuItem(1, F("Refresh"));
    printMenuItem(2, F("Start pump"), F("MANUAL, stops after max run"));
    printMenuItem(3, F("Stop pump"), F("MANUAL for 2 min"));
    printMenuItem(4, F("Back to AUTO"));
    printMenuItem(0, F("Back"));
    int c = readMenuChoice(0, 4, true);
    if (c <= 0) return;
    if (c == 1 || !requireLogin()) continue;
    const __FlashStringHelper *why = nullptr;
    switch (c) {
      case 2:
        if (pumpManualStart(sessionName(), &why)) printOk(F("Pump started (MANUAL)."));
        else printError(why);
        break;
      case 3: pumpManualStop(sessionName()); printOk(F("Pump stopped (MANUAL for 2 min).")); break;
      case 4:
        if (irrigationMode() == MODE_AUTO) printInfo(F("Irrigation is already in AUTO mode."));
        else { irrigationBackToAuto(); printOk(F("Irrigation is in AUTO mode.")); }
        break;
    }
    pauseScreen();
  }
}

// =====================================================================
//  Solar tracker
// =====================================================================
static void csShowSolar() {
  char buf[32];
  showSubHeader(F("SOLAR TRACKER"));
  printKeyValue(F("State"), solarStateName());
  snprintf_P(buf, sizeof buf, PSTR("%d"), solarLight());
  char note[32];
  snprintf_P(note, sizeof note, PSTR("night below %d"), setting(SET_NIGHT_BELOW));
  printKeyValueNote(F("Light (avg)"), buf, note);
  snprintf_P(buf, sizeof buf, PSTR("TL %d  TR %d"), solarSensor(0), solarSensor(1));
  printKeyValue(F("Sensors top"), buf);
  snprintf_P(buf, sizeof buf, PSTR("BL %d  BR %d"), solarSensor(2), solarSensor(3));
  printKeyValue(F("Sensors bottom"), buf);
  snprintf_P(buf, sizeof buf, PSTR("%d"), solarDiffH());
  printKeyValueNote(F("Left/right"), buf, F("+ = right brighter"));
  snprintf_P(buf, sizeof buf, PSTR("%d"), solarDiffV());
  printKeyValueNote(F("Down/up"), buf, F("+ = top brighter"));
  int8_t h = solarMotorDirH(), v = solarMotorDirV();
  printKeyValue(F("Base motor"), h > 0 ? F("RIGHT") : h < 0 ? F("LEFT") : F("stopped"));
  printKeyValue(F("Tilt motor"), v > 0 ? F("UP") : v < 0 ? F("DOWN") : F("stopped"));
  snprintf_P(buf, sizeof buf, PSTR("L%c R%c D%c U%c"),
             solarLimit(0) ? '*' : '-', solarLimit(1) ? '*' : '-',
             solarLimit(2) ? '*' : '-', solarLimit(3) ? '*' : '-');
  printKeyValueNote(F("Limit switches"), buf, F("* = pressed"));
}

void screenSolar() {
  if (!requireLogin()) return;
  while (sessionActive()) {
    csShowSolar();
    Serial.println();
    printMenuItem(1, F("Refresh"));
    printMenuItem(2, F("Reset solar fault"), F("also keypad C"));
    printMenuItem(0, F("Back"));
    int c = readMenuChoice(0, 2, true);
    if (c <= 0) return;
    if (c == 1 || !requireLogin()) continue;
    if (solarResetFault(sessionName())) printOk(F("Solar fault reset. Tracking again."));
    else                                printInfo(F("There is no solar fault."));
    pauseScreen();
  }
}

// #####################################################################
//  SETTINGS_SCREENS
// #####################################################################
/*
 * settings_screens.cpp  -  Settings and Diagnostics screens (ADMIN only)
 * ---------------------------------------------------------------------
 *  Same screen rules as everywhere (see auth.cpp).
 */

// =====================================================================
//  Settings
// =====================================================================
// "250 raw" or "27.0 C"
static void ssValueText(SettingId id, int16_t value, char *buf, uint8_t size) {
  SettingInfo info;
  settingInfo(id, info);
  char num[10];
  settingFormat(id, value, num, sizeof num);
  snprintf_P(buf, size, PSTR("%s "), num);
  strncat_P(buf, info.unit, size - strlen(buf) - 1);      // unit text is in flash
}

static void ssEditSetting(SettingId id) {
  if (!requireAdmin()) return;
  SettingInfo info;
  settingInfo(id, info);
  char title[24], buf[28], lo[10], hi[10];
  strncpy_P(title, info.name, sizeof title - 1);
  title[sizeof title - 1] = '\0';
  for (char *p = title; *p; p++) if (*p >= 'a' && *p <= 'z') *p -= 32;   // titles are in capitals
  showSubHeader(title);

  ssValueText(id, setting(id), buf, sizeof buf);
  printKeyValue(F("Now"), buf);
  ssValueText(id, info.def, buf, sizeof buf);
  printKeyValue(F("Default"), buf);
  settingFormat(id, info.min, lo, sizeof lo);
  settingFormat(id, info.max, hi, sizeof hi);
  snprintf_P(buf, sizeof buf, PSTR("%s to %s "), lo, hi);
  strncat_P(buf, info.unit, sizeof buf - strlen(buf) - 1);
  printKeyValue(F("Allowed"), buf);

  int16_t value;
  if (info.decimals) {
    float f;
    if (!readFloat(F("New value: "), f, info.min / 10.0, info.max / 10.0, 1)) return;
    value = (int16_t)(f * 10 + (f >= 0 ? 0.5 : -0.5));
  } else {
    long l;
    if (!readLong(F("New value: "), l, info.min, info.max)) return;
    value = (int16_t)l;
  }

  const __FlashStringHelper *why = nullptr;
  workStart(F("Saving setting"));
  bool ok = settingsSet(id, value, &why);
  workDone(ok);
  if (!ok) { printError(why); return; }
  logEvent(LOG_SETTING_CHANGED, sessionName());
  printOk(F("Setting saved. It is used at once."));
}

static void ssResetAll() {
  if (!requireAdmin()) return;
  showSubHeader(F("RESET ALL SETTINGS"));
  printWarn(F("All limits and times go back to the default values."));
  bool yes;
  if (!readYesNo(F("Reset all settings?"), yes)) return;
  if (!yes) { printInfo(F("Nothing changed.")); return; }
  workStart(F("Saving settings"));
  settingsReset();
  workDone(true);
  logEvent(LOG_SETTINGS_RESET, sessionName());
  printOk(F("All settings are back to the defaults."));
}

void screenSettings() {
  if (!requireAdmin()) return;
  while (sessionIsAdmin()) {
    showSubHeader(F("SETTINGS (ADMIN)"));
    printKeyValue(F("Saved in"), F("EEPROM, kept after power-off"));
    Serial.println();
    for (uint8_t i = 0; i < SET_COUNT; i++) {
      SettingInfo info;
      settingInfo((SettingId)i, info);
      char name[24], value[28];
      strncpy_P(name, info.name, sizeof name - 1);
      name[sizeof name - 1] = '\0';
      ssValueText((SettingId)i, setting((SettingId)i), value, sizeof value);
      if (setting((SettingId)i) != info.def) strncat(value, " *", sizeof value - strlen(value) - 1);
      printMenuItem(i + 1, name, value);
    }
    printMenuItem(SET_COUNT + 1, F("Reset all to defaults"));
    printMenuItem(0, F("Back"));
    printInfo(F("* = changed from the default"));
    int c = readMenuChoice(0, SET_COUNT + 1, true);
    if (c <= 0) return;
    if (c == SET_COUNT + 1) ssResetAll();
    else                    ssEditSetting((SettingId)(c - 1));
    pauseScreen();
  }
}

// =====================================================================
//  Diagnostics
// =====================================================================
static void ssWait(unsigned long ms) {
  unsigned long start = millis();
  while (msSince(start) < ms) cliIdle();     // the system keeps running
}

#ifdef __AVR__
extern char *__brkval;
static int ssFreeRam() {                     // free RAM between heap and stack
  char top;
  return __brkval ? &top - __brkval : &top - (char *)&__brkval;
}
#else
static int ssFreeRam() { return -1; }
#endif

static void ssRawValues() {
  if (!requireAdmin()) return;
  char buf[32];
  showSubHeader(F("RAW VALUES"));
  printKeyValueNote(F("Fire A1"), itoa(analogRead(PIN_FIRE), buf, 10), F("0-1023"));
  printKeyValueNote(F("Gas A2"),  itoa(analogRead(PIN_GAS), buf, 10),  F("0-1023"));
  printKeyValueNote(F("Rain A0"), itoa(analogRead(PIN_RAIN), buf, 10), F("0-1023"));
  printKeyValueNote(F("Soil A4"), itoa(analogRead(PIN_SOIL), buf, 10), F("0-1023"));
  snprintf_P(buf, sizeof buf, PSTR("%d %d %d %d"), analogRead(PIN_LDR_TL), analogRead(PIN_LDR_TR),
             analogRead(PIN_LDR_BL), analogRead(PIN_LDR_BR));
  printKeyValueNote(F("LDR A5-A8"), buf, F("TL TR BL BR"));
  long d = gateDistanceCm();
  if (d < 0) printKeyValue(F("Ultrasonic"), F("no echo"));
  else       printKeyNumber(F("Ultrasonic"), d, F("cm"));
  snprintf_P(buf, sizeof buf, PSTR("L%c R%c D%c U%c"),
             solarLimit(0) ? '*' : '-', solarLimit(1) ? '*' : '-',
             solarLimit(2) ? '*' : '-', solarLimit(3) ? '*' : '-');
  printKeyValueNote(F("Limit switches"), buf, F("* = pressed"));
  if (climateSensorOk()) {
    printKeyFloat(F("DHT22 temp"), climateTemperature(), 1, F("C"));
    printKeyFloat(F("DHT22 humid"), climateHumidity(), 0, F("%"));
  } else {
    printKeyValue(F("DHT22"), F("NOT RESPONDING"));
  }
  printKeyValueNote(F("Noise A3"), itoa(analogRead(RANDOM_NOISE_PIN), buf, 10), F("used for random salt"));
  int ram = ssFreeRam();
  if (ram >= 0) printKeyNumber(F("Free RAM"), ram, F("bytes"));
  formatDuration(buf, millis() / 1000UL);
  printKeyValue(F("Running for"), buf);
}

static void ssTestLeds() {
  if (!requireAdmin()) return;
  showSubHeader(F("LED TEST"));
  printInfo(F("Each LED lights for 0.5 s, then goes back to its real state."));
  const uint8_t pins[] = { PIN_FIRE_RED, PIN_FIRE_GREEN, PIN_GAS_RED, PIN_GAS_GREEN,
                           PIN_RAIN_LED, PIN_AC_LED, PIN_HEATER_LED };
  const char *const names[] = { "Fire red LED (50)", "Fire green LED (48)", "Gas red LED (52)",
                                "Gas green LED (49)", "Rain LED (11)", "AC blue LED (41)",
                                "Heater red LED (42)" };
  for (uint8_t i = 0; i < sizeof pins; i++) {
    workStart(names[i]);
    int before = digitalRead(pins[i]);
    digitalWrite(pins[i], HIGH);
    ssWait(500);
    digitalWrite(pins[i], before);
    workDone(true);
  }
  printOk(F("LED test finished. Did every LED light up?"));
}

static void ssTestBuzzers() {
  if (!requireAdmin()) return;
  showSubHeader(F("BUZZER TEST"));
  printInfo(F("Each buzzer sounds for 0.5 s."));
  workStart(F("Fire buzzer (51)")); alarmBuzzerTest(ALARM_FIRE, 500); workDone(true);
  workStart(F("Gas buzzer (53)"));  alarmBuzzerTest(ALARM_GAS, 500);  workDone(true);
  workStart(F("Rain buzzer (10)")); alarmBuzzerTest(ALARM_RAIN, 500); workDone(true);
  printOk(F("Buzzer test finished. Did every buzzer sound?"));
}

static void ssMoveMotor(int8_t h, int8_t v, const __FlashStringHelper *what) {
  if (!requireAdmin()) return;
  showSubHeader(F("SOLAR MOTOR TEST"));
  const __FlashStringHelper *why = nullptr;
  workStart(what);
  bool ok = solarJog(h, v, &why);
  if (ok) ssWait(SOLAR_JOG_MS + 400);          // includes the 0.3 s start pause
  workDone(ok);
  if (ok) printOk(F("Motor moved for 1 s and stopped."));
  else    printError(why);
}

void screenDiagnostics() {
  if (!requireAdmin()) return;
  while (sessionIsAdmin()) {
    showSubHeader(F("DIAGNOSTICS (ADMIN)"));
    printKeyValue(F("Use"), F("check wiring and parts"));
    Serial.println();
    printMenuItem(1, F("Raw sensor values"));
    printMenuItem(2, F("LED test"));
    printMenuItem(3, F("Buzzer test"));
    printMenuItem(4, F("Base motor LEFT"),  F("1 s"));
    printMenuItem(5, F("Base motor RIGHT"), F("1 s"));
    printMenuItem(6, F("Tilt motor DOWN"),  F("1 s"));
    printMenuItem(7, F("Tilt motor UP"),    F("1 s"));
    printMenuItem(0, F("Back"));
    int c = readMenuChoice(0, 7, true);
    if (c <= 0) return;
    switch (c) {
      case 1: ssRawValues();   break;
      case 2: ssTestLeds();    break;
      case 3: ssTestBuzzers(); break;
      case 4: ssMoveMotor(-1, 0, F("Base motor LEFT"));  break;
      case 5: ssMoveMotor(1, 0,  F("Base motor RIGHT")); break;
      case 6: ssMoveMotor(0, -1, F("Tilt motor DOWN"));  break;
      case 7: ssMoveMotor(0, 1,  F("Tilt motor UP"));    break;
    }
    pauseScreen();
  }
}
