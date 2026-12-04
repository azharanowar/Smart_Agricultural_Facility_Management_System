# User guide (serial menu)

Open the Serial Monitor at **115200 baud** with line ending **Newline**. Type a number and press Enter. When you see *"Send any key to continue"*, send any character.

## Start screen

| Option | What it does |
|---|---|
| 1 Login | Username + password. 3 wrong passwords lock that account for 60 s. |
| 2 Create account | Username, password (asked twice: *"enter password again"*), security question + answer. **The first account is ADMIN.** |
| 3 Forgot password | Answer your security question, then set a new password. |
| 4 Clear screen | Scrolls old text away. |

## Main menu (after login)

The session is checked before every action. If it has ended, you go back to the start screen.

| # | Screen | Contents |
|---|---|---|
| 1 | Live dashboard | One status line every 5 s. Send any key to stop; it also stops by itself after 2 min. |
| 2 | Safety | Fire and gas readings and status. Silence buzzers for 2 min, or turn them back on. |
| 3 | Climate | Temperature, humidity, AC / heater state. |
| 4 | Weather | Rain reading and status. |
| 5 | Door lock | Lock state. Unlock (locks again by itself), lock now, change the keypad code (ADMIN). |
| 6 | Garage gate | Distance, gate state. Open / close (MANUAL for 2 min), back to AUTO. |
| 7 | Irrigation | Soil %, pump state. Start / stop pump (MANUAL), back to AUTO. |
| 8 | Solar tracker | Light sensors, motors, limit switches. Reset a solar fault (keypad **C** also works). |
| 9 | Settings (ADMIN) | Change limits and times; they are saved in EEPROM. |
| 10 | Diagnostics (ADMIN) | Raw sensor values, LED / buzzer / motor tests. |
| 11 | My account | Session info, change password, change security question. |
| 12 | Activity log | Recent events (since power-on), saved events (ADMIN, kept after power-off). |
| 13 | User management (ADMIN) | List / add / delete users, reset a password, change role, factory reset. |
| 14 | Clear screen | |
| 0 | Logout | |

## AUTO and MANUAL

- **AUTO:** the system decides. The gate opens for cars; the pump follows the soil moisture.
- **MANUAL:** you decide from the menu, for example "open the gate now". After **2 minutes** it goes back to AUTO by itself, so it is never left in the wrong state.
- **Safety always wins.** Fire or gas alarms cannot be switched off from the menu, only silenced. The pump still stops after its maximum run time.

## Alerts

When an alarm starts (FIRE, GAS, RAIN, wrong door code…), the message is printed **above the next screen**, not in the middle of what you are typing. FIRE and GAS redraw the current menu straight away so they are seen at once.

## Keypad (at the door)

- `0–9` type the code, `#` enter, `*` clear.
- 3 wrong codes → keypad locked for 60 s; the door LCD and the main LCD show it.
- `C` resets a solar tracker fault.
