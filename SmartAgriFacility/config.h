/*
 * config.h  -  Smart Agricultural Facility Management System
 * ---------------------------------------------------------------------
 *  All settings and pins in one place.
 */
#pragma once
#include <Arduino.h>

// ---------------------------------------------------------------------
//  msSince(t): milliseconds since time t (from millis()).
//  Safe version of  millis() - t :
//    - if the clock reads slightly BACKWARDS (seen in simulators), the
//      plain subtraction would give a huge number; this returns 0 instead
//    - still correct when millis() rolls over after 49 days
//  Use it for EVERY timer:  if (msSince(lastRead) >= 2000) { ... }
//  (A macro, not a function: the Arduino IDE puts its own function list
//   before the first function in the file, which must come after all types.)
// ---------------------------------------------------------------------
#define msSince(t) ((long)(millis() - (unsigned long)(t)) > 0 ? (millis() - (unsigned long)(t)) : 0UL)

// =====================================================================
//  SERIAL / CLI
// =====================================================================
#define SERIAL_BAUD            115200    // set the same speed in your serial monitor

// Show what the user typed?
//   0 = Cirkit Designer console (it already shows what you send, like "> 0")
//   1 = Arduino IDE Serial Monitor, PuTTY, Tera Term
#define CLI_ECHO               0

#define CLI_WIDTH              50        // width of headers and dividers (characters)
#define CLI_KEY_WIDTH          14        // width of the "key" column in key : value lines
#define CLI_VALUE_WIDTH        8         // width of the value before a (note)
// Work lines "[....] Saving account ... done":
//   0 = the line appears when the work is finished (Cirkit / Arduino IDE consoles
//       only show complete lines, so moving dots cannot be seen there)
//   1 = dots move while the work runs (PuTTY / Tera Term)
#define CLI_ANIMATION          0
#define CLI_CLEAR_LINES        40        // blank lines printed by clearScreen()
// "Clear screen": a program cannot clear the Cirkit / Arduino IDE console (use its
// own clear button). PuTTY / Tera Term CAN be cleared: set this to 1 there.
#define CLI_REAL_CLEAR         0
#define CLI_INPUT_TIMEOUT_MS   120000UL  // no typing for 2 min -> input is cancelled (0 = never)

// =====================================================================
//  USERS AND LOGIN
// =====================================================================
// Cirkit Designer starts every simulation with an EMPTY EEPROM (like a new
// board), so accounts are gone after each run. With this option, an empty
// EEPROM gets a test ADMIN account automatically, so you can log in at once.
//   1 = simulator (test account admin / admin123)
//   0 = real board (first setup asks you to create the ADMIN)   <- use 0 for real use!
#define SIMULATOR_TEST_ACCOUNT 1
#define TEST_ADMIN_NAME        "admin"
#define TEST_ADMIN_PASSWORD    "admin123"

#define MAX_USERS              8         // accounts stored in EEPROM
#define USERNAME_MIN           3
#define USERNAME_MAX           15        // letters, digits and _
#define PASSWORD_MIN           6         // must contain a letter and a digit
#define PASSWORD_MAX           20
#define ANSWER_MAX             30        // security answer length

#define LOGIN_MAX_TRIES        3         // wrong passwords in a row ...
#define LOGIN_LOCK_MS          60000UL   // ... lock that account for 60 s
#define SESSION_TIMEOUT_MS     300000UL  // no activity for 5 min -> automatic logout

#define HASH_ROUNDS            32        // repeat SHA-256 this many times (slows down guessing)
#define RANDOM_NOISE_PIN       A3        // unused analog pin, its noise makes the random salt

// =====================================================================
//  ACTIVITY LOG
// =====================================================================
#define LOG_RAM_SIZE           16        // last events in RAM (all events, lost at power-off)
#define LOG_EEPROM_SIZE        32        // last important events kept in EEPROM

