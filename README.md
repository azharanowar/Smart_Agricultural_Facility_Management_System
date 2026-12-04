# Smart Agricultural Facility Management System

An **Arduino Mega 2560** smart farm, designed and simulated in **Cirkit Designer**.

🔗 **Circuit (Cirkit Designer):** https://app.cirkitdesigner.com/project/de60798e-3a05-4b55-8bfa-0917e7bdc201

![Circuit diagram](docs/circuit-diagram-preview.jpg)
*Full-size diagram: [docs/circuit-diagram.jpg](docs/circuit-diagram.jpg)*

▶ **Story video (3D):** [media/Smart_Agricultural_Facility_Story_3D.mp4](media/Smart_Agricultural_Facility_Story_3D.mp4)  ·  **(2D):** [media/Smart_Agricultural_Facility_Story_2D.mp4](media/Smart_Agricultural_Facility_Story_2D.mp4)

---

## Features

| Module | Components in the circuit | What it does |
|---|---|---|
| 🔥 **Safety** | Flame sensor, MQ gas sensor, red/green LEDs and a buzzer for each | Fire when the flame reading is below 200; gas leak at 120 or more. The alarm stays on until the reading is normal for 2 s. Buzzers can be silenced for 2 min. |
| 🌡 **Climate** | DHT22, blue LED (AC), red LED (heater) | AC above 27 °C, heater below 5 °C. The heater is blocked during fire or gas. |
| 🌧 **Weather** | YL-83 rain sensor + module, LED, buzzer | Rain when the reading is below 500. Shown on the main and garden LCDs. |
| 🔐 **Door lock** | 4×4 keypad, servo (pin 22), door LCD | Code stored **hashed** (default `1234`). Locks again by itself after 15 s. 3 wrong codes lock the keypad for 60 s. |
| 🚗 **Garage gate** | HC-SR04 ultrasonic, servo (pin 9) | Opens when a car is closer than 50 cm and closes 15 s after it leaves. AUTO / MANUAL mode. |
| 💧 **Irrigation** | Capacitive soil moisture sensor, relay, water pump (5 V supply) | Pump ON below 40 %, OFF at 60 %. Runs at most 3 min, then rests 10 min. AUTO / MANUAL mode. |
| ☀️ **Solar tracker** | Solar panel, 4 light-sensor modules, L298N (12 V), 2 DC gear motors, 4 limit switches, charge controller + battery | Turns and tilts the panel toward the brightest side. Rests at night. Reports a fault if a move takes longer than 20 s. |
| 📟 **4 LCDs (16×2)** | Main, door, safety, garden | **Main:** temperature, plus each event for 5 s. **Door:** keypad. **Safety:** fire and gas. **Garden:** rain and soil/pump. |
| 👤 **Users** (serial menu) | EEPROM | Register, login, forgot/reset password. Salted SHA-256 hashes. USER / ADMIN roles. Session checked before every action. |
| 📝 **Activity log** | RAM + EEPROM | Recent events since power-on; the last 32 important events are kept after power-off. |

---

## Repository layout

```
smart-agri-facility/
├── SmartAgriFacility/            ← Arduino sketch (open SmartAgriFacility.ino)
│   ├── SmartAgriFacility.ino     main: setup(), loop()
│   ├── config.h                  all pins, limits and times
│   ├── utils.h / utils.cpp       CLI output + safe input, SHA-256, EEPROM, activity log
│   ├── components.h / .cpp       all hardware modules
│   └── app.h / app.cpp           users, login, session, menus, screens
├── docs/
│   ├── circuit-diagram.jpg       Cirkit Designer circuit
│   ├── hardware.md               components + pin map
│   ├── user-guide.md             how to use the serial menu
│   ├── architecture.md           how the code works
│   └── simulator-and-real-board.md
├── media/                        story videos
└── .github/                      build check + issue templates
```

---

## Run it in Cirkit Designer

1. Open the [Cirkit project](https://app.cirkitdesigner.com/project/de60798e-3a05-4b55-8bfa-0917e7bdc201).
2. In the code panel, add the 8 files from `SmartAgriFacility/` with the same file names.
3. Make sure these libraries are added: **Keypad**, **DHTStable**, **LiquidCrystal**, **Servo**.
4. Start the simulation and open the Serial Monitor. Log in with the test account **admin / admin123**. It is created at start-up because Cirkit's EEPROM is empty on every run.

## Run it on a real Arduino Mega

1. Install the Arduino IDE and the libraries **Keypad** (Mark Stanley, Alexander Brevig) and **DHTStable** (Rob Tillaart). LiquidCrystal, Servo and EEPROM are built in.
2. Open `SmartAgriFacility/SmartAgriFacility.ino`.
3. In `config.h`, set `SIMULATOR_TEST_ACCOUNT 0` and `GAS_WARMUP_MS 60000UL`, and calibrate the soil sensor. See [docs/simulator-and-real-board.md](docs/simulator-and-real-board.md).
4. Board: **Arduino Mega or Mega 2560**. Upload, then open the Serial Monitor at **115200 baud**.

---

## License

MIT; see [LICENSE](LICENSE).
