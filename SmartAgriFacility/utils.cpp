/*
 * utils.cpp  -  CLI output + input, hashing, EEPROM storage, activity log
 * (see utils.h for how to use each part)
 */
#include "utils.h"

// #####################################################################
//  CLI_UTILS
// #####################################################################
/*
 * cli_utils.cpp  -  clean, well-aligned CLI output (plain text)
 */

// =====================================================================
//  Txt
// =====================================================================
size_t Txt::length() const { return pgm ? strlen_P(p) : strlen(p); }

char Txt::charAt(size_t i) const { return pgm ? (char)pgm_read_byte(p + i) : p[i]; }

void Txt::print() const {
  if (pgm) Serial.print((const __FlashStringHelper *)p);
  else     Serial.print(p);
}

// =====================================================================
//  Idle hook
// =====================================================================
static void (*utilIdleHook)() = nullptr;
static bool utilInIdle = false;

void cliSetIdleHook(void (*hook)()) { utilIdleHook = hook; }

static bool          utilWorking = false;     // a work line is open
static unsigned long utilWorkDot = 0;

void cliIdle() {
#if CLI_ANIMATION
  if (utilWorking && msSince(utilWorkDot) >= 300) {     // real progress: a dot while working
    utilWorkDot = millis();
    Serial.print('.');
  }
#endif
  if (utilIdleHook == nullptr || utilInIdle) return;   // never run the hook inside itself
  utilInIdle = true;
  utilIdleHook();
  utilInIdle = false;
}

void workStart(Txt msg) {
  Serial.print(F("[....] "));
  msg.print();
  Serial.print(F(" ..."));
  utilWorking = true;
  utilWorkDot = millis();
}

void workDone(bool ok) {
  utilWorking = false;
  Serial.println(ok ? F(" done") : F(" failed"));
}

// wait without blocking the system
static void utilWait(unsigned long ms) {
  unsigned long start = millis();
  while (msSince(start) < ms) cliIdle();
}

// =====================================================================
//  Alignment
// =====================================================================
void printRepeat(char c, uint8_t count) {
  for (uint8_t i = 0; i < count; i++) Serial.print(c);
}

void printNewline(uint8_t count) {
  for (uint8_t i = 0; i < count; i++) Serial.println();
}

void printPadded(Txt text, uint8_t width, Align align) {
  size_t len = text.length();
  if (len >= width) {                       // too long -> cut
    for (uint8_t i = 0; i < width; i++) Serial.print(text.charAt(i));
    return;
  }
  uint8_t space = width - len;
  uint8_t left  = align == ALIGN_RIGHT ? space : align == ALIGN_CENTER ? space / 2 : 0;
  printRepeat(' ', left);
  text.print();
  printRepeat(' ', space - left);
}

// =====================================================================
//  Headers
// =====================================================================
void showMainHeader(Txt title, Txt subtitle) {
  showDivider('=');
  printPadded(title, CLI_WIDTH, ALIGN_CENTER);
  Serial.println();
  if (subtitle.length()) {
    printPadded(subtitle, CLI_WIDTH, ALIGN_CENTER);
    Serial.println();
  }
  showDivider('=');
  Serial.println();
}

static void (*utilScreenHook)() = nullptr;
void cliSetScreenHook(void (*hook)()) { utilScreenHook = hook; }

void showSubHeader(Txt subtitle) {
  if (utilScreenHook) {                  // e.g. alarm messages, printed ABOVE a new screen
    void (*hook)() = utilScreenHook;
    utilScreenHook = nullptr;            // no recursion
    hook();
    utilScreenHook = hook;
  }
  Serial.println();                      // every screen starts after one blank line
  showDivider('-');
  printPadded(subtitle, CLI_WIDTH, ALIGN_CENTER);
  Serial.println();
  showDivider('-');
}

void showDivider(char c) {
  printRepeat(c, CLI_WIDTH);
  Serial.println();
}

// =====================================================================
//  Message lines
// =====================================================================
static void utilTagLine(const __FlashStringHelper *tag, Txt msg) {
  Serial.print(tag);
  Serial.print(' ');
  msg.print();
  Serial.println();
}

void printOk(Txt msg)    { utilTagLine(F("[ OK ]"), msg); }
void printError(Txt msg) { utilTagLine(F("[FAIL]"), msg); }
void printWarn(Txt msg)  { utilTagLine(F("[WARN]"), msg); }
void printInfo(Txt msg)  { utilTagLine(F("[INFO]"), msg); }

void printAlert(Txt msg) {
  Serial.println();
  showDivider('!');
  Serial.print(F("!!"));
  printPadded(msg, CLI_WIDTH - 4, ALIGN_CENTER);
  Serial.println(F("!!"));
  showDivider('!');
}

// =====================================================================
//  Key : value
// =====================================================================
static void utilKey(Txt key) {
  Serial.print(F("  "));
  printPadded(key, CLI_KEY_WIDTH);
  Serial.print(F(": "));
}

static void utilUnit(Txt unit) {
  if (unit.length()) { Serial.print(' '); unit.print(); }
  Serial.println();
}

