/*
 * components.cpp  -  every sensor and device
 * (see components.h for what each part does)
 */
#include <DHTStable.h>
#include <Keypad.h>
#include <Servo.h>
#include "components.h"

// #####################################################################
//  SETTINGS
// #####################################################################
/*
 * settings.cpp  -  limits and times that an ADMIN can change in the menu
 */

static const uint8_t SETTINGS_MAGIC = 0x5E;

// ---- names and units (flash) ----
static const char SN0[]  PROGMEM = "Fire alarm below";
static const char SN1[]  PROGMEM = "Gas alarm at";
static const char SN2[]  PROGMEM = "Rain below";
static const char SN3[]  PROGMEM = "AC on above";
static const char SN4[]  PROGMEM = "Heater on below";
static const char SN5[]  PROGMEM = "Car closer than";
static const char SN6[]  PROGMEM = "Gate closes after";
static const char SN7[]  PROGMEM = "Door locks after";
static const char SN8[]  PROGMEM = "Soil dry reading";
static const char SN9[]  PROGMEM = "Soil wet reading";
static const char SN10[] PROGMEM = "Pump on below";
static const char SN11[] PROGMEM = "Pump off at";
static const char SN12[] PROGMEM = "Pump max run";
static const char SN13[] PROGMEM = "Pump rest";
static const char SN14[] PROGMEM = "Solar start diff";
static const char SN15[] PROGMEM = "Solar stop diff";
static const char SN16[] PROGMEM = "Night below";
static const char SN17[] PROGMEM = "Day above";
static const char SN18[] PROGMEM = "Motor speed";
static const char U_RAW[] PROGMEM = "raw";
static const char U_C[]   PROGMEM = "C";
static const char U_CM[]  PROGMEM = "cm";
static const char U_S[]   PROGMEM = "s";
static const char U_PCT[] PROGMEM = "%";
static const char U_PWM[] PROGMEM = "PWM";

static const SettingInfo SETTINGS_TABLE[SET_COUNT] PROGMEM = {
  // name  unit   min    max    default                                  decimals
  { SN0,  U_RAW,    0,  1023, FIRE_THRESHOLD,                            0 },
  { SN1,  U_RAW,    0,  1023, GAS_THRESHOLD,                             0 },
  { SN2,  U_RAW,    0,  1023, RAIN_THRESHOLD,                            0 },
  { SN3,  U_C,    100,   500, (int16_t)(AC_ON_ABOVE_C * 10),             1 },
  { SN4,  U_C,   -200,   300, (int16_t)(HEATER_ON_BELOW_C * 10),         1 },
  { SN5,  U_CM,     5,   300, VEHICLE_DETECT_CM,                         0 },
  { SN6,  U_S,      5,   600, (int16_t)(GATE_CLOSE_MS / 1000UL),         0 },
  { SN7,  U_S,      3,   300, (int16_t)(DOOR_AUTOLOCK_MS / 1000UL),      0 },
  { SN8,  U_RAW,    0,  1023, SOIL_DRY_RAW,                              0 },
  { SN9,  U_RAW,    0,  1023, SOIL_WET_RAW,                              0 },
  { SN10, U_PCT,    1,    95, PUMP_ON_BELOW_PCT,                         0 },
  { SN11, U_PCT,    5,   100, PUMP_OFF_AT_PCT,                           0 },
  { SN12, U_S,     10,  1800, (int16_t)(PUMP_MAX_RUN_MS / 1000UL),       0 },
  { SN13, U_S,     10, 30000, (int16_t)(PUMP_REST_MS / 1000UL),          0 },
  { SN14, U_RAW,    5,   500, SOLAR_START_DIFF,                          0 },
  { SN15, U_RAW,    1,   400, SOLAR_STOP_DIFF,                           0 },
  { SN16, U_RAW,    0,  1023, SOLAR_NIGHT_BELOW,                         0 },
  { SN17, U_RAW,    0,  1023, SOLAR_DAY_ABOVE,                           0 },
  { SN18, U_PWM,   50,   255, SOLAR_MOTOR_SPEED,                         0 },
};

static int16_t stValue[SET_COUNT];
static bool    stLoaded = false;          // before loading, the defaults are used

void settingInfo(SettingId id, SettingInfo &out) {
  memcpy_P(&out, &SETTINGS_TABLE[id < SET_COUNT ? id : 0], sizeof out);
}

static int16_t stDefault(uint8_t id) {
  SettingInfo info;
  settingInfo((SettingId)id, info);
  return info.def;
}

static uint8_t stChecksum(const SettingsRecord &r) {
  const uint8_t *p = (const uint8_t *)&r;
  uint8_t sum = 0xA7;
  for (uint8_t i = 0; i < sizeof r - 1; i++) sum = (uint8_t)((sum << 1) | (sum >> 7)) ^ p[i];
  return sum;
}

static void stSave() {
  SettingsRecord r;
  r.magic = SETTINGS_MAGIC;
  r.count = SET_COUNT;
  for (uint8_t i = 0; i < SET_COUNT; i++) r.value[i] = stValue[i];
  r.check = stChecksum(r);
  storageWrite(EE_SETTINGS_ADDR, &r, sizeof r);
}

void settingsBegin() {
  SettingsRecord r;
  storageRead(EE_SETTINGS_ADDR, &r, sizeof r);
  bool valid = r.magic == SETTINGS_MAGIC && r.count == SET_COUNT && r.check == stChecksum(r);
  for (uint8_t i = 0; i < SET_COUNT; i++) {
    SettingInfo info;
    settingInfo((SettingId)i, info);
    int16_t v = valid ? r.value[i] : info.def;
    if (v < info.min || v > info.max) v = info.def;       // never use a value out of range
    stValue[i] = v;
  }
  stLoaded = true;
}

int16_t setting(SettingId id) {
  if (id >= SET_COUNT) return 0;
  return stLoaded ? stValue[id] : stDefault(id);
}

unsigned long settingMs(SettingId id) { return (unsigned long)(uint16_t)setting(id) * 1000UL; }
float         settingTemp(SettingId id) { return setting(id) / 10.0; }

void settingFormat(SettingId id, int16_t value, char *buf, uint8_t size) {
  SettingInfo info;
  settingInfo(id, info);
  if (info.decimals) {
    int16_t whole = value / 10, tenth = abs(value % 10);
    if (value < 0 && whole == 0) snprintf_P(buf, size, PSTR("-0.%d"), tenth);
    else                         snprintf_P(buf, size, PSTR("%d.%d"), whole, tenth);
  } else {
    snprintf_P(buf, size, PSTR("%d"), value);
  }
}

bool settingsAllDefault() {
  for (uint8_t i = 0; i < SET_COUNT; i++) if (setting((SettingId)i) != stDefault(i)) return false;
  return true;
}

// rules between settings, checked with the NEW value in place
static const __FlashStringHelper *stRuleProblem(const int16_t *v) {
  if (v[SET_AC_ON_X10] <= v[SET_HEAT_ON_X10])  return F("AC limit must be higher than the heater limit.");
  if (v[SET_PUMP_OFF_PCT] <= v[SET_PUMP_ON_PCT]) return F("Pump OFF % must be higher than pump ON %.");
  if (abs(v[SET_SOIL_DRY] - v[SET_SOIL_WET]) < 50) return F("Dry and wet soil readings must differ by 50 or more.");
  if (v[SET_SOLAR_STOP] >= v[SET_SOLAR_START]) return F("Solar stop diff must be smaller than start diff.");
  if (v[SET_DAY_ABOVE] <= v[SET_NIGHT_BELOW])  return F("Day light must be higher than night light.");
  return nullptr;
}