// =====================================================================
//  SENSORS  (calibrate these for your parts)
//  The limits below are DEFAULTS: an ADMIN can change them in the
//  Settings menu (saved in EEPROM). Factory reset brings these back.
// =====================================================================
#define FIRE_THRESHOLD         200       // flame sensor AO: BELOW this = fire
#define GAS_THRESHOLD          120       // gas sensor AO: AT/ABOVE this = leak (Cirkit 120, real MQ ~300-400)
#define GAS_WARMUP_MS          0UL       // 0 in Cirkit, 60000 on real hardware (MQ heater warm-up)
#define RAIN_THRESHOLD         500       // rain sensor AO: BELOW this = wet

#define SENSOR_SETTLE_MS       3000UL    // ignore fire/gas/rain alarms for 3 s after power-on
                                         // (sensors give random values while they start)
#define ALARM_CONFIRM_READS    3         // fire/gas: this many alarm readings in a row (50 ms apart)
#define ALARM_CLEAR_MS         2000UL    // fire/gas: must be normal this long before the alarm stops
#define BUZZER_MUTE_MS         120000UL  // "silence buzzers" lasts 2 min (LEDs stay on)

// ---- Climate (DHT22) ----
#define AC_ON_ABOVE_C          27.0      // blue LED (AC) above this
#define HEATER_ON_BELOW_C      5.0       // red LED (heater) below this
#define DHT_READ_MS            2000UL    // DHT22 can be read every 2 s
#define DHT_FAILS_FOR_ERROR    3         // 3 failed reads (6 s) = TEMP SENSOR ERROR

// ---- Door lock (keypad + servo on pin 22) ----
#define DOOR_DEFAULT_CODE      "1234"    // used until an ADMIN sets a new code (stored hashed)
#define DOOR_CODE_MIN          4         // keypad code length (digits)
#define DOOR_CODE_MAX          8
#define DOOR_AUTOLOCK_MS       15000UL   // door locks again after 15 s
#define DOOR_WRONG_ALERT_MS    30000UL   // "wrong code" alert lasts 30 s
#define KEYPAD_MAX_TRIES       3         // wrong codes in a row ...
#define KEYPAD_LOCK_MS         60000UL   // ... keypad locked for 60 s
#define DOOR_LOCKED_ANGLE      90
#define DOOR_OPEN_ANGLE        0
#define SOFTWARE_SERVO         0         // door servo: 1 if it does not move in Cirkit Designer

// ---- Garage gate (ultrasonic + servo on pin 9) ----
#define VEHICLE_DETECT_CM      50        // a car closer than this opens the gate
#define GATE_CLOSE_MS          15000UL   // closes 15 s after the car has gone
#define GATE_CLOSED_ANGLE      0
#define GATE_OPEN_ANGLE        90

// ---- Irrigation (soil sensor + relay + pump) ----
#define SOIL_DRY_RAW           590       // soil reading in DRY soil   (calibrate!)
#define SOIL_WET_RAW           280       // soil reading in WATER      (calibrate!)
#define PUMP_ON_BELOW_PCT      40        // pump ON below 40 % ...
#define PUMP_OFF_AT_PCT        60        // ... OFF again at 60 %
#define PUMP_MAX_RUN_MS        180000UL  // pump runs at most 3 min ...
#define PUMP_REST_MS           600000UL  // ... then rests 10 min

// ---- Solar tracker (4 LDRs + L298N + 2 motors + 4 limit switches) ----
#define SOLAR_START_DIFF       50        // start moving when one side is this much brighter
#define SOLAR_STOP_DIFF        15        // stop when the difference is this small
#define SOLAR_NIGHT_BELOW      100       // average light below this = night (motors rest)
#define SOLAR_DAY_ABOVE        150       // average light above this = day again
#define SOLAR_MOTOR_SPEED      180       // L298N speed (PWM 0-255)
#define SOLAR_TIMEOUT_MS       20000UL   // one move longer than 20 s = SOLAR FAULT (stuck?)
#define SOLAR_JOG_MS           1000UL    // diagnostics: "move motor" runs 1 s
#define LDR_INVERTED           0         // 1 for LDR modules that read LOWER in more light
#define LIMIT_SWITCH_NC        0         // 0 = switches read LOW when pressed (your wiring)