void printKeyValue(Txt key, Txt value) {
  utilKey(key);
  value.print();
  Serial.println();
}

void printKeyNumber(Txt key, long value, Txt unit) {
  utilKey(key);
  Serial.print(value);
  utilUnit(unit);
}

void printKeyValueNote(Txt key, Txt value, Txt note) {
  utilKey(key);
  value.print();                                         // never cut the value
  size_t len = value.length();
  printRepeat(' ', len + 2 <= CLI_VALUE_WIDTH ? CLI_VALUE_WIDTH - len : 2);
  Serial.print('(');
  note.print();
  Serial.println(')');
}

void printKeyFloat(Txt key, float value, uint8_t decimals, Txt unit) {
  utilKey(key);
  if (isnan(value)) Serial.print(F("--"));
  else              Serial.print(value, decimals);
  utilUnit(unit);
}

// =====================================================================
//  Badges and menu items
// =====================================================================
void printBadge(Txt text) {
  Serial.print('[');
  text.print();
  Serial.print(']');
}

void printMenuItem(int number, Txt label, Txt note) {
  Serial.print(F("  ["));
  if (number < 10) Serial.print(' ');
  Serial.print(number);
  Serial.print(F("] "));
  if (note.length()) {
    printPadded(label, 24);
    note.print();
  } else {
    label.print();
  }
  Serial.println();
}

// =====================================================================
//  Screen
//  A serial console has no "clear" command. We print blank lines so
//  the old text scrolls out of view (the console stays at the bottom).
// =====================================================================
void clearScreen() {
#if CLI_REAL_CLEAR
  Serial.print(F("\033[2J\033[H"));      // real terminal: clear + cursor to top
#else
  printNewline(CLI_CLEAR_LINES);         // console: push old text out of view
#endif
}

// =====================================================================
//  Animations (only print forward, so they work in every console)
// =====================================================================
void showLoading(Txt msg, unsigned long ms) {
  msg.print();
  unsigned long steps = ms / 250;
  if (steps == 0) steps = 1;
  for (unsigned long i = 0; i < steps; i++) {
    utilWait(250);
    Serial.print('.');
  }
  Serial.println();
}

void showProgressBar(Txt msg, unsigned long ms, uint8_t width) {
  if (width == 0) width = 1;
  unsigned long stepMs = ms / width;
  msg.print();
  Serial.print(F(" ["));
  for (uint8_t i = 0; i < width; i++) {
    utilWait(stepMs);
    Serial.print('#');
  }
  Serial.println(F("] 100%"));
}

// #####################################################################
//  CLI_INPUT
// #####################################################################
/*
 * cli_input.cpp  -  safe user input from the serial monitor
 */

enum : uint8_t { LINE_OK, LINE_TOO_LONG, LINE_CANCEL, LINE_TIMEOUT, LINE_ALARM };

// ---- state (also used to redraw the prompt after an alarm banner) ----
static unsigned long inTimeoutMs = CLI_INPUT_TIMEOUT_MS;
static bool    inWaiting   = false;
static bool    inLastCR    = false;     // to treat CR+LF as one Enter
static Txt     inPrompt("");
static Txt     inSuffix("");
static char   *inBuf  = nullptr;
static uint8_t inLen  = 0;
static bool    inMask = false;
static char    inMenuPrompt[40];
static bool    inQuiet = false;         // pauseScreen: no "Cancelled" message
static bool    inStopOnAlarm = false;   // readMenuChoice(..., true)
static bool  (*inAlarmCheck)() = nullptr;

void cliSetAlarmCheck(bool (*check)()) { inAlarmCheck = check; }

void cliSetInputTimeout(unsigned long ms) { inTimeoutMs = ms; }
bool cliIsWaitingForInput() { return inWaiting; }

// ---------------------------------------------------------------------
//  Prompt
// ---------------------------------------------------------------------
static void inShowPrompt() {
  inPrompt.print();
  inSuffix.print();
}

static void inAsk(Txt prompt, Txt suffix) {
  inPrompt = prompt;
  inSuffix = suffix;
  inShowPrompt();
}

void cliRedrawInput() {
  if (!inWaiting) return;
  inShowPrompt();
#if CLI_ECHO
  for (uint8_t i = 0; i < inLen; i++) Serial.print(inMask ? '*' : inBuf[i]);
#endif
}

// ---------------------------------------------------------------------
//  Error messages with numbers in them
// ---------------------------------------------------------------------
static void inErrorRange(long minV, long maxV) {
  char msg[48];
  snprintf_P(msg, sizeof msg, PSTR("Please enter a number from %ld to %ld."), minV, maxV);
  printError(msg);
}

static void inErrorTooLong(uint8_t maxLen) {
  char msg[40];
  snprintf_P(msg, sizeof msg, PSTR("Too long - max %u characters."), maxLen);
  printError(msg);
}

static void inErrorTooShort(uint8_t minLen) {
  char msg[44];
  snprintf_P(msg, sizeof msg, PSTR("Too short - at least %u characters."), minLen);
  printError(msg);
}

