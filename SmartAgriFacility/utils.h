/*
 * utils.h  -  Smart Agricultural Facility Management System
 * ---------------------------------------------------------------------
 * UTILS: tools used by everything else
 *   CLI OUTPUT   headers, messages, aligned values, work lines
 *   CLI INPUT    readText, readInt, readFloat, readPassword, menus (never crash)
 *   SHA256       password / code hashing
 *   STORAGE      EEPROM layout and start-up check
 *   EVENTLOG     activity log (RAM + EEPROM)
 */
#pragma once
#include <Arduino.h>
#include <EEPROM.h>
#include "config.h"

// #####################################################################
//  CLI_UTILS
// #####################################################################
/*
 * cli_utils.h  -  clean, well-aligned CLI output (plain text)
 * ---------------------------------------------------------------------
 *  Every function accepts normal text ("abc", char arrays) AND flash text
 *  F("abc"). Use F("...") for fixed text: it stays in flash and saves RAM.
 *
 *  Example:
 *    showMainHeader(F("SMART AGRICULTURAL FACILITY"));
 *    printOk(F("User saved"));                       // [ OK ] User saved
 *    printKeyValue(F("Gate"), F("CLOSED"));          //   Gate          : CLOSED
 *    printKeyNumber(F("Distance"), 98, F("cm"));     //   Distance      : 98 cm
 *    showLoading(F("Saving"), 1500);                 // Saving......
 */

// ---------------------------------------------------------------------
//  Txt : one type for both kinds of text
// ---------------------------------------------------------------------
struct Txt {
  const char *p;
  bool pgm;                                   // true = text is in flash (F("..."))
  Txt(const char *s) : p(s ? s : ""), pgm(false) {}
  Txt(const __FlashStringHelper *s) : p((const char *)s), pgm(true) {}
  size_t length() const;
  char   charAt(size_t i) const;
  void   print() const;
};

enum Align : uint8_t { ALIGN_LEFT, ALIGN_RIGHT, ALIGN_CENTER };

// ---- alignment helpers ----
void printPadded(Txt text, uint8_t width, Align align = ALIGN_LEFT);   // pads or cuts to width
void printRepeat(char c, uint8_t count);
void printNewline(uint8_t count = 1);

// ---- headers and dividers ----
void showMainHeader(Txt title, Txt subtitle = "");   // ===== / title / subtitle / =====
void showSubHeader(Txt subtitle);        // ----- / title / -----
void showDivider(char c = '-');

// ---- message lines ----
void printOk(Txt msg);                   // [ OK ] msg
void printError(Txt msg);                // [FAIL] msg
void printWarn(Txt msg);                 // [WARN] msg
void printInfo(Txt msg);                 // [INFO] msg
void printAlert(Txt msg);                // !!!!! big alarm banner !!!!!

// ---- aligned "key : value" lines ----
void printKeyValue(Txt key, Txt value);
void printKeyNumber(Txt key, long value, Txt unit = "");
void printKeyFloat(Txt key, float value, uint8_t decimals, Txt unit = "");
void printKeyValueNote(Txt key, Txt value, Txt note);       //   Fire sensor   : 900      (alarm below 200)

// ---- small labels and menus ----
void printBadge(Txt text);                         // [SAFE]
void printMenuItem(int number, Txt label, Txt note = "");   //  [ 1] Live Dashboard   note

// ---- screen ----
void clearScreen();                      // pushes old text out of view

// ---- work in progress:   [....] Saving account ... done ----
void workStart(Txt msg);                 // call before slow work (hashing, saving)
void workDone(bool ok);                  // prints "done" or "failed" and ends the line

// ---- animations (the system keeps running while they play) ----
void showLoading(Txt msg, unsigned long ms);                            // Saving......
void showProgressBar(Txt msg, unsigned long ms, uint8_t width = 20);    // Saving [##########] 100%

// ---------------------------------------------------------------------
//  Idle hook: a function that is called again and again while the CLI
//  waits (animations, waiting for input). In the full project this runs
//  all sensors, so fire / gas / gate keep working during menus.
// ---------------------------------------------------------------------
void cliSetIdleHook(void (*hook)());
void cliIdle();

// Screen hook: called at the start of every showSubHeader(), i.e. before a new
// screen is drawn. Used to print waiting alarm messages above the screen,
// never in the middle of it.
void cliSetScreenHook(void (*hook)());

// #####################################################################
//  CLI_INPUT
// #####################################################################
/*
 * cli_input.h  -  safe user input from the serial monitor
 * ---------------------------------------------------------------------
 *  Every function:
 *    - checks the input and asks again until it is valid
 *    - never crashes (no buffer overflow, no number overflow)
 *    - keeps the system running while it waits (calls cliIdle())
 *    - returns false if the user cancels or does not type for
 *      CLI_INPUT_TIMEOUT_MS (2 min).  Always check the result!
 *
 *  Cancel:  type  !  and send it   (or press ESC in PuTTY)
 *
 *  Set CLI_ECHO in config.h to match your console.
 *  Arduino IDE Serial Monitor: line ending = "Newline" (or "Both NL & CR").
 *  Note: the Cirkit console itself shows what you send ("> secret1"), so a
 *  password is visible there. In PuTTY / Arduino IDE it shows as ****.
 *
 *  Example:
 *    char name[16];
 *    if (!readText(F("Username: "), name, sizeof name, 3, TXT_NAME)) return;
 *
 *    int age;
 *    if (!readInt(F("Age: "), age, 1, 120)) return;
 *
 *    float limit;
 *    if (!readFloat(F("AC on above (C): "), limit, 10.0, 45.0)) return;
 */

