/*
 * components.h  -  Smart Agricultural Facility Management System
 * ---------------------------------------------------------------------
 * COMPONENTS: every sensor and device
 *   SETTINGS       limits and times (ADMIN can change, saved in EEPROM)
 *   ALARM_OUTPUT   buzzers + warning LEDs, safe start
 *   ALERTS         list of active alarms, CLI messages, log
 *   SAFETY         fire + gas          WEATHER   rain
 *   CLIMATE        DHT22 -> AC / heater LEDs
 *   LCD_DISPLAY    the 4 LCDs
 *   DOOR_LOCK      keypad + servo pin 22, code stored hashed
 *   GATE           ultrasonic + servo pin 9, AUTO / MANUAL
 *   IRRIGATION     soil sensor + pump relay, AUTO / MANUAL
 *   SOLAR          4 LDRs + L298N + 2 motors + 4 limit switches
 */
#pragma once
#include <Arduino.h>
#include <LiquidCrystal.h>
#include "config.h"
#include "utils.h"

// #####################################################################
//  SETTINGS
// #####################################################################
/*
 * settings.h  -  limits and times that an ADMIN can change in the menu
 * ---------------------------------------------------------------------
 *  The values in config.h are the DEFAULTS. Changed values are saved in
 *  EEPROM (address EE_SETTINGS_ADDR) and are kept after power-off.
 *  Factory reset puts everything back to the defaults.
 *
 *  Use in the code:
 *    if (analogRead(PIN_FIRE) < setting(SET_FIRE)) ...
 *    if (msSince(t) >= settingMs(SET_GATE_CLOSE_S)) ...      seconds -> ms
 *    if (temp > settingTemp(SET_AC_ON_X10)) ...               tenths -> C
 */

enum SettingId : uint8_t {
  SET_FIRE,           // fire alarm below (raw)
  SET_GAS,            // gas alarm at or above (raw)
  SET_RAIN,           // rain below (raw)
  SET_AC_ON_X10,      // AC on above (tenths of C)
  SET_HEAT_ON_X10,    // heater on below (tenths of C)
  SET_CAR_CM,         // car closer than (cm)
  SET_GATE_CLOSE_S,   // gate closes after (s)
  SET_DOOR_LOCK_S,    // door locks again after (s)
  SET_SOIL_DRY,       // soil reading in dry soil (raw)
  SET_SOIL_WET,       // soil reading in water (raw)
  SET_PUMP_ON_PCT,    // pump on below (%)
  SET_PUMP_OFF_PCT,   // pump off at (%)
  SET_PUMP_RUN_S,     // pump max run (s)
  SET_PUMP_REST_S,    // pump rest (s)
  SET_SOLAR_START,    // solar: start moving above this light difference
  SET_SOLAR_STOP,     // solar: stop below this light difference
  SET_NIGHT_BELOW,    // solar: night below this light
  SET_DAY_ABOVE,      // solar: day again above this light
  SET_MOTOR_SPEED,    // solar motor speed (PWM 0-255)
  SET_COUNT
};

// description of one setting (table in flash)
struct SettingInfo {
  const char *name;   // in flash
  const char *unit;   // in flash
  int16_t min, max, def;
  uint8_t decimals;   // 1 = value is stored in tenths (temperatures)
};

// stored in EEPROM
struct __attribute__((packed)) SettingsRecord {
  uint8_t magic;
  uint8_t count;
  int16_t value[SET_COUNT];
  uint8_t check;
};
static_assert(sizeof(SettingsRecord) <= 64, "settings must fit in 64 bytes of EEPROM");

void          settingsBegin();                  // load from EEPROM (after storageBegin)
int16_t       setting(SettingId id);            // current value
unsigned long settingMs(SettingId id);          // a "seconds" setting in milliseconds
float         settingTemp(SettingId id);        // a "tenths" setting in C

// change one value: checked against its range and the other values, then saved.
// Returns false with a reason in *why.
bool settingsSet(SettingId id, int16_t value, const __FlashStringHelper **why);
void settingsReset();                           // all back to config.h defaults (saved)
bool settingsAllDefault();

// for the settings screen
void settingInfo(SettingId id, SettingInfo &out);
void settingFormat(SettingId id, int16_t value, char *buf, uint8_t size);   // "27.0" / "590"