bool settingsSet(SettingId id, int16_t value, const __FlashStringHelper **why) {
  if (id >= SET_COUNT) return false;
  SettingInfo info;
  settingInfo(id, info);
  if (value < info.min || value > info.max) {
    if (why) *why = F("Value is out of range.");
    return false;
  }
  int16_t test[SET_COUNT];
  for (uint8_t i = 0; i < SET_COUNT; i++) test[i] = setting((SettingId)i);
  test[id] = value;
  const __FlashStringHelper *problem = stRuleProblem(test);
  if (problem) { if (why) *why = problem; return false; }

  stValue[id] = value;
  stLoaded = true;
  stSave();
  return true;
}

void settingsReset() {
  for (uint8_t i = 0; i < SET_COUNT; i++) stValue[i] = stDefault(i);
  stLoaded = true;
  stSave();
}

// #####################################################################
//  ALARM_OUTPUT
// #####################################################################
/*
 * alarm_output.cpp  -  buzzers and warning LEDs
 */

static const uint8_t ALARM_RED[ALARM_COUNT]   = { PIN_FIRE_RED,   PIN_GAS_RED,   PIN_RAIN_LED };
static const int8_t  ALARM_GREEN[ALARM_COUNT] = { PIN_FIRE_GREEN, PIN_GAS_GREEN, -1 };
static const uint8_t ALARM_BUZZ[ALARM_COUNT]  = { PIN_FIRE_BUZZ,  PIN_GAS_BUZZ,  PIN_RAIN_BUZZ };

static bool          alOn[ALARM_COUNT] = { false, false, false };
static bool          alMuted = false;
static unsigned long alMutedAt = 0;

// ---- one buzzer pin, any buzzer type ----
static void alBuzzerPin(uint8_t pin, bool on) {
#if BUZZER_TYPE == 0
  digitalWrite(pin, on ? HIGH : LOW);          // active buzzer: HIGH = sound
#elif BUZZER_TYPE == 1
  digitalWrite(pin, on ? LOW : HIGH);          // low-trigger module: LOW = sound
#else
  if (!on) digitalWrite(pin, LOW);             // passive: tone is made in alarmTick()
#endif
}

static void alUpdateBuzzers() {
  for (uint8_t a = 0; a < ALARM_COUNT; a++) alBuzzerPin(ALARM_BUZZ[a], alOn[a] && !alMuted);
}

void outputPumpRelay(bool on) {
  digitalWrite(PIN_PUMP_RELAY, (on != (RELAY_ACTIVE_LOW != 0)) ? HIGH : LOW);
}

void outputsSafeInit() {
  // 1) things that move or switch power: OFF before the pin becomes an output
  outputPumpRelay(false);  pinMode(PIN_PUMP_RELAY, OUTPUT); outputPumpRelay(false);
  const uint8_t motorPins[] = { PIN_H_EN, PIN_H_IN1, PIN_H_IN2, PIN_V_EN, PIN_V_IN3, PIN_V_IN4 };
  for (uint8_t p : motorPins) { digitalWrite(p, LOW); pinMode(p, OUTPUT); digitalWrite(p, LOW); }

  // 2) buzzers silent
  for (uint8_t a = 0; a < ALARM_COUNT; a++) {
    alBuzzerPin(ALARM_BUZZ[a], false);
    pinMode(ALARM_BUZZ[a], OUTPUT);
    alBuzzerPin(ALARM_BUZZ[a], false);
  }

  // 3) LEDs: all off, green "safe" LEDs on
  const uint8_t leds[] = { PIN_FIRE_RED, PIN_FIRE_GREEN, PIN_GAS_RED, PIN_GAS_GREEN,
                           PIN_RAIN_LED, PIN_AC_LED, PIN_HEATER_LED };
  for (uint8_t p : leds) { pinMode(p, OUTPUT); digitalWrite(p, LOW); }
  digitalWrite(PIN_FIRE_GREEN, HIGH);
  digitalWrite(PIN_GAS_GREEN, HIGH);

  // 4) ultrasonic trigger low
  pinMode(PIN_TRIG, OUTPUT);
  digitalWrite(PIN_TRIG, LOW);
}

void alarmSet(AlarmId a, bool on) {
  if (a >= ALARM_COUNT || alOn[a] == on) return;
  alOn[a] = on;
  if (on) alMuted = false;                     // a new alarm always makes sound
  digitalWrite(ALARM_RED[a], on ? HIGH : LOW);
  if (ALARM_GREEN[a] >= 0) digitalWrite((uint8_t)ALARM_GREEN[a], on ? LOW : HIGH);
  alUpdateBuzzers();
}

bool alarmIsOn(AlarmId a) { return a < ALARM_COUNT && alOn[a]; }

void alarmMute() {
  alMuted = true;
  alMutedAt = millis();
  alUpdateBuzzers();
}

void alarmUnmute() {
  alMuted = false;
  alUpdateBuzzers();
}

bool alarmMuted() { return alMuted; }

unsigned long alarmMuteSecondsLeft() {
  if (!alMuted) return 0;
  unsigned long gone = msSince(alMutedAt);
  return gone >= BUZZER_MUTE_MS ? 0 : (BUZZER_MUTE_MS - gone + 999) / 1000;
}

void alarmTick() {
  if (alMuted && msSince(alMutedAt) >= BUZZER_MUTE_MS) alarmUnmute();
#if BUZZER_TYPE == 2
  static unsigned long last = 0;
  static bool level = false;
  if (micros() - last < 250UL) return;          // ~2 kHz square wave
  last = micros();
  level = !level;
  for (uint8_t a = 0; a < ALARM_COUNT; a++)
    if (alOn[a] && !alMuted) digitalWrite(ALARM_BUZZ[a], level);
#endif
}

void alarmBuzzerTest(AlarmId a, unsigned long ms) {
  if (a >= ALARM_COUNT) return;
  uint8_t pin = ALARM_BUZZ[a];
  unsigned long start = millis();
#if BUZZER_TYPE == 2
  unsigned long last = micros();
  bool level = false;
  while (msSince(start) < ms) {               // ~2 kHz square wave for a passive buzzer
    if (micros() - last >= 250UL) { last = micros(); level = !level; digitalWrite(pin, level); }
    cliIdle();
  }
#else
  alBuzzerPin(pin, true);
  while (msSince(start) < ms) cliIdle();
#endif
  alBuzzerPin(pin, alOn[a] && !alMuted);      // back to the real alarm state
}

// #####################################################################
//  ALERTS
// #####################################################################
/*
 * alerts.cpp  -  one list of everything that is wrong right now
 */

static bool alState[AL_COUNT];
static bool alChanged[AL_COUNT];      // banner still to print

static const uint8_t NOTIFY_MAX = 4;
static const __FlashStringHelper *alNotes[NOTIFY_MAX];
static uint8_t alNoteCount = 0;

void alertsNotify(const __FlashStringHelper *msg) {
  if (alNoteCount < NOTIFY_MAX) alNotes[alNoteCount++] = msg;   // if full: oldest are kept
}