// ---- AUTO / MANUAL (gate and pump) ----
#define MANUAL_TIMEOUT_MS      120000UL  // MANUAL goes back to AUTO after 2 min

// ---- Parts that come in different types ----
#define BUZZER_TYPE            0         // 0 = ACTIVE, 1 = LOW-TRIGGER module, 2 = PASSIVE
#define RELAY_ACTIVE_LOW       0         // pump relay switches ON with LOW? (1 = yes)

// ---- LCD ----
#define LCD_REFRESH_MS         200UL     // LCDs are updated 5 times a second
#define LCD_EVENT_SHOW_MS      5000UL    // main LCD: each message (rain, gate, ...) 5 s

// ---- Live dashboard ----
#define DASHBOARD_REFRESH_MS   5000UL    // one status line every 5 s
#define DASHBOARD_MAX_MS       120000UL  // dashboard closes by itself after 2 min
#define DASHBOARD_HINT_EVERY   5         // "send any key to stop" after every 5 lines

// =====================================================================
//  PINS  (same as SmartHome_Final.ino - no rewiring)
// =====================================================================
// LCDs share RS + D4-D7, each has its own E pin
const uint8_t LCD_RS = 7, LCD_D4 = 5, LCD_D5 = 4, LCD_D6 = 3, LCD_D7 = 2;
const uint8_t LCD_E_MAIN = 6, LCD_E_DOOR = 32, LCD_E_SAFETY = 33, LCD_E_GARDEN = 34;

const uint8_t PIN_DHT        = 8;
const uint8_t PIN_GATE_SERVO = 9,  PIN_DOOR_SERVO = 22;
const uint8_t PIN_RAIN = A0, PIN_RAIN_LED = 11, PIN_RAIN_BUZZ = 10;
const uint8_t PIN_FIRE = A1, PIN_FIRE_RED = 50, PIN_FIRE_GREEN = 48, PIN_FIRE_BUZZ = 51;
const uint8_t PIN_GAS  = A2, PIN_GAS_RED  = 52, PIN_GAS_GREEN  = 49, PIN_GAS_BUZZ  = 53;
const uint8_t PIN_SOIL = A4, PIN_PUMP_RELAY = 30;
const uint8_t PIN_LDR_TL = A5, PIN_LDR_TR = A6, PIN_LDR_BL = A7, PIN_LDR_BR = A8;
const uint8_t PIN_H_EN = 12, PIN_H_IN1 = 16, PIN_H_IN2 = 17;     // L298N motor 1 (base)
const uint8_t PIN_V_EN = 13, PIN_V_IN3 = 18, PIN_V_IN4 = 19;     // L298N motor 2 (tilt)
const uint8_t PIN_LIM_LEFT = 20, PIN_LIM_RIGHT = 21, PIN_LIM_DOWN = 28, PIN_LIM_UP = 43;
const uint8_t PIN_TRIG = 24, PIN_ECHO = 26;
const uint8_t PIN_AC_LED = 41, PIN_HEATER_LED = 42;
#define KEYPAD_ROW_PINS        23, 25, 27, 29     // 4x4 keypad rows
#define KEYPAD_COL_PINS        31, 35, 37, 39     // 4x4 keypad columns
// free: 14 15 36 38 40 44 45 46 47, A9-A15   (A3 = random noise for passwords)

// =====================================================================
//  SHARED TYPES
// =====================================================================
enum ControlMode : uint8_t { MODE_AUTO, MODE_MANUAL };   // gate and pump