// #####################################################################
//  ALARM_OUTPUT
// #####################################################################
/*
 * alarm_output.h  -  buzzers and warning LEDs
 * ---------------------------------------------------------------------
 *  Three alarms, each with a red LED + buzzer:
 *    FIRE : red LED 50, green LED 48, buzzer 51
 *    GAS  : red LED 52, green LED 49, buzzer 53
 *    RAIN : LED 11,                   buzzer 10
 *  Green LED = safe (ON when there is no alarm).
 *
 *  "Silence buzzers" turns the buzzers off for 2 min; the LEDs stay on.
 *  A NEW alarm turns the buzzers back on.
 */

enum AlarmId : uint8_t { ALARM_FIRE, ALARM_GAS, ALARM_RAIN, ALARM_COUNT };

void outputsSafeInit();               // FIRST thing in setup(): every output OFF / safe
void outputPumpRelay(bool on);        // pump relay (handles RELAY_ACTIVE_LOW)

void alarmSet(AlarmId a, bool on);    // LEDs + buzzer for one alarm
bool alarmIsOn(AlarmId a);

void alarmMute();                     // silence buzzers for BUZZER_MUTE_MS
void alarmUnmute();
bool alarmMuted();
unsigned long alarmMuteSecondsLeft();

void alarmTick();                     // call often: passive buzzer tone, end of mute

// diagnostics: sound one buzzer for ms (any buzzer type); the system keeps running
void alarmBuzzerTest(AlarmId a, unsigned long ms);

// #####################################################################
//  ALERTS
// #####################################################################
/*
 * alerts.h  -  one list of everything that is wrong right now
 * ---------------------------------------------------------------------
 *  Every module reports its problems here:
 *      alertSet(AL_FIRE, true);
 *  The alerts module then:
 *    - writes it to the activity log
 *    - prints a banner in the CLI (even while a menu waits for input)
 *    - tells the main LCD (rain message)
 *  LCDs, dashboard and menus read the state with alertActive().
 */

enum AlertId : uint8_t {
  AL_FIRE,
  AL_GAS,
  AL_RAIN,
  AL_TEMP_ERR,
  AL_WRONG_PW,
  AL_PUMP_TIMEOUT,
  AL_SOIL_ERR,
  AL_SOLAR_FAULT,
  AL_COUNT
};

void alertSet(AlertId id, bool on);   // safe to call every time; only changes do something
bool alertActive(AlertId id);
bool alertAnyAlarm();                 // fire or gas

void alertsNotify(const __FlashStringHelper *msg);   // short [INFO] message for the CLI
void alertsPrintPending();            // banners + messages since the last call
bool alertsUrgentPending();           // a FIRE / GAS alarm started and is not printed yet

// #####################################################################
//  SAFETY
// #####################################################################
/*
 * safety.h  -  fire and gas detection
 * ---------------------------------------------------------------------
 *  Fire : flame sensor A1, value BELOW FIRE_THRESHOLD = fire
 *  Gas  : gas sensor   A2, value AT/ABOVE GAS_THRESHOLD = leak
 *
 *  To avoid false alarms from one bad reading:
 *    alarm ON  after ALARM_CONFIRM_READS (3) danger readings in a row (50 ms apart)
 *    alarm OFF after the value is normal for ALARM_CLEAR_MS (2 s)
 */

struct AlarmDetector {
  uint8_t       hits;          // danger readings in a row
  unsigned long normalSince;   // 0 = not normal yet
  bool          active;
};

void safetyUpdate();           // call often (reads every 50 ms)

int  fireValue();              // last raw reading 0-1023
int  gasValue();
bool fireDetected();
bool gasDetected();
bool gasWarmingUp();
unsigned long gasWarmupSecondsLeft();

// #####################################################################
//  WEATHER
// #####################################################################
/*
 * weather.h  -  rain sensor
 * ---------------------------------------------------------------------
 *  Rain sensor A0, value BELOW RAIN_THRESHOLD = wet.
 *  Rain ON after 2 wet readings in a row (250 ms apart), OFF after 2 dry readings.
 *  Rain -> LED 11 + buzzer 10, garden LCD, main LCD message (5 s).
 */

void weatherUpdate();          // call often (reads every 250 ms)
int  rainValue();              // last raw reading 0-1023
bool isRaining();

// #####################################################################
//  CLIMATE
// #####################################################################
/*
 * climate.h  -  DHT22 temperature / humidity -> AC and heater LEDs
 * ---------------------------------------------------------------------
 *  above AC_ON_ABOVE_C (27 C)       -> blue LED 41 (AC) ON
 *  below HEATER_ON_BELOW_C (5 C)    -> red LED 42 (heater) ON
 *  in between                       -> both OFF
 *  Never both ON. Heater is blocked during a fire or gas alarm.
 *  3 failed readings in a row       -> TEMP SENSOR ERROR, both OFF
 */

