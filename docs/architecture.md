# How the code works

## Files

| File | Contents |
|---|---|
| `SmartAgriFacility.ino` | `setup()` prints the start-up steps (`[....] Loading accounts ... done`) and starts every module. `loop()` runs `systemTick()`, prints pending alerts and runs the menu. |
| `config.h` | Every pin, limit, time and on/off switch, each with a comment. Includes the `msSince()` macro and the `ControlMode` enum. |
| `utils.h/.cpp` | **cli_utils:** headers, menu items, `[ OK ]` / `[FAIL]` / `[WARN]` / `[INFO]` lines. **cli_input:** read text, int and float safely, with limits, timeouts and no crashes. **sha256:** hashing, salt, constant-time compare. **storage:** EEPROM layout, start-up check. **eventlog:** activity log. |
| `components.h/.cpp` | settings, alarm_output, alerts, safety, weather, climate, lcd_display, door_lock, gate, irrigation, solar. |
| `app.h/.cpp` | users, session, auth, menu, device screens, control screens, settings screens. |

All `struct`s and `enum`s are in the headers. The Arduino IDE adds function prototypes at the top of the `.ino`, so types must be known before that point.

## Never blocking

- Nothing uses long `delay()`. Every module keeps its own timer with `millis()`.
- `systemTick()` reads the sensors, runs the logic and updates the LCDs and outputs.
- While the menu waits for typing, the input functions keep calling `systemTick()` (an *idle hook*). The farm keeps running during login, menus and the dashboard.
- Every timer uses `msSince(t)`, which survives the `millis()` roll-over after 49 days.

## Alarms

- **Fire / gas:** an alarm needs 3 alarm readings in a row (50 ms apart) to start. The reading must be normal for 2 s before it stops. Sensors are ignored for 3 s after power-on (`SENSOR_SETTLE_MS`). The gas sensor also has a warm-up time on a real board.
- **Alert list:** `alerts` keeps the active alarms. The CLI prints a banner **above the next screen**. FIRE and GAS redraw the current menu at once.
- **Log:** sensor events are rate-limited, so a flickering sensor cannot fill the log or wear out the EEPROM.

## Main LCD

- **Normal:** `Green House` / `Temp: 24.5 C`.
- **Events** (gate opening, wrong password, pump started, rain…) are queued and each is shown for 5 s.
- **FIRE / GAS** stay on the screen until they are normal again.

## Security

- **Passwords:** a random salt per user (from analog noise), then SHA-256(salt + password) repeated `HASH_ROUNDS` (32) times. Only the salt and hash are stored.
- **Comparisons** are constant-time.
- **Door keypad code:** stored the same way (hashed), never in plain text.
- **Lock-outs:** 3 wrong passwords lock that account for 60 s; 3 wrong keypad codes lock the keypad for 60 s.
- **Session:** checked before every action. USER / ADMIN roles control which screens are allowed. The last ADMIN cannot be deleted or demoted.

## EEPROM layout (4096 bytes)

| Address | Size | Contents |
|---|---|---|
| 0 | 16 | header (magic + version). If it is wrong, the EEPROM is formatted. |
| 16 | 8 × 93 | user records (name, role, salt, hash, security question, answer hash) |
| 768 | 32 × 21 | saved activity log (ring buffer, newest found by sequence number) |
| 1472 | 48 | door code (salt + hash) |
| 1520 | 64 | settings (limits and times changed by an ADMIN) |
