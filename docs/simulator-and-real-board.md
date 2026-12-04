# Cirkit Designer and the real board

## Cirkit Designer (or another online simulator)

- Circuit: https://app.cirkitdesigner.com/project/de60798e-3a05-4b55-8bfa-0917e7bdc201. Add the 8 files from `SmartAgriFacility/` to the code panel.
- The serial console works line by line:
  - **No colours:** ANSI codes would show as junk.
  - **No real screen clear:** "Clear screen" scrolls old text away instead. You can turn on a real clear with `CLI_REAL_CLEAR 1` for terminals that support it.
  - **No echo:** `CLI_ECHO 0`, because the simulator already shows what you type.
  - **"Send any key to continue":** the console cannot send an empty line.
- The EEPROM starts **empty on every run**, so accounts are lost. `SIMULATOR_TEST_ACCOUNT 1` creates **admin / admin123** at start-up.
- `GAS_WARMUP_MS 0` because a simulated gas sensor needs no warm-up.
- If the door servo does not move in the simulator, try `SOFTWARE_SERVO 1`.

## Real Arduino Mega: checklist

In `config.h`:

- [ ] `SIMULATOR_TEST_ACCOUNT 0`. Otherwise anyone can log in as admin/admin123.
- [ ] `GAS_WARMUP_MS 60000UL` (MQ heater warm-up).
- [ ] `GAS_THRESHOLD` about 300–400 for a real MQ sensor (120 is for Cirkit).
- [ ] Calibrate `SOIL_DRY_RAW` (sensor in dry soil) and `SOIL_WET_RAW` (sensor in water).
- [ ] Check `BUZZER_TYPE`, `RELAY_ACTIVE_LOW`, `LDR_INVERTED` and `LIMIT_SWITCH_NC` for your modules.
- [ ] Change the default door code `1234` from the menu (Door lock → Change keypad code).

On first start with an empty EEPROM, the system asks you to create the first account, which becomes the ADMIN.
