# Automatic Guitar Tuner

A motorized guitar tuner built on the ESP32-S3. Hold it on a tuning peg, select the string and pluck. The tuner
measures the pitch through a piezo pickup, then turns the peg with a gearmotor until the string is within
±5 cents of the target note.

<img src="hardware/mechanical/handle/preview/assembly_assembled.png" alt="CAD render of the motor handle and peg coupler" width="260">

**Status:** breadboard prototype. The motor settings for each string are still estimates, so
[calibrate](#calibration) them for your guitar before use.

## Features

- **Closed-loop tuning:** the tuner measures the pitch again after each move and corrects the remaining error.
- **Piezo pickup:** the tuner senses vibration through the headstock and does not use a microphone.
- **Safety stops:** the motor stops on a stall, a timeout, an encoder fault, a pitch change in the wrong direction or
  a total of two peg turns. The tuner also stops if a reading is more than 150 cents sharp.
- **PC viewer:** a browser page shows the live signal, spectrum and pitch readings. It also controls the motor,
  calibrates each string and records data.

## How it works

1. The piezo disc picks up the string vibration. An op-amp circuit amplifies and filters the signal.
2. The ESP32-S3 samples the signal at 8 kHz. The YIN algorithm finds the pitch every 64 ms.
3. When two readings in a row agree, the firmware converts the pitch error into a number of encoder counts.
4. The motor turns the peg by that amount. The tuner then listens again.
5. The cycle repeats until the string is in tune.

A sharp string is first loosened to below the note, so the last move always tightens the string. This removes gear
backlash.

The documentation in `docs/` explains the design in detail. Open `docs/index.html` in a browser to read it.

## Hardware

| Component | Purpose |
|---|---|
| ESP32-S3-DevKitC-1 | Pitch detection, motor control, display, controls and USB serial link |
| Piezo disc (27 mm) | Picks up the string vibration through the headstock |
| MCP6004 op-amp front end | Centers the signal on 1.65 V, amplifies it and filters it to 34 Hz–1.56 kHz |
| Pololu #5200 gearmotor (380:1) with 12 CPR encoder | Turns the tuning peg and measures the rotation |
| TB6612FNG motor driver | Controls motor direction, speed and standby |
| 1.54″ 240×240 LCD (ST7789) | Shows the target note, a cents meter and the tuner state |
| 5-way nav switch | Selects the string and starts tuning |
| 5 V USB power bank | Powers the motor. The DevKit has a separate USB supply |
| 3D-printed handle, peg coupler and motor hub | Hold the motor body and connect its shaft to the peg |

### Block diagram

![System block diagram](hardware/electrical/block_diagram.svg)

### Analog front end

![Analog front end schematic](hardware/electrical/afe_schematic.svg)

### MCU and digital I/O

![MCU and digital I/O schematic](hardware/electrical/mcu_schematic.svg)

## Firmware

The firmware uses ESP-IDF and runs two FreeRTOS tasks:

- **Core 1:** audio, pitch detection and motor control.
- **Core 0:** display, nav switch and serial commands.

| ESP32-S3 peripheral | Use |
|---|---|
| ADC1 (continuous, DMA) | Samples the front end at 8 kHz, 12 bits |
| LEDC (PWM) | 20 kHz speed signal to the motor driver |
| PCNT (pulse counter) | Counts the encoder signals for position, direction and stall detection |
| GPIO | Nav switch, motor direction and standby, LCD control |
| SPI (DMA) | Sends frames to the LCD at 40 MHz |
| USB Serial/JTAG | Streams data to the PC viewer and receives commands |
| Task watchdog | Resets the chip if the tuning task stops for 1 s. A pull-down keeps the motor off during the reset |

## Getting started

### Build and flash

Install [ESP-IDF v6.1](https://docs.espressif.com/projects/esp-idf/en/latest/esp32s3/get-started/), or open the
repository in the included dev container. Connect the native USB port of the DevKit, then run:

```sh
idf.py build
idf.py -p PORT flash monitor
```

Replace `PORT` with the serial port of the board, for example `COM5` or `/dev/ttyACM0`.

### Calibration

Each string needs two values: the pitch change per encoder count and the motor direction that tightens it.

1. Close the serial monitor. Open `tools/viewer.html` in Chrome or Edge and click **Connect**.
2. Select a string, tune it roughly by hand and put the tuner on its peg.
3. Click **Calibrate** and follow the instructions. Do this for each string.
4. Click **Copy for config.h**, paste the two lines into `main/config.h` and flash the firmware again.

### Tune a string

1. Put the tuner on the tuning peg.
2. Push the nav switch left or right to select the string.
3. Push the center of the switch, then pluck the string.
4. Pluck again when the sound fades, until the display shows **IN TUNE**. The tuner then selects the next string.

Push the center of the switch during tuning to stop the motor.

### Run the tests

The pitch detection and move calculation also build on a PC:

```sh
cd host_test
cmake -B build
cmake --build build
./build/tests
```

## Design notes

- **Motor supply:** do not put a resistor in series with the motor supply. A 100 Ω series resistor dropped the rail to
  about 1.5 V under load, and the motor did not turn.
- **Motor mounting:** the motor body must be held, or it turns instead of the peg. The handle locks it in a rectangular
  channel.
- **Bias filtering:** the 1.65 V bias uses a 100 kΩ / 100 kΩ divider with a 1 µF capacitor. Without the capacitor,
  noise from the 3.3 V supply enters the signal.
- **Pitch glide:** a hard pluck starts sharp and settles in about half a second. The firmware ignores the first 600 ms
  of each pluck.

## Comparison with similar products

The best-known alternative is the **Roadie 3**, a handheld robotic tuner. Some guitars have robotic tuning machines
built into the headstock, such as the Tronical systems on some Gibson models. This project differs in three ways:

- **Cost:** it uses low-cost, off-the-shelf parts.
- **Sensing:** it uses a piezo disc and a custom analog front end.
- **Openness:** it streams the raw signal, pitch readings and motor data to a PC, and all tuning parameters are
  documented and adjustable.

## Roadmap

- **Automatic string detection:** identify the plucked string without manual selection.
- **Full battery power:** run the ESP32-S3 and the motor from one battery.
- **Battery monitoring:** add a battery gauge and a low-battery cutoff.
- **Alternate tunings:** add drop D, DADGAD, open G, half-step down and others.
- **Adaptive motor control:** learn the pitch change per turn from each tuning attempt.
- **Machine learning:** evaluate ML-based pitch detection.

## Repository layout

```
main/                     firmware (ESP-IDF): audio, motor, display, tasks, state machine
components/tuner_core/    hardware-independent code: YIN pitch detection, tuning-move calculation
host_test/                unit tests and an offline analysis tool, built for the PC
tools/viewer.html         browser tool (Web Serial): live signal, readings, motor control, calibration
tools/                    session report, font generator, scope import, docs builder
docs/                     documentation website
hardware/                 schematics, motor handle (OpenSCAD + STL)
data/                     recorded plucks and scope captures
```

## References

**APIs and libraries**

| Used | Where | Source |
|---|---|---|
| ESP-IDF v6.1 (Espressif, Apache 2.0): ADC continuous-mode, LEDC (PWM), PCNT (pulse counter), GPIO, SPI master, `esp_lcd` with its ST7789 panel driver, USB Serial/JTAG and task watchdog drivers | `main/` | [docs.espressif.com/projects/esp-idf](https://docs.espressif.com/projects/esp-idf/en/latest/esp32s3/) |
| FreeRTOS (bundled with ESP-IDF, MIT): tasks, queues, semaphores | `main/` | [freertos.org](https://www.freertos.org/) |
| Web Serial API (Chrome / Edge) | `tools/viewer.html` | [MDN: Web Serial API](https://developer.mozilla.org/en-US/docs/Web/API/Web_Serial_API) |
| Pillow (Python imaging library) | `tools/make_fonts.py` | [python-pillow.org](https://python-pillow.org/) |
| DejaVu Sans Bold font (Bitstream Vera / DejaVu license) | glyphs in `main/fonts.c` | [dejavu-fonts.github.io](https://dejavu-fonts.github.io/) |
| OpenSCAD | `hardware/mechanical/handle/` | [openscad.org](https://openscad.org/) |
| Mermaid 11 and highlight.js 11.9 (loaded from public CDNs) | `docs/` website | [mermaid.js.org](https://mermaid.js.org/), [highlightjs.org](https://highlightjs.org/) |

**Algorithms, data and models**

- **YIN pitch detection:** A. de Cheveigné and H. Kawahara, "YIN, a fundamental frequency estimator for speech and
  music," *J. Acoust. Soc. Am.* 111(4), 1917–1930, 2002, [doi:10.1121/1.1458024](https://doi.org/10.1121/1.1458024).
  Implemented from the paper in `components/tuner_core/pitch.c`.
- **Pololu CAD models** of the #5200 gearmotor and #1996 shaft hub, from [pololu.com](https://www.pololu.com/),
  used for fit checks in `hardware/mechanical/handle/preview/`.
- **Datasheets:** ESP32-S3, TB6612FNG, MCP6004 and ST7789. Links, and further background reading, are on the
  [docs website's Background page](docs/background.html).

## AI use

Most of the code and documentation was written with Claude (Anthropic). See [AI_POLICY.md](AI_POLICY.md).