// rules for readText()
enum : uint8_t {
  TXT_ANY      = 0,   // any printable text, spaces allowed
  TXT_NO_SPACE = 1,   // no spaces
  TXT_NAME     = 2,   // letters, digits and _ only (usernames)
  TXT_DIGITS   = 3    // digits only (keypad codes)
};

// ---- input functions (true = got a valid value) ----
bool readText(Txt prompt, char *buf, uint8_t size, uint8_t minLen = 1, uint8_t rule = TXT_ANY);
bool readPassword(Txt prompt, char *buf, uint8_t size, uint8_t minLen = 1);   // shows ****
bool readInt(Txt prompt, int &out, int minV, int maxV);
bool readLong(Txt prompt, long &out, long minV, long maxV);
bool readFloat(Txt prompt, float &out, float minV, float maxV, uint8_t decimals = 2);
bool readYesNo(Txt prompt, bool &out);
// returns the choice, -1 if cancelled / timed out,
// or -2 if stopOnAlarm is true and an urgent alarm came (redraw the screen)
int  readMenuChoice(int minV, int maxV, bool stopOnAlarm = false);
void pauseScreen();                             // "Press Enter to continue..."

// ---- for live screens (dashboard) ----
bool cliKeyPressed();          // true if the user sent anything (it is used up)

// ---- settings ----
void cliSetInputTimeout(unsigned long ms);      // 0 = wait forever
void cliSetAlarmCheck(bool (*check)());         // "is there an urgent alarm?" (for stopOnAlarm)

// ---- for alarm banners ----
bool cliIsWaitingForInput();   // true while one of the functions above is waiting
void cliRedrawInput();         // prints the prompt + what was typed again (after a banner)

// #####################################################################
//  SHA256
// #####################################################################
/*
 * sha256.h  -  SHA-256 hash (no library needed)
 * ---------------------------------------------------------------------
 *  Turns any data into a 32-byte "fingerprint". The same input always
 *  gives the same fingerprint, but the input cannot be recovered from it.
 *  Used to store passwords and security answers safely.
 *
 *  Example:
 *    Sha256 h;
 *    sha256Init(h);
 *    sha256Update(h, (const uint8_t *)"abc", 3);
 *    uint8_t out[32];
 *    sha256Final(h, out);
 */

struct Sha256 {
  uint32_t state[8];
  uint8_t  block[64];
  uint8_t  blockLen;
  uint32_t totalLen;      // bytes hashed so far
};

void sha256Init(Sha256 &h);
void sha256Update(Sha256 &h, const uint8_t *data, size_t len);
void sha256Final(Sha256 &h, uint8_t out[32]);

// ---------------------------------------------------------------------
//  Secrets (passwords, security answers, door code)
// ---------------------------------------------------------------------
// 8 random bytes: analog noise + exact timing (+ any extra number, e.g. boot count)
void secretMakeSalt(uint8_t salt[8], uint16_t extra);
// SHA-256(salt + tag + secret), repeated HASH_ROUNDS times. tag separates
// kinds of secrets ('P' password, 'A' answer, 'K' keypad code).
void secretHash(const uint8_t salt[8], char tag, const char *secret, uint8_t out[32]);
// compare two 32-byte hashes without stopping early (no timing hints)
bool secretSame(const uint8_t *a, const uint8_t *b);

// #####################################################################
//  STORAGE
// #####################################################################
/*
 * storage.h  -  EEPROM layout and start-up check
 * ---------------------------------------------------------------------
 *  The Mega has 4096 bytes of EEPROM (kept when power is off).
 *
 *    address   size   what
 *    0         16     header: "SAF1", version, boot counter
 *    16        744    users   (8 x 93 bytes)
 *    768       672    activity log (32 x 21 bytes)
 *    1472      48     door keypad code (hashed)
 *    1520      64     settings (limits and times)
 *    1584      ...    free (about 2.5 KB)
 *    ...              free
 *
 *  At start-up the header is checked. If it is missing (new board) or
 *  from another program, the EEPROM is formatted: no users, empty log.
 */

const uint16_t EE_HEADER_ADDR   = 0;
const uint16_t EE_USERS_ADDR    = 16;
const uint16_t EE_USER_SIZE     = 93;
const uint16_t EE_LOG_ADDR      = 768;
const uint16_t EE_LOG_ENTRY     = 21;
const uint16_t EE_DOOR_ADDR     = 1472;
const uint16_t EE_DOOR_SIZE     = 48;
const uint16_t EE_SETTINGS_ADDR = 1520;
const uint16_t EE_SETTINGS_SIZE = 64;