enum ClimateMode : uint8_t { CLIMATE_OFF, CLIMATE_AC, CLIMATE_HEAT };

void        climateUpdate();          // call often (reads the DHT22 every 2 s)
float       climateTemperature();     // NAN if unknown
float       climateHumidity();        // NAN if unknown
bool        climateSensorOk();
ClimateMode climateMode();
bool        climateHeaterBlocked();   // heater wanted but blocked by fire/gas
const __FlashStringHelper *climateModeName();

// #####################################################################
//  LCD_DISPLAY
// #####################################################################
/*
 * lcd_display.h  -  the 4 LCDs (16x2, shared RS + D4-D7, own E pin)
 * ---------------------------------------------------------------------
 *  MAIN LCD   (E 6)
 *    1) fire / gas          : shown until normal again
 *    2) messages, 5 s each  : WRONG PASSWORD!, GATE OPENING, RAIN DETECTED!, PUMP STARTED
 *       (several at once wait in line)
 *    3) otherwise           : "Green House" + temperature
 *  SAFETY LCD (E 33) : fire + gas only
 *  GARDEN LCD (E 34) : rain + soil / pump
 *  DOOR LCD   (E 32) : keypad door lock (Part 3b)
 */

enum LcdEvent : uint8_t { LCD_EV_WRONG_PW, LCD_EV_GATE_OPENING, LCD_EV_RAIN, LCD_EV_PUMP_STARTED, LCD_EV_COUNT };

// one LCD + a copy of what it shows (only changed lines are rewritten)
struct LcdScreen {
  LiquidCrystal *lcd;
  char rows[2][17];
};

void lcdBegin();                    // start all 4 LCDs, show "Starting..."
void lcdUpdate();                   // call often (redraws every 200 ms)
void lcdMainEvent(LcdEvent e);      // queue a 5 s message on the main LCD

// #####################################################################
//  DOOR_LOCK
// #####################################################################
/*
 * door_lock.h  -  keypad door lock (4x4 keypad + servo on pin 22 + door LCD)
 * ---------------------------------------------------------------------
 *  KEYPAD   0-9 = code   # = enter   * = clear   D = lock now   C = reset solar fault
 *  Correct code     -> servo opens, door locks again after 15 s
 *  Wrong code       -> "WRONG PASSWORD!" on the door + main LCD, alert 30 s
 *  3 wrong in a row -> keypad locked for 60 s
 *
 *  The code is stored HASHED in EEPROM (like the user passwords).
 *  Until an ADMIN sets a code, the default "1234" works.
 *  CLI: unlock / lock / change code  (see control_screens)
 */

// stored in EEPROM at EE_DOOR_ADDR (48 bytes)
struct __attribute__((packed)) DoorCodeRecord {
  uint8_t magic;          // DOOR_CODE_MAGIC = a code is set
  uint8_t salt[8];
  uint8_t hash[32];
  uint8_t check;          // checksum of the bytes above
  uint8_t reserved[6];
};
static_assert(sizeof(DoorCodeRecord) == 48, "DoorCodeRecord must be 48 bytes (EEPROM layout)");

void doorBegin();                     // servo + keypad + load the code (in setup)
void doorUpdate();                    // call often: keypad, auto-lock, servo

// ---- state (LCDs, screens, dashboard) ----
bool          doorIsOpen();
unsigned long doorSecondsToLock();
bool          doorJustOpened();       // first 2 s after opening ("ACCESS GRANTED")
bool          doorShowWrong();        // 3 s after a wrong code
bool          doorKeypadLocked();
unsigned long doorKeypadLockSeconds();
uint8_t       doorTypedLength();      // digits typed so far (shown as ****)
int           doorServoAngle();
bool          doorUsingDefaultCode();

// ---- commands (CLI) ----
void doorUnlock(const char *who);     // open from the CLI (logged with the user name)
void doorLock();
bool doorSetCode(const char *code);   // new keypad code (digits), stored hashed
void doorResetCode();                 // back to the default code (factory reset)

// #####################################################################
//  GATE
// #####################################################################
/*
 * gate.h  -  garage gate (ultrasonic sensor + servo on pin 9)
 * ---------------------------------------------------------------------
 *  AUTO (normal)
 *    car closer than 50 cm (2 readings in a row) -> gate opens
 *    no car for 15 s after it is fully open      -> gate closes
 *    car comes back while closing                -> opens again
 *  MANUAL (from the CLI: open / close)
 *    the sensor does not open/close the gate, BUT a car in the way still
 *    stops a closing gate (safety). After 2 min the gate goes back to AUTO.
 */