void alertSet(AlertId id, bool on) {
  if (id >= AL_COUNT || alState[id] == on) return;
  alState[id] = on;
  alChanged[id] = true;

  switch (id) {
    case AL_FIRE:     logEvent(on ? LOG_FIRE : LOG_FIRE_END);        break;
    case AL_GAS:      logEvent(on ? LOG_GAS : LOG_GAS_END);          break;
    case AL_RAIN:
      logEvent(on ? LOG_RAIN : LOG_RAIN_END);
      if (on) lcdMainEvent(LCD_EV_RAIN);                  // main LCD: RAIN DETECTED! (5 s)
      break;
    case AL_TEMP_ERR: logEvent(on ? LOG_TEMP_ERR : LOG_TEMP_OK);     break;
    case AL_SOIL_ERR: logEvent(on ? LOG_SOIL_ERR : LOG_SOIL_OK);     break;
    case AL_PUMP_TIMEOUT: if (on) logEvent(LOG_PUMP_TIMEOUT);        break;
    case AL_SOLAR_FAULT:  if (on) logEvent(LOG_SOLAR_FAULT);         break;
    default: break;
  }
}

bool alertActive(AlertId id) { return id < AL_COUNT && alState[id]; }

bool alertsUrgentPending() {
  return (alChanged[AL_FIRE] && alState[AL_FIRE]) || (alChanged[AL_GAS] && alState[AL_GAS]);
}
bool alertAnyAlarm()         { return alState[AL_FIRE] || alState[AL_GAS]; }

void alertsPrintPending() {
  bool any = alNoteCount > 0;
  for (uint8_t i = 0; i < AL_COUNT; i++) if (alChanged[i]) any = true;
  if (!any) return;

  Serial.println();
  for (uint8_t i = 0; i < AL_COUNT; i++) {
    if (!alChanged[i]) continue;
    alChanged[i] = false;
    bool on = alState[i];
    switch (i) {
      case AL_FIRE:
        if (on) printAlert(F("FIRE DETECTED!"));
        else    printOk(F("Fire is over. Back to normal."));
        break;
      case AL_GAS:
        if (on) printAlert(F("GAS LEAKAGE!"));
        else    printOk(F("Gas level is normal again."));
        break;
      case AL_RAIN:
        printInfo(on ? F("Rain started.") : F("Rain stopped."));
        break;
      case AL_TEMP_ERR:
        if (on) printWarn(F("Temperature sensor (DHT22) is not responding."));
        else    printOk(F("Temperature sensor is working again."));
        break;
      case AL_WRONG_PW:
        if (on) printWarn(F("Wrong code entered on the door keypad."));
        break;
      case AL_PUMP_TIMEOUT:
        if (on) printWarn(F("Pump ran 3 min without reaching 60 %: resting 10 min."));
        else    printInfo(F("Pump rest is over."));
        break;
      case AL_SOIL_ERR:
        if (on) printWarn(F("Soil sensor error: automatic watering stopped."));
        else    printOk(F("Soil sensor is working again."));
        break;
      case AL_SOLAR_FAULT:
        if (on) printWarn(F("Solar tracker FAULT: a motor ran over 20 s. Motors stopped."));
        else    printOk(F("Solar fault reset. Tracking again."));
        break;
      default:
        break;
    }
  }
  for (uint8_t i = 0; i < alNoteCount; i++) printInfo(alNotes[i]);
  alNoteCount = 0;
  cliRedrawInput();                     // show the prompt again if a menu was waiting
}

// #####################################################################
//  SAFETY
// #####################################################################
/*
 * safety.cpp  -  fire and gas detection
 */

static int           sfFire = 1023, sfGas = 0;
static AlarmDetector sfFireDet = { 0, 0, false };
static AlarmDetector sfGasDet  = { 0, 0, false };

bool gasWarmingUp() {
#if GAS_WARMUP_MS > 0
  return millis() < GAS_WARMUP_MS;
#else
  return false;                               // no warm-up (simulator)
#endif
}

unsigned long gasWarmupSecondsLeft() {
  return gasWarmingUp() ? (GAS_WARMUP_MS - millis()) / 1000UL + 1 : 0;
}

// returns true when the alarm state changed
static bool sfDetect(AlarmDetector &d, bool danger) {
  if (danger) {
    d.normalSince = 0;
    if (d.hits < 255) d.hits++;
    if (!d.active && d.hits >= ALARM_CONFIRM_READS) { d.active = true; return true; }
  } else {
    d.hits = 0;
    if (d.active) {
      if (d.normalSince == 0) d.normalSince = millis() | 1UL;
      else if (msSince(d.normalSince) >= ALARM_CLEAR_MS) { d.active = false; return true; }
    }
  }
  return false;
}

void safetyUpdate() {
  static unsigned long last = 0;
  if (msSince(last) < 50) return;
  last = millis();

  sfFire = analogRead(PIN_FIRE);
  sfGas  = analogRead(PIN_GAS);

  bool settled = millis() >= SENSOR_SETTLE_MS;     // sensors still starting up?

  if (sfDetect(sfFireDet, settled && sfFire < setting(SET_FIRE))) {
    alarmSet(ALARM_FIRE, sfFireDet.active);
    alertSet(AL_FIRE, sfFireDet.active);
  }
  if (sfDetect(sfGasDet, settled && !gasWarmingUp() && sfGas >= setting(SET_GAS))) {
    alarmSet(ALARM_GAS, sfGasDet.active);
    alertSet(AL_GAS, sfGasDet.active);
  }
}

int  fireValue()    { return sfFire; }
int  gasValue()     { return sfGas; }
bool fireDetected() { return sfFireDet.active; }
bool gasDetected()  { return sfGasDet.active; }

// #####################################################################
//  WEATHER
// #####################################################################
/*
 * weather.cpp  -  rain sensor
 */

static int     wtRain = 1023;
static uint8_t wtWetCount = 0, wtDryCount = 0;
static bool    wtRaining = false;

void weatherUpdate() {
  static unsigned long last = 0;
  if (msSince(last) < 250) return;
  last = millis();

  wtRain = analogRead(PIN_RAIN);
  bool settled = millis() >= SENSOR_SETTLE_MS;     // sensor still starting up?
  bool wet = settled && wtRain < setting(SET_RAIN);
  if (wet) { if (wtWetCount < 255) wtWetCount++; wtDryCount = 0; }
  else     { if (wtDryCount < 255) wtDryCount++; wtWetCount = 0; }

  // 2 readings in a row (0.5 s) are needed to change: no flicker near the threshold
  bool rain = wtRaining;
  if (!wtRaining && wtWetCount >= 2) rain = true;
  if (wtRaining && wtDryCount >= 2)  rain = false;
  if (rain != wtRaining) {
    wtRaining = rain;
    alarmSet(ALARM_RAIN, rain);
    alertSet(AL_RAIN, rain);
  }
}

int  rainValue() { return wtRain; }
bool isRaining() { return wtRaining; }

// #####################################################################
//  CLIMATE
// #####################################################################
/*
 * climate.cpp  -  DHT22 temperature / humidity -> AC and heater LEDs
 */

static DHTStable   clDht;
static float       clTemp = NAN, clHum = NAN;
static uint8_t     clFails = 0;
static ClimateMode clMode = CLIMATE_OFF;
static bool        clBlocked = false;

static void clSetMode(ClimateMode mode) {
  if (mode == clMode) return;
  digitalWrite(PIN_AC_LED, LOW);              // both OFF first:
  digitalWrite(PIN_HEATER_LED, LOW);          // never both ON together
  if (mode == CLIMATE_AC)   digitalWrite(PIN_AC_LED, HIGH);
  if (mode == CLIMATE_HEAT) digitalWrite(PIN_HEATER_LED, HIGH);
  clMode = mode;
  logEvent(mode == CLIMATE_AC ? LOG_AC_ON : mode == CLIMATE_HEAT ? LOG_HEATER_ON : LOG_CLIMATE_OFF);
}