// ---------------------------------------------------------------------
//  ESC handling: arrow keys send ESC [ A  -> ignore them.
//  A single ESC means "cancel".
// ---------------------------------------------------------------------
static bool inSkipEscapeSequence() {
  unsigned long t = millis();
  while (!Serial.available() && msSince(t) < 30) cliIdle();
  if (!Serial.available()) return false;               // lone ESC
  char n = Serial.peek();
  if (n != '[' && n != 'O') return false;
  Serial.read();
  t = millis();
  while (msSince(t) < 30) {
    cliIdle();
    if (Serial.available()) {
      char c = Serial.read();
      if (c >= 0x40 && c <= 0x7E) break;               // last byte of the sequence
      t = millis();
    }
  }
  return true;
}

// ---------------------------------------------------------------------
//  Core: read one line, char by char, never overflowing buf
// ---------------------------------------------------------------------
static uint8_t inReadLine(char *buf, uint8_t size, bool mask) {
  inBuf = buf; inLen = 0; inMask = mask;
  buf[0] = '\0';
  bool tooLong = false;
  unsigned long lastKey = millis();
  inWaiting = true;

  while (true) {
    cliIdle();                                       // keep the system running

    if (inTimeoutMs && msSince(lastKey) >= inTimeoutMs) {
      inWaiting = false;
      Serial.println();
      if (!inQuiet) printWarn(F("No input for a while - cancelled."));
      return LINE_TIMEOUT;
    }
    // urgent alarm while a menu waits and nothing is typed yet: let the menu redraw
    if (inStopOnAlarm && inLen == 0 && inAlarmCheck && inAlarmCheck()) {
      inWaiting = false;
      Serial.println();
      return LINE_ALARM;
    }
    if (!Serial.available()) continue;

    char c = Serial.read();
    lastKey = millis();

    if (c == '\n' && inLastCR) { inLastCR = false; continue; }   // LF after CR
    inLastCR = (c == '\r');

    if (c == '\r' || c == '\n') {                    // Enter
#if CLI_ECHO
      Serial.println();                              // console already moved to a new line
#endif
      buf[inLen] = '\0';
      inWaiting = false;
      if (tooLong) return LINE_TOO_LONG;
      if (inLen == 1 && buf[0] == '!') { if (!inQuiet) printInfo(F("Cancelled.")); return LINE_CANCEL; }
      return LINE_OK;
    }

    if (c == 27 || c == 3) {                         // ESC or Ctrl+C
      if (c == 27 && inSkipEscapeSequence()) continue;
      inWaiting = false;
      buf[0] = '\0';
      Serial.println();
      if (!inQuiet) printInfo(F("Cancelled."));
      return LINE_CANCEL;
    }

    if (c == 8 || c == 127) {                        // Backspace
      if (inLen > 0) {
        inLen--;
        buf[inLen] = '\0';
#if CLI_ECHO
        Serial.print(F("\b \b"));
#endif
      }
      continue;
    }

    if (c < 32 || c > 126) continue;                 // ignore other control characters

    if (inLen < size - 1) {
      buf[inLen++] = c;
      buf[inLen] = '\0';
#if CLI_ECHO
      Serial.print(mask ? '*' : c);
#endif
    } else {
      tooLong = true;                                // keep reading until Enter
    }
  }
}

// ---------------------------------------------------------------------
//  Helpers
// ---------------------------------------------------------------------
static void inTrim(char *s) {
  char *start = s;
  while (*start == ' ') start++;
  if (start != s) memmove(s, start, strlen(start) + 1);
  size_t n = strlen(s);
  while (n > 0 && s[n - 1] == ' ') s[--n] = '\0';
}

static bool inIsDigit(char c)  { return c >= '0' && c <= '9'; }
static bool inIsLetter(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }

// whole number, optional + or -, no overflow
static bool inParseLong(const char *s, long &out) {
  bool neg = false;
  if (*s == '+' || *s == '-') { neg = (*s == '-'); s++; }
  if (*s == '\0') return false;
  unsigned long v = 0;
  for (; *s; s++) {
    if (!inIsDigit(*s)) return false;
    uint8_t d = *s - '0';
    if (v > (2147483648UL - d) / 10) return false;   // would overflow
    v = v * 10 + d;
  }
  if (!neg && v > 2147483647UL) return false;
  out = neg ? (long)(0 - v) : (long)v;
  return true;
}

// decimal number like 25, -3.5, 0.75, 27,5 (comma accepted)
static bool inParseFloat(char *s, float &out) {
  char *p = s;
  if (*p == '+' || *p == '-') p++;
  uint8_t digits = 0, dots = 0;
  for (; *p; p++) {
    if (*p == ',') *p = '.';
    if (*p == '.') { if (++dots > 1) return false; }
    else if (inIsDigit(*p)) digits++;
    else return false;
  }
  if (digits == 0 || digits > 9) return false;
  out = (float)atof(s);
  return true;
}

