/*
 * =====================================================================
 *   SMART AGRICULTURAL FACILITY MANAGEMENT SYSTEM
 *   Board: Arduino MEGA 2560
 *   Version: 1.0  (all features)
 * =====================================================================
 *
 *  FILES (8)
 *    SmartAgriFacility.ino    MAIN: setup(), loop(), starts and runs all devices
 *    config.h                 all settings and pins
 *    utils.h / utils.cpp      CLI output + input, hashing, EEPROM, activity log
 *    components.h / .cpp      settings, alarms, fire/gas, rain, climate, LCDs,
 *                             door lock, garage gate, irrigation, solar tracker
 *    app.h / app.cpp          users, login, session, menus and all screens
 *
 *  LIBRARIES (Library Manager): "DHTStable" (Rob Tillaart),
 *                               "Keypad" (Mark Stanley, Alexander Brevig)
 *            built in:          LiquidCrystal, EEPROM, Servo
 *
 *  KEYPAD: 0-9 = code, # = enter, * = clear, D = lock now, C = reset solar fault.
 *          Default code 1234
 *          (an ADMIN can change it in the Door lock menu; it is stored hashed).
 *
 *  Serial monitor: 115200 baud.  Cirkit console: CLI_ECHO 0 (config.h).
 *  Cancel any input: type  !  and send it.
 *
 *  Nothing blocks: the sensors keep running while menus wait for input.
 */
#include "config.h"
#include "utils.h"
#include "components.h"
#include "app.h"

// =====================================================================
//  START ALL DEVICES
// =====================================================================
// 1st: before Serial and EEPROM. Every output safe, LCDs on, servos home.
void systemBegin() {
  outputsSafeInit();        // every output OFF / safe before anything else
  lcdBegin();               // 4 LCDs: "Starting..."
  gateBegin();              // gate servo: closed
  solarBegin();             // limit switch inputs, motors stopped
}

// 2nd: after the EEPROM is ready.
void systemBeginAfterStorage() {
  settingsBegin();          // limits and times (from EEPROM, or the defaults)
  doorBegin();              // door servo: locked, keypad code from EEPROM
}

// =====================================================================
//  RUN ALL DEVICES ONCE  (never blocks)
//  Called from loop() AND while the CLI waits for input, so the sensors
//  and alarms never stop.
// =====================================================================
void systemTick() {
  // safety first
  safetyUpdate();           // fire + gas
  weatherUpdate();          // rain
  // user input + doors
  doorUpdate();             // keypad, auto-lock, door servo
  // automation
  gateUpdate();             // ultrasonic -> gate servo
  irrigationUpdate();       // soil -> pump
  solarUpdate();            // light sensors -> motors
  climateUpdate();          // DHT22 -> AC / heater LEDs
  // outputs
  alarmTick();              // buzzers
  lcdUpdate();              // 4 LCDs
  // CLI messages are NOT printed here: they appear above the next screen,
  // between dashboard lines, or a menu redraws at once for FIRE / GAS.
}

// =====================================================================
void setup() {
  systemBegin();                        // 1. outputs safe, LCDs, servos

  Serial.begin(SERIAL_BAUD);
  cliSetIdleHook(systemTick);           // 2. devices keep running while the CLI waits
  cliSetScreenHook(alertsPrintPending); //    messages appear above the next screen
  cliSetAlarmCheck(alertsUrgentPending);//    FIRE / GAS: menus redraw at once

  clearScreen();
  menuShowTitle();

  workStart(F("Checking memory"));
  storageBegin();                       // 3. EEPROM check, run counter
  logBegin();                           // 4. saved activity log
  workDone(true);
  if (storageWasFormatted()) {
    printInfo(F("Empty memory (new board or simulator): storage prepared."));
    logEvent(LOG_FIRST_SETUP);
  }
  logEvent(LOG_BOOT);

  workStart(F("Loading accounts"));
  usersBegin();                         // 5. accounts
  workDone(true);

  workStart(F("Loading settings"));
  systemBeginAfterStorage();            // 6. settings + door lock (keypad code)
  workDone(true);

  authCreateTestAccount();              // simulator only (config.h): admin / admin123
  printKeyNumber(F("Accounts"), usersCount());
  printOk(F("System ready."));
}

void loop() {
  systemTick();
  alertsPrintPending();                 // messages that came while the screen was busy
  menuRun();                            // waits for input; systemTick keeps running inside
}