void climateUpdate() {
  static unsigned long lastRead = 0;
  static bool firstDone = false;
  unsigned long now = millis();

  // DHT22 needs ~2 s after power-on, then one reading every 2 s
  if ((!firstDone && now >= DHT_READ_MS) || (firstDone && msSince(lastRead) >= DHT_READ_MS)) {
    firstDone = true;
    lastRead = now;
    if (clDht.read22(PIN_DHT) == DHTLIB_OK) {
      clTemp = clDht.getTemperature();
      clHum  = clDht.getHumidity();
      clFails = 0;
    } else if (clFails < 255) {
      clFails++;
    }
    alertSet(AL_TEMP_ERR, clFails >= DHT_FAILS_FOR_ERROR);
  }

  ClimateMode mode = CLIMATE_OFF;
  if (climateSensorOk() && !isnan(clTemp)) {
    if (clTemp > settingTemp(SET_AC_ON_X10))          mode = CLIMATE_AC;
    else if (clTemp < settingTemp(SET_HEAT_ON_X10)) mode = CLIMATE_HEAT;
  }
  // safety: never heat during a fire or a gas leak
  clBlocked = (mode == CLIMATE_HEAT && alertAnyAlarm());
  if (clBlocked) mode = CLIMATE_OFF;
  clSetMode(mode);
}

float       climateTemperature()   { return clTemp; }
float       climateHumidity()      { return clHum; }
bool        climateSensorOk()      { return clFails < DHT_FAILS_FOR_ERROR; }
ClimateMode climateMode()          { return clMode; }
bool        climateHeaterBlocked() { return clBlocked; }

const __FlashStringHelper *climateModeName() {
  if (clMode == CLIMATE_AC)   return F("AC ON (blue)");
  if (clMode == CLIMATE_HEAT) return F("HEATER ON (red)");
  return F("OFF");
}

// #####################################################################
//  LCD_DISPLAY
// #####################################################################
/*
 * lcd_display.cpp  -  the 4 LCDs
 */

static LiquidCrystal lcdMainHw  (LCD_RS, LCD_E_MAIN,   LCD_D4, LCD_D5, LCD_D6, LCD_D7);
static LiquidCrystal lcdDoorHw  (LCD_RS, LCD_E_DOOR,   LCD_D4, LCD_D5, LCD_D6, LCD_D7);
static LiquidCrystal lcdSafetyHw(LCD_RS, LCD_E_SAFETY, LCD_D4, LCD_D5, LCD_D6, LCD_D7);
static LiquidCrystal lcdGardenHw(LCD_RS, LCD_E_GARDEN, LCD_D4, LCD_D5, LCD_D6, LCD_D7);

static LcdScreen scrMain   = { &lcdMainHw,   { "", "" } };
static LcdScreen scrDoor   = { &lcdDoorHw,   { "", "" } };
static LcdScreen scrSafety = { &lcdSafetyHw, { "", "" } };
static LcdScreen scrGarden = { &lcdGardenHw, { "", "" } };

// main LCD message queue
static LcdEvent lcdQueue[LCD_EV_COUNT];
static uint8_t  lcdQueueLen = 0;

// writes exactly 16 characters, only if the line changed
static void lcdLine(LcdScreen &s, uint8_t row, const char *text) {
  char buf[17];
  uint8_t i = 0;
  for (; i < 16 && text[i]; i++) buf[i] = text[i];
  for (; i < 16; i++) buf[i] = ' ';
  buf[16] = '\0';
  if (strcmp(buf, s.rows[row]) == 0) return;
  strcpy(s.rows[row], buf);
  s.lcd->setCursor(0, row);
  s.lcd->print(buf);
}

static bool lcdBlink() { return (millis() / 500) % 2 == 0; }

void lcdMainEvent(LcdEvent e) {
  for (uint8_t i = 0; i < lcdQueueLen; i++) if (lcdQueue[i] == e) return;   // already waiting
  if (lcdQueueLen < LCD_EV_COUNT) lcdQueue[lcdQueueLen++] = e;
}

void lcdBegin() {
  lcdMainHw.begin(16, 2);
  lcdDoorHw.begin(16, 2);
  lcdSafetyHw.begin(16, 2);
  lcdGardenHw.begin(16, 2);
  lcdLine(scrMain,   0, "  Green House");  lcdLine(scrMain,   1, "Starting...");
  lcdLine(scrDoor,   0, "DOOR LOCK");      lcdLine(scrDoor,   1, "Starting...");
  lcdLine(scrSafety, 0, "FIRE + GAS");     lcdLine(scrSafety, 1, "Starting...");
  lcdLine(scrGarden, 0, "RAIN + SOIL");    lcdLine(scrGarden, 1, "Starting...");
}

// ---------------------------------------------------------------------
static void lcdDrawMain() {
  static bool showing = false;
  static unsigned long shownSince = 0;
  char l2[17];

  bool fire = alertActive(AL_FIRE), gas = alertActive(AL_GAS);
  if (fire || gas) {
    if (fire && gas) { lcdLine(scrMain, 0, "FIRE DETECTED!"); lcdLine(scrMain, 1, "GAS LEAKAGE!"); }
    else if (fire)   { lcdLine(scrMain, 0, "FIRE DETECTED!"); lcdLine(scrMain, 1, lcdBlink() ? "!! EVACUATE !!" : ""); }
    else             { lcdLine(scrMain, 0, "GAS LEAKAGE!");   lcdLine(scrMain, 1, lcdBlink() ? "!! VENTILATE !!" : ""); }
    return;                                 // messages keep waiting
  }

  if (showing && msSince(shownSince) >= LCD_EVENT_SHOW_MS) {   // message done
    for (uint8_t i = 1; i < lcdQueueLen; i++) lcdQueue[i - 1] = lcdQueue[i];
    lcdQueueLen--;
    showing = false;
  }
  if (lcdQueueLen > 0) {
    if (!showing) { showing = true; shownSince = millis(); }
    switch (lcdQueue[0]) {
      case LCD_EV_WRONG_PW:     lcdLine(scrMain, 0, "WRONG PASSWORD!"); lcdLine(scrMain, 1, "AT FRONT DOOR"); break;
      case LCD_EV_GATE_OPENING: lcdLine(scrMain, 0, "GATE OPENING");    lcdLine(scrMain, 1, "CAR DETECTED");  break;
      case LCD_EV_RAIN:         lcdLine(scrMain, 0, "RAIN DETECTED!");  lcdLine(scrMain, 1, "IT IS RAINING"); break;
      default: {
        char l[17];
        lcdLine(scrMain, 0, "PUMP STARTED");
        if (soilPercent() >= 0) snprintf(l, sizeof l, "SOIL DRY: %d%%", soilPercent());
        else                    strcpy(l, "WATERING");
        lcdLine(scrMain, 1, l);
        break;
      }
    }
    return;
  }

  lcdLine(scrMain, 0, "  Green House");
  float t = climateTemperature();
  if (!climateSensorOk()) strcpy(l2, "TEMP SENSOR ERR");
  else if (isnan(t))      strcpy(l2, "Temp: --.- C");
  else { char num[8]; dtostrf(t, 4, 1, num); snprintf(l2, sizeof l2, "Temp: %s C", num); }
  lcdLine(scrMain, 1, l2);
}

static void lcdDrawSafety() {
  char l[17];
  if (alertActive(AL_FIRE)) lcdLine(scrSafety, 0, lcdBlink() ? "* FIRE DETECTED!" : "  FIRE DETECTED!");
  else { snprintf(l, sizeof l, "FIRE: SAFE  %d", fireValue()); lcdLine(scrSafety, 0, l); }

  if (gasWarmingUp()) {
    snprintf(l, sizeof l, "GAS: WARMUP %lus", gasWarmupSecondsLeft());
    lcdLine(scrSafety, 1, l);
  } else if (alertActive(AL_GAS)) {
    lcdLine(scrSafety, 1, lcdBlink() ? "* GAS LEAKAGE!" : "  GAS LEAKAGE!");
  } else {
    snprintf(l, sizeof l, "GAS:  SAFE  %d", gasValue());
    lcdLine(scrSafety, 1, l);
  }
}