// ---------------------------------------------------------------------
//  Public input functions
// ---------------------------------------------------------------------
bool readText(Txt prompt, char *buf, uint8_t size, uint8_t minLen, uint8_t rule) {
  if (buf == nullptr || size < 2) return false;
  while (true) {
    inAsk(prompt, "");
    uint8_t r = inReadLine(buf, size, false);
    if (r == LINE_CANCEL || r == LINE_TIMEOUT) { buf[0] = '\0'; return false; }
    if (r == LINE_TOO_LONG) { inErrorTooLong(size - 1); continue; }

    inTrim(buf);
    uint8_t len = strlen(buf);
    if (len == 0 && minLen > 0) { printError(F("Please type something.")); continue; }
    if (len < minLen)           { inErrorTooShort(minLen); continue; }

    bool ok = true;
    for (uint8_t i = 0; i < len && ok; i++) {
      char c = buf[i];
      if (rule == TXT_NO_SPACE && c == ' ') ok = false;
      if (rule == TXT_NAME   && !(inIsLetter(c) || inIsDigit(c) || c == '_')) ok = false;
      if (rule == TXT_DIGITS && !inIsDigit(c)) ok = false;
    }
    if (!ok) {
      if (rule == TXT_NO_SPACE) printError(F("Spaces are not allowed."));
      if (rule == TXT_NAME)     printError(F("Use only letters, digits and _"));
      if (rule == TXT_DIGITS)   printError(F("Use digits only (0-9)."));
      continue;
    }
    return true;
  }
}

bool readPassword(Txt prompt, char *buf, uint8_t size, uint8_t minLen) {
  if (buf == nullptr || size < 2) return false;
  while (true) {
    inAsk(prompt, "");
    uint8_t r = inReadLine(buf, size, true);
    if (r == LINE_CANCEL || r == LINE_TIMEOUT) { buf[0] = '\0'; return false; }
    if (r == LINE_TOO_LONG) { inErrorTooLong(size - 1); continue; }
    uint8_t len = strlen(buf);
    if (len == 0)      { printError(F("Password cannot be empty.")); continue; }
    if (len < minLen)  { inErrorTooShort(minLen); continue; }
    return true;
  }
}

bool readLong(Txt prompt, long &out, long minV, long maxV) {
  char buf[16];
  while (true) {
    inAsk(prompt, "");
    uint8_t r = inReadLine(buf, sizeof buf, false);
    if (r == LINE_CANCEL || r == LINE_TIMEOUT) return false;
    if (r == LINE_TOO_LONG) { printError(F("That number is too long.")); continue; }
    inTrim(buf);
    long v;
    if (buf[0] == '\0')          { printError(F("Please enter a number.")); continue; }
    if (!inParseLong(buf, v)) {
      bool allDigits = true;
      for (char *p = buf + (buf[0] == '-' || buf[0] == '+'); *p; p++) if (!inIsDigit(*p)) allDigits = false;
      if (allDigits) inErrorRange(minV, maxV);       // digits only, just far too big
      else           printError(F("Please enter a whole number (like 25)."));
      continue;
    }
    if (v < minV || v > maxV)    { inErrorRange(minV, maxV); continue; }
    out = v;
    return true;
  }
}

bool readInt(Txt prompt, int &out, int minV, int maxV) {
  long v;
  if (!readLong(prompt, v, minV, maxV)) return false;
  out = (int)v;
  return true;
}

bool readFloat(Txt prompt, float &out, float minV, float maxV, uint8_t decimals) {
  char buf[16];
  while (true) {
    inAsk(prompt, "");
    uint8_t r = inReadLine(buf, sizeof buf, false);
    if (r == LINE_CANCEL || r == LINE_TIMEOUT) return false;
    if (r == LINE_TOO_LONG) { printError(F("That number is too long.")); continue; }
    inTrim(buf);
    float v;
    if (buf[0] == '\0')          { printError(F("Please enter a number.")); continue; }
    if (!inParseFloat(buf, v))   { printError(F("Please enter a number (like 27.5).")); continue; }
    if (v < minV || v > maxV) {
      char a[12], b[12], msg[64];
      dtostrf(minV, 1, decimals, a);
      dtostrf(maxV, 1, decimals, b);
      snprintf_P(msg, sizeof msg, PSTR("Please enter a number from %s to %s."), a, b);
      printError(msg);
      continue;
    }
    out = v;
    return true;
  }
}

bool readYesNo(Txt prompt, bool &out) {
  char buf[6];
  while (true) {
    inAsk(prompt, F(" (y/n): "));
    uint8_t r = inReadLine(buf, sizeof buf, false);
    if (r == LINE_CANCEL || r == LINE_TIMEOUT) return false;
    if (r == LINE_OK) {
      inTrim(buf);
      for (char *p = buf; *p; p++) if (*p >= 'A' && *p <= 'Z') *p += 32;   // lower case
      if (!strcmp(buf, "y") || !strcmp(buf, "yes")) { out = true;  return true; }
      if (!strcmp(buf, "n") || !strcmp(buf, "no"))  { out = false; return true; }
    }
    printError(F("Please type y or n."));
  }
}