const uint8_t  EE_VERSION       = 1;

struct __attribute__((packed)) StorageHeader {
  char     magic[4];      // "SAF1"
  uint8_t  version;
  uint16_t bootCount;
  uint8_t  reserved[9];
};
static_assert(sizeof(StorageHeader) == 16, "header must be 16 bytes");


void     storageBegin();          // call once in setup(), before users/log
bool     storageWasFormatted();   // true if this start had to format the EEPROM
uint16_t storageBootCount();      // how many times the system has started
void     storageFormat();         // erase users + log (factory reset)

// helpers
void storageWrite(uint16_t addr, const void *data, uint16_t len);   // only changed bytes are written
void storageRead(uint16_t addr, void *data, uint16_t len);
void storageFill(uint16_t addr, uint8_t value, uint16_t len);

// #####################################################################
//  EVENTLOG
// #####################################################################
/*
 * eventlog.h  -  activity log
 * ---------------------------------------------------------------------
 *  Two logs:
 *    RAM log    : last 16 events of ANY kind (lost at power-off)
 *    EEPROM log : last 32 IMPORTANT events (kept after power-off)
 *                 Sensor alarms are saved at most once a minute each,
 *                 so a flickering sensor cannot wear out the EEPROM.
 *
 *  Times are "time since power-on" (there is no clock), and each entry
 *  saves the boot number, e.g.   Boot #7  00:12:45  LOGIN  ali
 *
 *  Example:
 *    logEvent(LOG_LOGIN, "ali");
 *    logEvent(LOG_BOOT);
 */

// Add new events at the END (saved entries store the number).
enum LogCode : uint8_t {
  LOG_BOOT,            // system started
  LOG_FIRST_SETUP,     // EEPROM was empty / formatted
  LOG_REGISTER,        // new account
  LOG_LOGIN,
  LOG_LOGOUT,
  LOG_AUTO_LOGOUT,     // session timed out
  LOG_LOGIN_FAIL,      // wrong password
  LOG_LOCKED,          // too many wrong passwords
  LOG_UNKNOWN_USER,    // login with a name that does not exist
  LOG_PW_CHANGED,      // user changed own password
  LOG_PW_FORGOT,       // reset with security question
  LOG_ANSWER_FAIL,     // wrong security answer
  LOG_PW_RESET_ADMIN,  // admin reset someone's password
  LOG_USER_DELETED,
  LOG_ROLE_CHANGED,
  LOG_QUESTION_CHANGED,
  LOG_FACTORY_RESET,
  LOG_USER_DAMAGED,    // a user record failed its check and was removed
  // ---- sensors (Step 3) ----
  LOG_FIRE,
  LOG_FIRE_END,
  LOG_GAS,
  LOG_GAS_END,
  LOG_RAIN,
  LOG_RAIN_END,
  LOG_TEMP_ERR,
  LOG_TEMP_OK,
  LOG_AC_ON,
  LOG_HEATER_ON,
  LOG_CLIMATE_OFF,
  LOG_BUZZER_MUTED,
  // ---- door, gate, irrigation (Part 3b) ----
  LOG_DOOR_OPEN_KEYPAD,
  LOG_DOOR_OPEN_CLI,
  LOG_DOOR_WRONG,
  LOG_KEYPAD_LOCKED,
  LOG_DOOR_CODE_CHANGED,
  LOG_DOOR_LOCKED,
  LOG_GATE_OPENING,
  LOG_GATE_CLOSED,
  LOG_GATE_MANUAL,
  LOG_GATE_AUTO,
  LOG_PUMP_ON,
  LOG_PUMP_OFF,
  LOG_PUMP_TIMEOUT,
  LOG_SOIL_ERR,
  LOG_SOIL_OK,
  LOG_PUMP_MANUAL,
  LOG_PUMP_AUTO,
  // ---- solar, settings (Part 3c) ----
  LOG_SOLAR_FAULT,
  LOG_SOLAR_RESET,
  LOG_SETTING_CHANGED,
  LOG_SETTINGS_RESET,
  LOG_CODE_COUNT
};

// ---- one entry: 21 bytes ----
struct __attribute__((packed)) LogEntry {
  uint32_t seq;           // 0xFFFFFFFF = empty slot
  uint16_t boot;
  uint32_t seconds;       // time since power-on
  uint8_t  code;
  char     who[10];       // user name (shortened), "" if none
};
static_assert(sizeof(LogEntry) == 21, "LogEntry must be 21 bytes (EEPROM layout)");

void logBegin();                                  // call after storageBegin()
void logEvent(LogCode code, const char *who = "");
void logShowRecent();                             // print the RAM log
void logShowSaved();                              // print the EEPROM log
void logClearAll();                               // used by factory reset

// "hh:mm:ss" from seconds (buf needs 12 chars)
void formatDuration(char *buf, unsigned long seconds);