enum GateState : uint8_t { GATE_CLOSED, GATE_OPENING, GATE_OPEN, GATE_CLOSING };

void gateBegin();                      // servo (in setup)
void gateUpdate();                     // call often

GateState   gateState();
const __FlashStringHelper *gateStateName();
long        gateDistanceCm();          // -1 = no echo
bool        gateCarPresent();
int         gateSecondsToClose();      // AUTO countdown after the car left (0 if none)
int         gateServoAngle();

ControlMode gateMode();
unsigned long gateManualSecondsLeft();

// CLI commands (switch to MANUAL). Return false if not allowed (message in *why).
bool gateManualOpen(const char *who);
bool gateManualClose(const char *who, const __FlashStringHelper **why);
void gateBackToAuto();

// #####################################################################
//  IRRIGATION
// #####################################################################
/*
 * irrigation.h  -  garden watering (soil sensor A4 + relay pin 30 + pump)
 * ---------------------------------------------------------------------
 *  AUTO (normal)
 *    soil below 40 %  -> pump ON
 *    soil at 60 %     -> pump OFF
 *  Safety (AUTO and MANUAL)
 *    pump runs at most 3 min, then rests 10 min (PUMP TIMEOUT alert)
 *    soil sensor broken (raw < 20 or > 1000) -> AUTO never waters "blind"
 *  MANUAL (from the CLI: start / stop)
 *    the soil sensor does not switch the pump; after 2 min back to AUTO
 */

enum PumpState : uint8_t { PUMP_OFF, PUMP_ON, PUMP_REST };

void irrigationUpdate();               // call often (reads once a second)

int         soilPercent();             // -1 = unknown / sensor error
int         soilRaw();
PumpState   pumpState();
const __FlashStringHelper *pumpStateName();
unsigned long pumpRunSeconds();        // how long it has been ON
unsigned long pumpRestSecondsLeft();

ControlMode irrigationMode();
unsigned long irrigationManualSecondsLeft();

// CLI commands (switch to MANUAL). Return false if not allowed (message in *why).
bool pumpManualStart(const char *who, const __FlashStringHelper **why);
void pumpManualStop(const char *who);
void irrigationBackToAuto();

// #####################################################################
//  SOLAR
// #####################################################################
/*
 * solar.h  -  dual-axis solar tracker
 * ---------------------------------------------------------------------
 *  4 light sensors (LDR):  TL A5   TR A6
 *                          BL A7   BR A8
 *  L298N: motor 1 = base (left/right)  ENA 12, IN1 16, IN2 17
 *         motor 2 = tilt (up/down)     ENB 13, IN3 18, IN4 19
 *  Limit switches: left 20, right 21, down 28, up 43 (end of travel)
 *
 *  - turns towards the brighter side (start above 50, stop below 15)
 *  - never drives past a pressed limit switch
 *  - reversing always pauses 0.3 s
 *  - night (light below 100): motors rest until light above 150
 *  - one move longer than 20 s = SOLAR FAULT (stuck motor / broken switch):
 *    motors stop until reset (keypad C, or Solar menu)
 */

enum SolarState : uint8_t { SOLAR_ALIGNED, SOLAR_TRACKING, SOLAR_NIGHT, SOLAR_FAULT };

struct SolarMotor {
  uint8_t en, inA, inB;
  int8_t  dir;                 // +1 right/up, -1 left/down, 0 stopped
  unsigned long stoppedAt, moveStart;
};

void solarBegin();
void solarUpdate();            // call often (20 times a second)

SolarState solarState();
const __FlashStringHelper *solarStateName();
int  solarLight();             // average of the 4 sensors (more light = bigger)
int  solarDiffH();             // > 0: right side brighter
int  solarDiffV();             // > 0: top brighter
int  solarSensor(uint8_t i);   // 0 TL, 1 TR, 2 BL, 3 BR (smoothed)
int8_t solarMotorDirH();       // -1 left, 0, +1 right
int8_t solarMotorDirV();       // -1 down, 0, +1 up
bool solarLimit(uint8_t i);    // 0 left, 1 right, 2 down, 3 up: true = pressed

bool solarResetFault(const char *who);           // false if there was no fault
// diagnostics: move one motor for SOLAR_JOG_MS (h: -1 left/+1 right, v: -1 down/+1 up)
bool solarJog(int8_t h, int8_t v, const __FlashStringHelper **why);