int readMenuChoice(int minV, int maxV, bool stopOnAlarm) {
  snprintf_P(inMenuPrompt, sizeof inMenuPrompt, PSTR("\nSelect an option [%d-%d]: "), minV, maxV);
  char buf[8];
  while (true) {
    inAsk(inMenuPrompt, "");
    inStopOnAlarm = stopOnAlarm;
    uint8_t r = inReadLine(buf, sizeof buf, false);
    inStopOnAlarm = false;
    if (r == LINE_ALARM) return -2;
    if (r == LINE_CANCEL || r == LINE_TIMEOUT) return -1;
    inTrim(buf);
    long v;
    if (r == LINE_OK && buf[0] != '\0' && inParseLong(buf, v) && v >= minV && v <= maxV) return (int)v;
    char msg[44];
    snprintf_P(msg, sizeof msg, PSTR("Please choose a number from %d to %d."), minV, maxV);
    printError(msg);
    snprintf_P(inMenuPrompt, sizeof inMenuPrompt, PSTR("Select an option [%d-%d]: "), minV, maxV);
  }
}

bool cliKeyPressed() {
  if (!Serial.available()) return false;
  // use up the whole line, including its Enter (it can arrive a moment later),
  // so the next menu does not see an empty line
  char last = 0;
  unsigned long start = millis();
  while (msSince(start) < 100) {
    if (Serial.available()) {
      last = Serial.read();
      if (last == '\n' || last == '\r') break;
    } else {
      cliIdle();
    }
  }
  inLastCR = (last == '\r');                // a following LF is skipped by the next input
  return true;
}

void pauseScreen() {
  char buf[2];
  Serial.println();
  // Any key works, and so does an empty Enter (where the console allows it).
  inAsk(F("Send any key to continue..."), "");
  inQuiet = true;
  inReadLine(buf, sizeof buf, false);              // anything (or timeout) continues
  inQuiet = false;
}

// #####################################################################
//  SHA256
// #####################################################################
/*
 * sha256.cpp  -  SHA-256 (FIPS 180-4), small version for the Arduino Mega
 */

static const uint32_t SHA_K[64] PROGMEM = {
  0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
  0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
  0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
  0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
  0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
  0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
  0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
  0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2
};

static inline uint32_t shaRotr(uint32_t x, uint8_t n) { return (x >> n) | (x << (32 - n)); }

static void shaCompress(Sha256 &h) {
  uint32_t w[16];
  for (uint8_t i = 0; i < 16; i++) {
    w[i] = ((uint32_t)h.block[i * 4] << 24) | ((uint32_t)h.block[i * 4 + 1] << 16) |
           ((uint32_t)h.block[i * 4 + 2] << 8) | (uint32_t)h.block[i * 4 + 3];
  }
  uint32_t a = h.state[0], b = h.state[1], c = h.state[2], d = h.state[3];
  uint32_t e = h.state[4], f = h.state[5], g = h.state[6], k = h.state[7];

  for (uint8_t i = 0; i < 64; i++) {
    uint32_t wi;
    if (i < 16) {
      wi = w[i];
    } else {                                   // message schedule in a 16-word ring
      uint32_t w15 = w[(i - 15) & 15], w2 = w[(i - 2) & 15];
      uint32_t s0 = shaRotr(w15, 7) ^ shaRotr(w15, 18) ^ (w15 >> 3);
      uint32_t s1 = shaRotr(w2, 17) ^ shaRotr(w2, 19) ^ (w2 >> 10);
      wi = w[i & 15] = w[i & 15] + s0 + w[(i - 7) & 15] + s1;
    }
    uint32_t S1 = shaRotr(e, 6) ^ shaRotr(e, 11) ^ shaRotr(e, 25);
    uint32_t ch = (e & f) ^ (~e & g);
    uint32_t t1 = k + S1 + ch + pgm_read_dword(&SHA_K[i]) + wi;
    uint32_t S0 = shaRotr(a, 2) ^ shaRotr(a, 13) ^ shaRotr(a, 22);
    uint32_t mj = (a & b) ^ (a & c) ^ (b & c);
    uint32_t t2 = S0 + mj;
    k = g; g = f; f = e; e = d + t1;
    d = c; c = b; b = a; a = t1 + t2;
  }
  h.state[0] += a; h.state[1] += b; h.state[2] += c; h.state[3] += d;
  h.state[4] += e; h.state[5] += f; h.state[6] += g; h.state[7] += k;
}

void sha256Init(Sha256 &h) {
  static const uint32_t init[8] PROGMEM = {
    0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19
  };
  for (uint8_t i = 0; i < 8; i++) h.state[i] = pgm_read_dword(&init[i]);
  h.blockLen = 0;
  h.totalLen = 0;
}

void sha256Update(Sha256 &h, const uint8_t *data, size_t len) {
  for (size_t i = 0; i < len; i++) {
    h.block[h.blockLen++] = data[i];
    if (h.blockLen == 64) { shaCompress(h); h.blockLen = 0; }
  }
  h.totalLen += len;
}