static void lcdDrawGarden() {
  char l[17];
  if (alertActive(AL_RAIN)) lcdLine(scrGarden, 0, lcdBlink() ? "* RAIN DETECTED!" : "  RAIN DETECTED!");
  else { snprintf(l, sizeof l, "RAIN: NO   %d", rainValue()); lcdLine(scrGarden, 0, l); }

  int pct = soilPercent();
  if (alertActive(AL_SOIL_ERR))        snprintf(l, sizeof l, "SOIL SENSOR ERR");
  else if (pct < 0)                    snprintf(l, sizeof l, "SOIL: --");
  else if (pumpState() == PUMP_REST)   snprintf(l, sizeof l, "SOIL:%d%%  REST", pct);
  else snprintf(l, sizeof l, "SOIL:%d%%  P:%s%s", pct, pumpState() == PUMP_ON ? "ON" : "OFF",
                irrigationMode() == MODE_MANUAL ? " M" : "");
  lcdLine(scrGarden, 1, l);
}

static void lcdDrawDoor() {
  char l[17];
  if (doorIsOpen()) {
    if (doorJustOpened()) { lcdLine(scrDoor, 0, "ACCESS GRANTED"); lcdLine(scrDoor, 1, "UNLOCKED"); }
    else {
      lcdLine(scrDoor, 0, "UNLOCKED");
      snprintf(l, sizeof l, "LOCKS IN %lus", doorSecondsToLock());
      lcdLine(scrDoor, 1, l);
    }
  } else if (doorKeypadLocked()) {
    lcdLine(scrDoor, 0, "KEYPAD LOCKED");
    snprintf(l, sizeof l, "WAIT %lus", doorKeypadLockSeconds());
    lcdLine(scrDoor, 1, l);
  } else if (doorShowWrong()) {
    lcdLine(scrDoor, 0, "WRONG PASSWORD!");
    lcdLine(scrDoor, 1, "TRY AGAIN");
  } else {
    lcdLine(scrDoor, 0, "LOCKED");
    uint8_t n = doorTypedLength();
    if (n == 0) lcdLine(scrDoor, 1, "ENTER PASSWORD");
    else {
      char stars[DOOR_CODE_MAX + 1];
      for (uint8_t i = 0; i < n; i++) stars[i] = '*';
      stars[n] = '\0';
      snprintf(l, sizeof l, "PASS: %s", stars);
      lcdLine(scrDoor, 1, l);
    }
  }
}

void lcdUpdate() {
  static unsigned long last = 0;
  if (msSince(last) < LCD_REFRESH_MS) return;
  last = millis();
  lcdDrawMain();
  lcdDrawSafety();
  lcdDrawGarden();
  lcdDrawDoor();
}

// #####################################################################
//  DOOR_LOCK
// #####################################################################
/*
 * door_lock.cpp  -  keypad door lock
 */

static const uint8_t DOOR_CODE_MAGIC = 0xC0;

// ---- keypad ----
static char dlKeys[4][4] = {
  { '1', '2', '3', 'A' },
  { '4', '5', '6', 'B' },
  { '7', '8', '9', 'C' },
  { '*', '0', '#', 'D' }
};
static byte   dlRowPins[4] = { KEYPAD_ROW_PINS };
static byte   dlColPins[4] = { KEYPAD_COL_PINS };
static Keypad dlKeypad(makeKeymap(dlKeys), dlRowPins, dlColPins, 4, 4);

// ---- servo ----
#if !SOFTWARE_SERVO
static Servo dlServo;
#endif
static int dlPos = DOOR_LOCKED_ANGLE, dlTarget = DOOR_LOCKED_ANGLE;

// ---- state ----
static bool           dlOpen = false;
static unsigned long  dlOpenedAt = 0;
static unsigned long  dlWrongAt = 0;
static bool           dlShowWrong = false;
static uint8_t        dlFails = 0;
static bool           dlLocked = false;          // keypad locked after 3 wrong codes
static unsigned long  dlLockedAt = 0;
static char           dlTyped[DOOR_CODE_MAX + 1];
static uint8_t        dlTypedLen = 0;
static DoorCodeRecord dlCode;                    // copy of the EEPROM record
static bool           dlHasCode = false;         // false = default code in use

// =====================================================================
//  Code storage
// =====================================================================
static uint8_t dlChecksum(const DoorCodeRecord &r) {
  const uint8_t *p = (const uint8_t *)&r;
  uint8_t sum = 0x3C;
  for (uint8_t i = 0; i < 41; i++) sum = (uint8_t)((sum << 1) | (sum >> 7)) ^ p[i];   // magic..hash
  return sum;
}

static void dlLoadCode() {
  storageRead(EE_DOOR_ADDR, &dlCode, sizeof dlCode);
  dlHasCode = dlCode.magic == DOOR_CODE_MAGIC && dlCode.check == dlChecksum(dlCode);
}

static bool dlCodeMatches(const char *typed) {
  if (!dlHasCode) return strcmp(typed, DOOR_DEFAULT_CODE) == 0;
  uint8_t h[32];
  secretHash(dlCode.salt, 'K', typed, h);
  bool ok = secretSame(h, dlCode.hash);
  memset(h, 0, sizeof h);
  return ok;
}

bool doorSetCode(const char *code) {
  size_t len = strlen(code);
  if (len < DOOR_CODE_MIN || len > DOOR_CODE_MAX) return false;
  for (const char *p = code; *p; p++) if (*p < '0' || *p > '9') return false;
  memset(&dlCode, 0xFF, sizeof dlCode);
  dlCode.magic = DOOR_CODE_MAGIC;
  secretMakeSalt(dlCode.salt, storageBootCount());
  secretHash(dlCode.salt, 'K', code, dlCode.hash);
  dlCode.check = dlChecksum(dlCode);
  storageWrite(EE_DOOR_ADDR, &dlCode, sizeof dlCode);
  dlHasCode = true;
  return true;
}

void doorResetCode() {
  storageFill(EE_DOOR_ADDR, 0xFF, EE_DOOR_SIZE);
  dlHasCode = false;
}

bool doorUsingDefaultCode() { return !dlHasCode; }

// =====================================================================
//  Open / close
// =====================================================================
static void dlOpenDoor() {
  dlTarget = DOOR_OPEN_ANGLE;
  dlOpen = true;
  dlOpenedAt = millis();
  dlShowWrong = false;
  dlFails = 0;
  alertSet(AL_WRONG_PW, false);                 // the right code clears the alert
}

void doorUnlock(const char *who) {
  dlOpenDoor();
  logEvent(LOG_DOOR_OPEN_CLI, who);
}

void doorLock() {
  dlTarget = DOOR_LOCKED_ANGLE;
  if (dlOpen) logEvent(LOG_DOOR_LOCKED);
  dlOpen = false;
}

