/*
 * app.h  -  Smart Agricultural Facility Management System
 * ---------------------------------------------------------------------
 * APP: users and everything you see in the CLI
 *   USERS            accounts (hashed passwords, EEPROM)
 *   SESSION          who is logged in, requireLogin(), auto logout
 *   AUTH             login, register, forgot password, my account, user management
 *   MENU             welcome menu + main menu
 *   DEVICE_SCREENS   dashboard, safety, climate, weather
 *   CONTROL_SCREENS  door, gate, irrigation, solar
 *   SETTINGS_SCREENS settings + diagnostics (ADMIN)
 */
#pragma once
#include <Arduino.h>
#include "config.h"
#include "utils.h"
#include "components.h"

// #####################################################################
//  USERS
// #####################################################################
/*
 * users.h  -  user accounts (data only, no screens)
 * ---------------------------------------------------------------------
 *  Accounts are stored in EEPROM. A password is NEVER stored. Instead:
 *    salt = 8 random bytes (different for every user)
 *    hash = SHA-256(salt + password), repeated HASH_ROUNDS times
 *  To check a password, the same calculation is done again and the
 *  results are compared. The security answer is stored the same way.
 *
 *  The screens that use these functions are in auth.cpp.
 */

enum Role : uint8_t { ROLE_USER = 0, ROLE_ADMIN = 1 };

// ---- one account in EEPROM: 93 bytes ----
struct __attribute__((packed)) UserRecord {
  uint8_t used;                 // USER_USED = account, anything else = empty
  uint8_t role;
  char    name[USERNAME_MAX + 1];
  uint8_t salt[8];
  uint8_t passHash[32];
  uint8_t question;
  uint8_t answerHash[32];
  uint8_t reserved;
  uint8_t check;                // checksum of all bytes above
};
static_assert(sizeof(UserRecord) == 93, "UserRecord must be 93 bytes (EEPROM layout)");

// ---- RAM copy of the small parts (fast menus, no EEPROM reads) ----
struct UserCache { bool used; uint8_t role; char name[USERNAME_MAX + 1]; uint8_t question; };


void    usersBegin();                       // load accounts (after storageBegin + logBegin)

// ---- reading ----
uint8_t usersCount();
uint8_t usersAdminCount();
bool    userExists(uint8_t idx);
int8_t  userFind(const char *name);         // -1 if not found (not case-sensitive)
const char *userName(uint8_t idx);          // "" if empty slot
Role    userRole(uint8_t idx);
uint8_t userQuestion(uint8_t idx);

// ---- checks ----
bool userCheckPassword(uint8_t idx, const char *password);
bool userCheckAnswer(uint8_t idx, const char *answer);
const __FlashStringHelper *passwordProblem(const char *password, const char *name);  // nullptr = OK

// ---- changes (all saved to EEPROM) ----
int8_t userCreate(const char *name, const char *password, Role role, uint8_t question, const char *answer);
bool   userSetPassword(uint8_t idx, const char *password);
bool   userSetQuestion(uint8_t idx, uint8_t question, const char *answer);
bool   userSetRole(uint8_t idx, Role role);
bool   userDelete(uint8_t idx);
void   usersEraseAll();                     // factory reset

// ---- wrong-password lock (kept in RAM) ----
bool          userIsLocked(uint8_t idx);
unsigned long userLockSecondsLeft(uint8_t idx);
bool          userAddFail(uint8_t idx);     // true = account is now locked
void          userClearFails(uint8_t idx);
uint8_t       userTriesLeft(uint8_t idx);

// ---- security questions ----
uint8_t questionCount();
const __FlashStringHelper *questionText(uint8_t q);

// #####################################################################
//  SESSION
// #####################################################################
/*
 * session.h  -  who is logged in
 * ---------------------------------------------------------------------
 *  Every protected function starts with:
 *
 *    void screenGate() {
 *      if (!requireLogin()) return;     // not logged in -> message + back
 *      ...
 *    }
 *
 *  Admin-only functions use requireAdmin() instead.
 *  After SESSION_TIMEOUT_MS (5 min) without activity the user is logged
 *  out automatically.
 */

void sessionStart(uint8_t userIdx);     // after a correct password
void sessionEnd();                      // logout

bool sessionActive();                   // also handles the auto-logout
void sessionTouch();                    // "the user did something" (restarts the 5 min)

int8_t      sessionUser();              // -1 if nobody
const char *sessionName();              // "" if nobody
bool        sessionIsAdmin();

bool requireLogin();                    // prints an error and returns false if not logged in
bool requireAdmin();                    // same, and also checks the ADMIN role

void sessionShowInfo();                 // login time, session length, idle time

// #####################################################################
//  AUTH
// #####################################################################
/*
 * auth.h  -  login screens
 * ---------------------------------------------------------------------
 *  Register, login, forgot password, my account, user management.
 *  Each screen checks the session itself (requireLogin / requireAdmin).
 */

bool authCreateTestAccount();   // simulator only: admin / admin123 if there are no accounts
void screenFirstSetup();        // no accounts yet -> create the first ADMIN
void screenLogin();
void screenRegister();          // anyone can create a USER account
void screenForgotPassword();    // security question -> new password

void screenMyAccount();         // session info, change password, change question
void screenActivityLog();       // recent events (everyone), saved events (admin)
void screenUserManagement();    // ADMIN: list, add, delete, reset password, role, factory reset

// #####################################################################
//  MENU
// #####################################################################
/*
 * menu.h  -  main menus
 * ---------------------------------------------------------------------
 *  menuRun() is called again and again from loop():
 *    no accounts      -> first setup (create ADMIN)
 *    not logged in    -> welcome menu (login, create account, forgot password)
 *    logged in        -> main menu
 */

void menuRun();
void menuShowTitle();      // big header used at start and after "clear screen"

// #####################################################################
//  DEVICE_SCREENS
// #####################################################################
/*
 * device_screens.h  -  CLI screens for the devices
 * ---------------------------------------------------------------------
 *  Every screen checks the login first (requireLogin).
 */

void screenDashboard();     // live status line every 2 s until a key is sent
void screenSafety();        // fire + gas, silence buzzers
void screenClimate();       // temperature, humidity, AC / heater
void screenWeather();       // rain

void printStatusLine();     // one-line status of everything (also used by the dashboard)
void printAlarmSummary();   // "Status: ALL OK" or the active alarms

// #####################################################################
//  CONTROL_SCREENS
// #####################################################################
/*
 * control_screens.h  -  CLI screens for door lock, garage gate, irrigation, solar
 * ---------------------------------------------------------------------
 *  Every screen and every command checks the login first.
 *  Changing the keypad code needs an ADMIN and the admin's password.
 */

void screenDoor();
void screenGate();
void screenIrrigation();
void screenSolar();

// #####################################################################
//  SETTINGS_SCREENS
// #####################################################################
/*
 * settings_screens.h  -  Settings and Diagnostics screens (ADMIN only)
 * ---------------------------------------------------------------------
 *  Settings    : change limits and times (saved in EEPROM, checked so
 *                they make sense together, every change is logged)
 *  Diagnostics : raw sensor values, LED / buzzer tests, solar motor test
 *                (replaces the separate test sketches)
 */

void screenSettings();
void screenDiagnostics();