void sha256Final(Sha256 &h, uint8_t out[32]) {
  uint32_t bits = h.totalLen * 8;            // enough for our small inputs
  h.block[h.blockLen++] = 0x80;
  if (h.blockLen > 56) {
    while (h.blockLen < 64) h.block[h.blockLen++] = 0;
    shaCompress(h);
    h.blockLen = 0;
  }
  while (h.blockLen < 56) h.block[h.blockLen++] = 0;
  h.block[56] = 0; h.block[57] = 0; h.block[58] = 0; h.block[59] = 0;  // high 32 bits of length
  h.block[60] = bits >> 24; h.block[61] = bits >> 16; h.block[62] = bits >> 8; h.block[63] = bits;
  shaCompress(h);
  for (uint8_t i = 0; i < 8; i++) {
    out[i * 4]     = h.state[i] >> 24;
    out[i * 4 + 1] = h.state[i] >> 16;
    out[i * 4 + 2] = h.state[i] >> 8;
    out[i * 4 + 3] = h.state[i];
  }
  memset(&h, 0, sizeof h);                   // wipe
}

// =====================================================================
//  Secrets
// =====================================================================
void secretMakeSalt(uint8_t salt[8], uint16_t extra) {
  static uint16_t counter = 0;
  Sha256 h;
  sha256Init(h);
  for (uint8_t i = 0; i < 32; i++) {
    uint16_t a = analogRead(RANDOM_NOISE_PIN);
    unsigned long m = micros();
    sha256Update(h, (const uint8_t *)&a, sizeof a);
    sha256Update(h, (const uint8_t *)&m, sizeof m);
  }
  counter++;
  sha256Update(h, (const uint8_t *)&extra, sizeof extra);
  sha256Update(h, (const uint8_t *)&counter, sizeof counter);
  uint8_t out[32];
  sha256Final(h, out);
  memcpy(salt, out, 8);
}

void secretHash(const uint8_t salt[8], char tag, const char *secret, uint8_t out[32]) {
  Sha256 h;
  sha256Init(h);
  sha256Update(h, salt, 8);
  sha256Update(h, (const uint8_t *)&tag, 1);
  sha256Update(h, (const uint8_t *)secret, strlen(secret));
  sha256Final(h, out);
  for (uint8_t r = 1; r < HASH_ROUNDS; r++) {
    sha256Init(h);
    sha256Update(h, out, 32);
    sha256Update(h, salt, 8);
    sha256Final(h, out);
    if ((r & 7) == 0) cliIdle();               // keep the system running
  }
}

bool secretSame(const uint8_t *a, const uint8_t *b) {
  uint8_t diff = 0;
  for (uint8_t i = 0; i < 32; i++) diff |= a[i] ^ b[i];
  return diff == 0;
}

// #####################################################################
//  STORAGE
// #####################################################################
/*
 * storage.cpp  -  EEPROM layout and start-up check
 */


static uint16_t stBootCount = 0;
static bool     stFormatted = false;

void storageWrite(uint16_t addr, const void *data, uint16_t len) {
  const uint8_t *p = (const uint8_t *)data;
  for (uint16_t i = 0; i < len; i++) {
    EEPROM.update(addr + i, p[i]);          // writes only if the byte changed (less wear)
    if ((i & 15) == 15) cliIdle();          // each write takes ~3.3 ms: keep the system running
  }
}

void storageRead(uint16_t addr, void *data, uint16_t len) {
  uint8_t *p = (uint8_t *)data;
  for (uint16_t i = 0; i < len; i++) p[i] = EEPROM.read(addr + i);
}

void storageFill(uint16_t addr, uint8_t value, uint16_t len) {
  for (uint16_t i = 0; i < len; i++) {
    EEPROM.update(addr + i, value);
    if ((i & 15) == 15) cliIdle();
  }
}

void storageFormat() {
  storageFill(EE_USERS_ADDR, 0x00, MAX_USERS * EE_USER_SIZE);       // no users
  storageFill(EE_LOG_ADDR, 0xFF, LOG_EEPROM_SIZE * EE_LOG_ENTRY);   // empty log
  storageFill(EE_DOOR_ADDR, 0xFF, EE_DOOR_SIZE);                    // door code: default
  storageFill(EE_SETTINGS_ADDR, 0xFF, EE_SETTINGS_SIZE);            // settings: defaults
  StorageHeader h;
  memset(&h, 0, sizeof h);
  memcpy(h.magic, "SAF1", 4);
  h.version = EE_VERSION;
  h.bootCount = stBootCount;
  storageWrite(EE_HEADER_ADDR, &h, sizeof h);
}

void storageBegin() {
  StorageHeader h;
  storageRead(EE_HEADER_ADDR, &h, sizeof h);
  bool valid = memcmp(h.magic, "SAF1", 4) == 0 && h.version == EE_VERSION;

  if (!valid) {
    stBootCount = 1;
    stFormatted = true;
    storageFormat();
    return;
  }
  stBootCount = h.bootCount + 1;
  if (stBootCount == 0) stBootCount = 1;    // after 65535 starts
  h.bootCount = stBootCount;
  storageWrite(EE_HEADER_ADDR, &h, sizeof h);
}

bool     storageWasFormatted() { return stFormatted; }
uint16_t storageBootCount()    { return stBootCount; }