// =====================================================================
//  Keypad
// =====================================================================
static void dlCheckCode() {
  dlTyped[dlTypedLen] = '\0';
  bool ok = dlCodeMatches(dlTyped);
  memset(dlTyped, 0, sizeof dlTyped);
  dlTypedLen = 0;

  if (ok) {
    dlOpenDoor();
    logEvent(LOG_DOOR_OPEN_KEYPAD);
    alertsNotify(F("Door unlocked with the keypad."));
    return;
  }
  dlShowWrong = true;
  dlWrongAt = millis();
  alertSet(AL_WRONG_PW, true);
  lcdMainEvent(LCD_EV_WRONG_PW);
  logEvent(LOG_DOOR_WRONG);
  if (++dlFails >= KEYPAD_MAX_TRIES) {
    dlLocked = true;
    dlLockedAt = millis();
    logEvent(LOG_KEYPAD_LOCKED);
    alertsNotify(F("Keypad locked for 60 s (3 wrong codes)."));
  }
}

static void dlKeypadUpdate() {
  char key = dlKeypad.getKey();
  if (!key) return;

  if (dlLocked) return;                          // ignore keys while locked

  if (key >= '0' && key <= '9') {
    if (!dlOpen && dlTypedLen < DOOR_CODE_MAX) dlTyped[dlTypedLen++] = key;
    dlShowWrong = false;
    return;
  }
  switch (key) {
    case '#': if (!dlOpen && dlTypedLen > 0) dlCheckCode(); break;
    case '*': dlTypedLen = 0; memset(dlTyped, 0, sizeof dlTyped); break;
    case 'D': doorLock(); dlTypedLen = 0; break;
    case 'C':                                    // reset a solar tracker fault
      if (solarResetFault("keypad")) alertsNotify(F("Solar fault reset with the keypad (C)."));
      break;
    default:  break;                             // A, B: not used
  }
}

// =====================================================================
void doorBegin() {
#if SOFTWARE_SERVO
  pinMode(PIN_DOOR_SERVO, OUTPUT);
  digitalWrite(PIN_DOOR_SERVO, LOW);
#else
  dlServo.attach(PIN_DOOR_SERVO);
  dlServo.write(DOOR_LOCKED_ANGLE);
#endif
  dlLoadCode();
}

void doorUpdate() {
  dlKeypadUpdate();

  if (dlOpen && msSince(dlOpenedAt) >= settingMs(SET_DOOR_LOCK_S)) doorLock();
  if (dlShowWrong && msSince(dlWrongAt) >= 3000UL) dlShowWrong = false;
  if (alertActive(AL_WRONG_PW) && msSince(dlWrongAt) >= DOOR_WRONG_ALERT_MS) alertSet(AL_WRONG_PW, false);
  if (dlLocked && msSince(dlLockedAt) >= KEYPAD_LOCK_MS) { dlLocked = false; dlFails = 0; }

  // servo: move smoothly, 3 degrees every 15 ms
  static unsigned long lastStep = 0;
  if (dlPos != dlTarget && msSince(lastStep) >= 15) {
    lastStep = millis();
    if (dlPos < dlTarget) dlPos = min(dlPos + 3, dlTarget);
    else                  dlPos = max(dlPos - 3, dlTarget);
#if !SOFTWARE_SERVO
    dlServo.write(dlPos);
#endif
  }
#if SOFTWARE_SERVO
  static unsigned long lastPulse = 0;             // one pulse every 20 ms: 544-2400 us
  if (micros() - lastPulse >= 20000UL) {
    lastPulse = micros();
    unsigned int width = 544 + (unsigned long)dlPos * (2400 - 544) / 180;
    digitalWrite(PIN_DOOR_SERVO, HIGH);
    delayMicroseconds(width);
    digitalWrite(PIN_DOOR_SERVO, LOW);
  }
#endif
}

// =====================================================================
bool doorIsOpen()       { return dlOpen; }
bool doorJustOpened()   { return dlOpen && msSince(dlOpenedAt) < 2000UL; }
bool doorShowWrong()    { return dlShowWrong; }
bool doorKeypadLocked() { return dlLocked; }
uint8_t doorTypedLength() { return dlTypedLen; }
int  doorServoAngle()   { return dlPos; }

unsigned long doorSecondsToLock() {
  if (!dlOpen) return 0;
  unsigned long gone = msSince(dlOpenedAt);
  unsigned long lockMs = settingMs(SET_DOOR_LOCK_S);
  return gone >= lockMs ? 0 : (lockMs - gone + 999) / 1000;
}

unsigned long doorKeypadLockSeconds() {
  if (!dlLocked) return 0;
  unsigned long gone = msSince(dlLockedAt);
  return gone >= KEYPAD_LOCK_MS ? 0 : (KEYPAD_LOCK_MS - gone + 999) / 1000;
}

// #####################################################################
//  GATE
// #####################################################################
/*
 * gate.cpp  -  garage gate (ultrasonic sensor + servo on pin 9)
 */

static Servo         gtServo;
static GateState     gtState = GATE_CLOSED;
static int           gtPos = GATE_CLOSED_ANGLE;
static long          gtDistance = -1;
static bool          gtCarNow = false;
static uint8_t       gtCarHits = 0;
static unsigned long gtCarLastSeen = 0;
static ControlMode   gtMode = MODE_AUTO;
static unsigned long gtManualAt = 0;

static void gtSet(GateState s) {
  if (s == gtState) return;
  gtState = s;
  if (s == GATE_OPEN) gtCarLastSeen = millis();        // countdown starts once fully open
  if (s == GATE_OPENING) {
    lcdMainEvent(LCD_EV_GATE_OPENING);                 // main LCD: GATE OPENING (5 s)
    logEvent(LOG_GATE_OPENING);
  }
  if (s == GATE_CLOSED) logEvent(LOG_GATE_CLOSED);
}

void gateBegin() {
  gtServo.attach(PIN_GATE_SERVO);
  gtServo.write(GATE_CLOSED_ANGLE);
  pinMode(PIN_ECHO, INPUT);
}

static void gtReadDistance() {
  digitalWrite(PIN_TRIG, LOW);  delayMicroseconds(2);
  digitalWrite(PIN_TRIG, HIGH); delayMicroseconds(10);
  digitalWrite(PIN_TRIG, LOW);
  unsigned long us = pulseIn(PIN_ECHO, HIGH, 25000UL);     // max ~4 m
  gtDistance = us ? (long)(us / 58UL) : -1;
  gtCarNow = gtDistance >= 2 && gtDistance <= setting(SET_CAR_CM);
  if (gtCarNow) { if (gtCarHits < 255) gtCarHits++; gtCarLastSeen = millis(); }
  else gtCarHits = 0;
}

void gateUpdate() {
  // ultrasonic: 10 readings a second
  static unsigned long lastPing = 0;
  if (msSince(lastPing) >= 100) {
    lastPing = millis();
    gtReadDistance();
  }

  // MANUAL ends after 2 min
  if (gtMode == MODE_MANUAL && msSince(gtManualAt) >= MANUAL_TIMEOUT_MS) {
    gateBackToAuto();
    alertsNotify(F("Gate: back to AUTO (manual time is over)."));
  }

  if (gtMode == MODE_AUTO) {
    switch (gtState) {
      case GATE_CLOSED:  if (gtCarHits >= 2) gtSet(GATE_OPENING); break;
      case GATE_OPENING: if (gtPos == GATE_OPEN_ANGLE) gtSet(GATE_OPEN); break;
      case GATE_OPEN:    if (!gtCarNow && msSince(gtCarLastSeen) >= settingMs(SET_GATE_CLOSE_S)) gtSet(GATE_CLOSING); break;
      case GATE_CLOSING:
        if (gtCarNow)                          gtSet(GATE_OPENING);   // car came back
        else if (gtPos == GATE_CLOSED_ANGLE)   gtSet(GATE_CLOSED);
        break;
    }
  } else {
    // MANUAL: only finish the movement; a car still stops a closing gate
    if (gtState == GATE_OPENING && gtPos == GATE_OPEN_ANGLE)   gtSet(GATE_OPEN);
    if (gtState == GATE_CLOSING && gtCarNow) {
      gtSet(GATE_OPENING);
      alertsNotify(F("Gate stopped closing: a vehicle is in the way."));
    }
    if (gtState == GATE_CLOSING && gtPos == GATE_CLOSED_ANGLE) gtSet(GATE_CLOSED);
  }

  // servo: 1 degree every 20 ms
  static unsigned long lastStep = 0;
  int target = (gtState == GATE_OPENING || gtState == GATE_OPEN) ? GATE_OPEN_ANGLE : GATE_CLOSED_ANGLE;
  if (gtPos != target && msSince(lastStep) >= 20) {
    lastStep = millis();
    gtPos += (gtPos < target) ? 1 : -1;
    gtServo.write(gtPos);
  }
}

