# Hardware

Circuit: [Cirkit Designer project](https://app.cirkitdesigner.com/project/de60798e-3a05-4b55-8bfa-0917e7bdc201) · diagram: [circuit-diagram.jpg](circuit-diagram.jpg)

## Components (as in the circuit)

| Qty | Component | Used for |
|---|---|---|
| 1 | Arduino Mega 2560 | controller |
| 4 | LCD 16×2 (parallel) | main, door, safety, garden |
| 1 | 4×4 keypad | door code |
| 2 | Servo | door lock (pin 22), garage gate (pin 9) |
| 1 | HC-SR04 ultrasonic sensor | car detection at the gate |
| 1 | Flame sensor module | fire |
| 1 | MQ gas sensor module | gas leak |
| 1 | YL-83 rain sensor + module | rain |
| 1 | Capacitive soil moisture sensor v1.0 | irrigation |
| 1 | DHT22 | temperature + humidity |
| 1 | Relay module + water pump + 5 V supply | irrigation |
| 4 | Light-sensor (LDR) modules | solar tracker |
| 1 | L298N + 12 V supply + 2 DC gear motors | solar tracker base and tilt |
| 4 | Limit switches | solar tracker end stops |
| 1 | Solar panel + charge controller + battery | solar power |
| LEDs | red/green (fire, gas), rain LED, blue (AC), red (heater) | status |
| 3 | Buzzers | fire, gas, rain |

## Pin map (`SmartAgriFacility/config.h`)

### LCDs (shared data lines, one Enable pin each)

| Signal | Pin |
|---|---|
| RS | 7 |
| D4, D5, D6, D7 | 5, 4, 3, 2 |
| E: main LCD | 6 |
| E: door LCD | 32 |
| E: safety LCD | 33 |
| E: garden LCD | 34 |

### Sensors and outputs

| Module | Part | Pin |
|---|---|---|
| Climate | DHT22 data | 8 |
| | AC LED (blue) | 41 |
| | Heater LED (red) | 42 |
| Weather | Rain sensor AO | A0 |
| | Rain LED / buzzer | 11 / 10 |
| Safety | Flame sensor AO | A1 |
| | Fire LED red / green / buzzer | 50 / 48 / 51 |
| | Gas sensor AO | A2 |
| | Gas LED red / green / buzzer | 52 / 49 / 53 |
| Random salt | unused analog pin | A3 |
| Irrigation | Soil sensor AO | A4 |
| | Pump relay IN | 30 |
| Door | Lock servo | 22 |
| | Keypad rows / columns | 23, 25, 27, 29 / 31, 35, 37, 39 |
| Gate | Gate servo | 9 |
| | Ultrasonic TRIG / ECHO | 24 / 26 |
| Solar | LDR top-left / top-right / bottom-left / bottom-right | A5 / A6 / A7 / A8 |
| | L298N motor 1 (base): EN, IN1, IN2 | 12, 16, 17 |
| | L298N motor 2 (tilt): EN, IN3, IN4 | 13, 18, 19 |
| | Limit switches left / right / down / up | 20 / 21 / 28 / 43 |

## Options for your modules (`config.h`)

| Option | Meaning |
|---|---|
| `BUZZER_TYPE` | 0 = active, 1 = low-trigger module, 2 = passive |
| `RELAY_ACTIVE_LOW` | 1 if your relay switches on with LOW |
| `LDR_INVERTED` | 1 for light modules that read lower in more light |
| `LIMIT_SWITCH_NC` | 0 = switches read LOW when pressed |