// #####################################################################
//  EVENTLOG
// #####################################################################
/*
 * eventlog.cpp  -  activity log (RAM + EEPROM)
 */

// ---- event names (in flash) and which ones are saved to EEPROM ----
static const char LN0[]  PROGMEM = "SYSTEM START";
static const char LN1[]  PROGMEM = "FIRST SETUP";
static const char LN2[]  PROGMEM = "NEW ACCOUNT";
static const char LN3[]  PROGMEM = "LOGIN";
static const char LN4[]  PROGMEM = "LOGOUT";
static const char LN5[]  PROGMEM = "AUTO LOGOUT";
static const char LN6[]  PROGMEM = "WRONG PASSWORD";
static const char LN7[]  PROGMEM = "ACCOUNT LOCKED";
static const char LN8[]  PROGMEM = "UNKNOWN USER";
static const char LN9[]  PROGMEM = "PASSWORD CHANGED";
static const char LN10[] PROGMEM = "FORGOT PW RESET";
static const char LN11[] PROGMEM = "WRONG ANSWER";
static const char LN12[] PROGMEM = "ADMIN PW RESET";
static const char LN13[] PROGMEM = "USER DELETED";
static const char LN14[] PROGMEM = "ROLE CHANGED";
static const char LN15[] PROGMEM = "QUESTION CHANGED";
static const char LN16[] PROGMEM = "FACTORY RESET";
static const char LN17[] PROGMEM = "USER DATA DAMAGED";
static const char LN18[] PROGMEM = "FIRE DETECTED";
static const char LN19[] PROGMEM = "FIRE OVER";
static const char LN20[] PROGMEM = "GAS LEAKAGE";
static const char LN21[] PROGMEM = "GAS NORMAL";
static const char LN22[] PROGMEM = "RAIN STARTED";
static const char LN23[] PROGMEM = "RAIN STOPPED";
static const char LN24[] PROGMEM = "TEMP SENSOR ERROR";
static const char LN25[] PROGMEM = "TEMP SENSOR OK";
static const char LN26[] PROGMEM = "AC ON";
static const char LN27[] PROGMEM = "HEATER ON";
static const char LN28[] PROGMEM = "AC/HEATER OFF";
static const char LN29[] PROGMEM = "BUZZERS SILENCED";
static const char LN30[] PROGMEM = "DOOR OPEN (KEYPAD)";
static const char LN31[] PROGMEM = "DOOR OPEN (CLI)";
static const char LN32[] PROGMEM = "WRONG DOOR CODE";
static const char LN33[] PROGMEM = "KEYPAD LOCKED";
static const char LN34[] PROGMEM = "DOOR CODE CHANGED";
static const char LN35[] PROGMEM = "DOOR LOCKED";
static const char LN36[] PROGMEM = "GATE OPENING";
static const char LN37[] PROGMEM = "GATE CLOSED";
static const char LN38[] PROGMEM = "GATE MANUAL";
static const char LN39[] PROGMEM = "GATE AUTO";
static const char LN40[] PROGMEM = "PUMP ON";
static const char LN41[] PROGMEM = "PUMP OFF";
static const char LN42[] PROGMEM = "PUMP TIMEOUT";
static const char LN43[] PROGMEM = "SOIL SENSOR ERROR";
static const char LN44[] PROGMEM = "SOIL SENSOR OK";
static const char LN45[] PROGMEM = "PUMP MANUAL";
static const char LN46[] PROGMEM = "PUMP AUTO";
static const char LN47[] PROGMEM = "SOLAR FAULT";
static const char LN48[] PROGMEM = "SOLAR FAULT RESET";
static const char LN49[] PROGMEM = "SETTING CHANGED";
static const char LN50[] PROGMEM = "SETTINGS RESET";

static const char *const LOG_NAMES[LOG_CODE_COUNT] PROGMEM = {
  LN0, LN1, LN2, LN3, LN4, LN5, LN6, LN7, LN8, LN9, LN10, LN11, LN12, LN13, LN14, LN15, LN16, LN17,
  LN18, LN19, LN20, LN21, LN22, LN23, LN24, LN25, LN26, LN27, LN28, LN29,
  LN30, LN31, LN32, LN33, LN34, LN35, LN36, LN37, LN38, LN39, LN40, LN41, LN42, LN43, LN44, LN45, LN46,
  LN47, LN48, LN49, LN50
};

// 0 = RAM only, 1 = also saved in EEPROM, 2 = saved, but at most once a minute
static const uint8_t LOG_IMPORTANT[LOG_CODE_COUNT] PROGMEM = {
  1, 1, 1, 1, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,     // users
  2, 2, 2, 2, 0, 0, 2, 2, 0, 0, 0, 1,                       // sensors
  1, 1, 1, 1, 1, 0, 0, 0, 1, 0, 0, 0, 2, 2, 2, 1, 0,  // door, gate, pump
  2, 1, 1, 1                           // solar, settings
};
static_assert(sizeof(LOG_IMPORTANT) == LOG_CODE_COUNT, "one entry per log code");
static_assert(sizeof(LOG_NAMES) / sizeof(LOG_NAMES[0]) == LOG_CODE_COUNT, "one name per log code");