// =====================================================================
GateState gateState()      { return gtState; }
long      gateDistanceCm() { return gtDistance; }
bool      gateCarPresent() { return gtCarNow; }
int       gateServoAngle() { return gtPos; }
ControlMode gateMode()     { return gtMode; }

const __FlashStringHelper *gateStateName() {
  switch (gtState) {
    case GATE_OPENING: return F("OPENING");
    case GATE_OPEN:    return F("OPEN");
    case GATE_CLOSING: return F("CLOSING");
    default:           return F("CLOSED");
  }
}

int gateSecondsToClose() {
  if (gtMode != MODE_AUTO || gtState != GATE_OPEN || gtCarNow) return 0;
  unsigned long e = msSince(gtCarLastSeen);
  unsigned long closeMs = settingMs(SET_GATE_CLOSE_S);
  return e >= closeMs ? 0 : (int)((closeMs - e + 999) / 1000);
}

unsigned long gateManualSecondsLeft() {
  if (gtMode != MODE_MANUAL) return 0;
  unsigned long e = msSince(gtManualAt);
  return e >= MANUAL_TIMEOUT_MS ? 0 : (MANUAL_TIMEOUT_MS - e + 999) / 1000;
}

static void gtManual(const char *who) {
  if (gtMode != MODE_MANUAL) logEvent(LOG_GATE_MANUAL, who);
  gtMode = MODE_MANUAL;
  gtManualAt = millis();
}

bool gateManualOpen(const char *who) {
  gtManual(who);
  if (gtState != GATE_OPEN) gtSet(GATE_OPENING);
  return true;
}

bool gateManualClose(const char *who, const __FlashStringHelper **why) {
  if (gtCarNow) {                                   // safety: never close on a car
    if (why) *why = F("A vehicle is in front of the gate. Not closing.");
    return false;
  }
  gtManual(who);
  if (gtState != GATE_CLOSED) gtSet(GATE_CLOSING);
  return true;
}

void gateBackToAuto() {
  if (gtMode == MODE_AUTO) return;
  gtMode = MODE_AUTO;
  gtCarLastSeen = millis();          // AUTO waits the full 15 s before closing an open gate
  logEvent(LOG_GATE_AUTO);
}

// #####################################################################
//  IRRIGATION
// #####################################################################
/*
 * irrigation.cpp  -  garden watering
 */

static PumpState     irState = PUMP_OFF;
static unsigned long irSince = 0;
static int           irPct = -1, irRaw = 0;
static ControlMode   irMode = MODE_AUTO;
static unsigned long irManualAt = 0;

static void irSet(PumpState s) {
  if (s == irState) return;
  irState = s;
  irSince = millis();
  outputPumpRelay(s == PUMP_ON);
  alertSet(AL_PUMP_TIMEOUT, s == PUMP_REST);
  if (s == PUMP_ON) {
    lcdMainEvent(LCD_EV_PUMP_STARTED);           // main LCD: PUMP STARTED (5 s)
    logEvent(LOG_PUMP_ON);
  }
  if (s == PUMP_OFF) logEvent(LOG_PUMP_OFF);
}

void irrigationUpdate() {
  static unsigned long last = 0;
  if (msSince(last) < 1000) return;              // once a second
  last = millis();

  // 8 readings averaged (the sensor is noisy)
  long sum = 0;
  for (uint8_t i = 0; i < 8; i++) sum += analogRead(PIN_SOIL);
  irRaw = (int)(sum / 8);

  bool sensorError = irRaw < 20 || irRaw > 1000;
  alertSet(AL_SOIL_ERR, sensorError);
  irPct = sensorError ? -1 : constrain(map(irRaw, setting(SET_SOIL_DRY), setting(SET_SOIL_WET), 0, 100), 0, 100);

  // MANUAL ends after 2 min
  if (irMode == MODE_MANUAL && msSince(irManualAt) >= MANUAL_TIMEOUT_MS) {
    irrigationBackToAuto();
    alertsNotify(F("Pump: back to AUTO (manual time is over)."));
  }

  // safety for both modes: 3 min max, then 10 min rest
  if (irState == PUMP_ON && msSince(irSince) >= settingMs(SET_PUMP_RUN_S)) { irSet(PUMP_REST); return; }
  if (irState == PUMP_REST) {
    if (msSince(irSince) >= settingMs(SET_PUMP_REST_S)) irSet(PUMP_OFF);
    return;
  }

  if (irMode != MODE_AUTO) return;               // MANUAL: the user decides
  if (millis() < SENSOR_SETTLE_MS) return;       // sensor still starting up
  if (sensorError) {                             // never water blind
    if (irState == PUMP_ON) irSet(PUMP_OFF);
    return;
  }
  if (irState == PUMP_OFF && irPct < setting(SET_PUMP_ON_PCT)) irSet(PUMP_ON);
  else if (irState == PUMP_ON && irPct >= setting(SET_PUMP_OFF_PCT)) irSet(PUMP_OFF);
}

// =====================================================================
int         soilPercent()    { return irPct; }
int         soilRaw()        { return irRaw; }
PumpState   pumpState()      { return irState; }
ControlMode irrigationMode() { return irMode; }

const __FlashStringHelper *pumpStateName() {
  if (irState == PUMP_ON)   return F("ON");
  if (irState == PUMP_REST) return F("RESTING");
  return F("OFF");
}

unsigned long pumpRunSeconds() { return irState == PUMP_ON ? msSince(irSince) / 1000UL : 0; }

unsigned long pumpRestSecondsLeft() {
  if (irState != PUMP_REST) return 0;
  unsigned long e = msSince(irSince);
  unsigned long rest = settingMs(SET_PUMP_REST_S);
  return e >= rest ? 0 : (rest - e + 999) / 1000;
}

unsigned long irrigationManualSecondsLeft() {
  if (irMode != MODE_MANUAL) return 0;
  unsigned long e = msSince(irManualAt);
  return e >= MANUAL_TIMEOUT_MS ? 0 : (MANUAL_TIMEOUT_MS - e + 999) / 1000;
}

static void irManual(const char *who) {
  if (irMode != MODE_MANUAL) logEvent(LOG_PUMP_MANUAL, who);
  irMode = MODE_MANUAL;
  irManualAt = millis();
}

bool pumpManualStart(const char *who, const __FlashStringHelper **why) {
  if (irState == PUMP_REST) {                    // protect the pump
    if (why) *why = F("The pump is resting after 3 min of work. Try later.");
    return false;
  }
  irManual(who);
  irSet(PUMP_ON);
  return true;
}

void pumpManualStop(const char *who) {
  irManual(who);
  if (irState == PUMP_ON) irSet(PUMP_OFF);
}

void irrigationBackToAuto() {
  if (irMode == MODE_AUTO) return;
  irMode = MODE_AUTO;
  logEvent(LOG_PUMP_AUTO);
}

// #####################################################################
//  SOLAR
// #####################################################################
/*
 * solar.cpp  -  dual-axis solar tracker
 */

static SolarMotor slH = { PIN_H_EN, PIN_H_IN1, PIN_H_IN2, 0, 0, 0 };   // +1 right, -1 left
static SolarMotor slV = { PIN_V_EN, PIN_V_IN3, PIN_V_IN4, 0, 0, 0 };   // +1 up,    -1 down

static SolarState slState = SOLAR_ALIGNED;
static int  slTL = 0, slTR = 0, slBL = 0, slBR = 0, slAvg = 0, slDH = 0, slDV = 0;
static bool slFilterReady = false;

static int8_t        slJogH = 0, slJogV = 0;     // diagnostics jog
static unsigned long slJogAt = 0;

// ---------------------------------------------------------------------
static void slStop(SolarMotor &m) {
  analogWrite(m.en, 0);
  digitalWrite(m.inA, LOW);
  digitalWrite(m.inB, LOW);
  if (m.dir != 0) m.stoppedAt = millis();
  m.dir = 0;
}

static void slStopBoth() { slStop(slH); slStop(slV); }

// reversing always pauses 0.3 s (protects motor and driver)
static void slDrive(SolarMotor &m, int8_t dir) {
  if (dir == 0)     { slStop(m); return; }
  if (dir == m.dir) return;
  if (m.dir != 0)   { slStop(m); return; }
  if (msSince(m.stoppedAt) < 300) return;
  digitalWrite(m.inA, dir > 0 ? HIGH : LOW);
  digitalWrite(m.inB, dir < 0 ? HIGH : LOW);
  analogWrite(m.en, (uint8_t)setting(SET_MOTOR_SPEED));
  m.dir = dir;
  m.moveStart = millis();
}

static const uint8_t SL_LIMIT_PINS[4] = { PIN_LIM_LEFT, PIN_LIM_RIGHT, PIN_LIM_DOWN, PIN_LIM_UP };

bool solarLimit(uint8_t i) {
  if (i > 3) return false;
  bool high = digitalRead(SL_LIMIT_PINS[i]) == HIGH;
  return LIMIT_SWITCH_NC ? high : !high;          // pressed?
}

static int slRead(uint8_t pin) {
  int v = analogRead(pin);
  return LDR_INVERTED ? 1023 - v : v;             // always: more light = bigger number
}

// wanted direction for one axis; returns true if it has moved too long (fault)
static bool slTrack(SolarMotor &m, int diff, uint8_t limNeg, uint8_t limPos) {
  int8_t want = 0;
  int size = abs(diff);
  if (m.dir != 0) { if (size > setting(SET_SOLAR_STOP))  want = diff > 0 ? 1 : -1; }
  else            { if (size > setting(SET_SOLAR_START)) want = diff > 0 ? 1 : -1; }
  if (want > 0 && solarLimit(limPos)) want = 0;   // end of travel
  if (want < 0 && solarLimit(limNeg)) want = 0;
  if (want != 0 && m.dir == want && msSince(m.moveStart) > SOLAR_TIMEOUT_MS) return true;
  slDrive(m, want);
  return false;
}

// ---------------------------------------------------------------------
void solarBegin() {
  for (uint8_t i = 0; i < 4; i++) pinMode(SL_LIMIT_PINS[i], INPUT_PULLUP);
  slStopBoth();
  slH.stoppedAt = slV.stoppedAt = millis();
}

void solarUpdate() {
  static unsigned long last = 0;
  if (msSince(last) < 50) return;                 // 20 checks a second
  last = millis();

  int tl = slRead(PIN_LDR_TL), tr = slRead(PIN_LDR_TR);
  int bl = slRead(PIN_LDR_BL), br = slRead(PIN_LDR_BR);
  if (!slFilterReady) { slTL = tl; slTR = tr; slBL = bl; slBR = br; slFilterReady = true; }
  slTL = (slTL * 3 + tl) / 4;  slTR = (slTR * 3 + tr) / 4;        // smoothing
  slBL = (slBL * 3 + bl) / 4;  slBR = (slBR * 3 + br) / 4;
  slAvg = (slTL + slTR + slBL + slBR) / 4;
  slDH  = (slTR + slBR) / 2 - (slTL + slBL) / 2;                   // > 0: right brighter
  slDV  = (slTL + slTR) / 2 - (slBL + slBR) / 2;                   // > 0: top brighter

  // diagnostics jog has priority (limits are still respected)
  if (slJogH || slJogV) {
    if (msSince(slJogAt) >= SOLAR_JOG_MS
        || (slJogH > 0 && solarLimit(1)) || (slJogH < 0 && solarLimit(0))
        || (slJogV > 0 && solarLimit(3)) || (slJogV < 0 && solarLimit(2))) {
      slJogH = slJogV = 0;
      slStopBoth();
    } else {
      slDrive(slH, slJogH);
      slDrive(slV, slJogV);
    }
    return;
  }

  if (millis() < SENSOR_SETTLE_MS) return;        // sensors still starting up

  if (slState == SOLAR_FAULT) { slStopBoth(); return; }
  if (slState == SOLAR_NIGHT) {
    if (slAvg > setting(SET_DAY_ABOVE)) slState = SOLAR_ALIGNED;
    else { slStopBoth(); return; }
  } else if (slAvg < setting(SET_NIGHT_BELOW)) {
    slState = SOLAR_NIGHT;
    slStopBoth();
    return;
  }

  bool fH = slTrack(slH, slDH, 0, 1);              // limits: left, right
  bool fV = slTrack(slV, slDV, 2, 3);              // limits: down, up
  if (fH || fV) {
    slStopBoth();
    slState = SOLAR_FAULT;
    alertSet(AL_SOLAR_FAULT, true);
  } else {
    slState = (slH.dir || slV.dir) ? SOLAR_TRACKING : SOLAR_ALIGNED;
  }
}

// ---------------------------------------------------------------------
SolarState solarState()    { return slState; }
int    solarLight()        { return slAvg; }
int    solarDiffH()        { return slDH; }
int    solarDiffV()        { return slDV; }
int8_t solarMotorDirH()    { return slH.dir; }
int8_t solarMotorDirV()    { return slV.dir; }

int solarSensor(uint8_t i) {
  switch (i) { case 0: return slTL; case 1: return slTR; case 2: return slBL; default: return slBR; }
}

const __FlashStringHelper *solarStateName() {
  switch (slState) {
    case SOLAR_TRACKING: return F("TRACKING");
    case SOLAR_NIGHT:    return F("NIGHT");
    case SOLAR_FAULT:    return F("FAULT");
    default:             return F("ALIGNED");
  }
}

bool solarResetFault(const char *who) {
  if (slState != SOLAR_FAULT) return false;
  slState = SOLAR_ALIGNED;
  alertSet(AL_SOLAR_FAULT, false);
  logEvent(LOG_SOLAR_RESET, who);
  return true;
}

bool solarJog(int8_t h, int8_t v, const __FlashStringHelper **why) {
  if ((h > 0 && solarLimit(1)) || (h < 0 && solarLimit(0)) ||
      (v > 0 && solarLimit(3)) || (v < 0 && solarLimit(2))) {
    if (why) *why = F("The limit switch on that side is pressed. Not moving.");
    return false;
  }
  slStopBoth();
  slJogH = h;
  slJogV = v;
  slJogAt = millis();
  return true;
}