static unsigned long logLastSaved[LOG_CODE_COUNT];   // millis() of the last EEPROM save, per code
static bool          logSavedOnce[LOG_CODE_COUNT];


static LogEntry logRam[LOG_RAM_SIZE];
static uint8_t  logRamCount = 0, logRamNext = 0;
static uint32_t logNextSeq = 0;              // sequence number for the next EEPROM entry

void formatDuration(char *buf, unsigned long s) {
  unsigned long h = s / 3600;
  snprintf_P(buf, 12, PSTR("%02lu:%02lu:%02lu"), h, (s / 60) % 60, s % 60);
}

static uint16_t logSlotAddr(uint8_t slot) { return EE_LOG_ADDR + (uint16_t)slot * EE_LOG_ENTRY; }

void logBegin() {
  // find the newest saved entry: highest sequence number
  uint32_t newest = 0;
  bool any = false;
  for (uint8_t i = 0; i < LOG_EEPROM_SIZE; i++) {
    uint32_t seq;
    storageRead(logSlotAddr(i), &seq, sizeof seq);
    if (seq == 0xFFFFFFFFUL) continue;
    if (!any || seq > newest) { newest = seq; any = true; }
  }
  logNextSeq = any ? newest + 1 : 0;
}

void logEvent(LogCode code, const char *who) {
  if (code >= LOG_CODE_COUNT) return;

  uint8_t level = pgm_read_byte(&LOG_IMPORTANT[code]);
  bool save = level == 1;
  if (level == 2) {
    save = !logSavedOnce[code] || msSince(logLastSaved[code]) >= 60000UL;
    if (save) { logSavedOnce[code] = true; logLastSaved[code] = millis(); }
  }

  LogEntry e;
  e.seq     = save ? logNextSeq++ : 0xFFFFFFFFUL;   // reserve the number first (safe if a
                                                    // sensor alarm logs while we are writing)
  e.boot    = storageBootCount();
  e.seconds = millis() / 1000UL;
  e.code    = code;
  strncpy(e.who, who ? who : "", sizeof e.who - 1);
  e.who[sizeof e.who - 1] = '\0';

  // RAM ring (reserve the slot first, for the same reason)
  uint8_t slot = logRamNext;
  logRamNext = (logRamNext + 1) % LOG_RAM_SIZE;
  if (logRamCount < LOG_RAM_SIZE) logRamCount++;
  logRam[slot] = e;

  // EEPROM ring (important events only). The slot comes from the sequence
  // number, so no "position" byte is rewritten every time.
  if (save) storageWrite(logSlotAddr(e.seq % LOG_EEPROM_SIZE), &e, sizeof e);
}

void logClearAll() {
  storageFill(EE_LOG_ADDR, 0xFF, LOG_EEPROM_SIZE * EE_LOG_ENTRY);
  logNextSeq = 0;
  logRamCount = 0;
  logRamNext = 0;
}

// ---- printing ----
static void logPrintHeader() {
  Serial.print(F("  "));
  printPadded(F("RUN"), 6);              // RUN #3 = the 3rd time the system was switched on
  printPadded(F("TIME"), 10);
  printPadded(F("EVENT"), 19);
  Serial.println(F("USER"));
  Serial.print(F("  "));
  printRepeat('-', CLI_WIDTH - 2);
  Serial.println();
}

static void logPrintEntry(const LogEntry &e) {
  char buf[12];
  Serial.print(F("  #"));
  snprintf_P(buf, sizeof buf, PSTR("%u"), e.boot);
  printPadded(buf, 5);
  formatDuration(buf, e.seconds);
  printPadded(buf, 10);
  if (e.code < LOG_CODE_COUNT) {
    printPadded((const __FlashStringHelper *)pgm_read_ptr(&LOG_NAMES[e.code]), 19);
  } else {
    printPadded(F("?"), 19);
  }
  Serial.println(e.who[0] ? e.who : "-");
}

void logShowRecent() {
  if (logRamCount == 0) { printInfo(F("No events yet.")); return; }
  logPrintHeader();
  // newest first
  for (uint8_t i = 0; i < logRamCount; i++) {
    uint8_t idx = (logRamNext + LOG_RAM_SIZE - 1 - i) % LOG_RAM_SIZE;
    logPrintEntry(logRam[idx]);
  }
}

void logShowSaved() {
  if (logNextSeq == 0) { printInfo(F("No saved events yet.")); return; }
  logPrintHeader();
  uint8_t shown = 0;
  // newest first: walk back from the last sequence number
  for (uint32_t n = 0; n < LOG_EEPROM_SIZE && n < logNextSeq; n++) {
    uint32_t seq = logNextSeq - 1 - n;
    LogEntry e;
    storageRead(logSlotAddr(seq % LOG_EEPROM_SIZE), &e, sizeof e);
    if (e.seq != seq) continue;              // slot empty or overwritten
    logPrintEntry(e);
    shown++;
  }
  if (shown == 0) printInfo(F("No saved events yet."));
}
