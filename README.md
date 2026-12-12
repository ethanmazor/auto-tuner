# Automatic guitar tuner

An ESP32-S3 device that listens to a plucked guitar string, measures how far it is from pitch, and turns the tuning
peg with a small gearmotor until the string is within ±5 cents.

A piezo pickup and an op-amp front end feed the ADC. The firmware measures the pitch with the YIN algorithm and
converts the error in cents into a move counted on the motor's encoder. It then listens again and repeats until the
string is in tune. A 240×240 LCD shows the note and a cents meter; a 5-way nav switch selects the string and starts tuning.

**Documentation:** the [`docs/`](docs/) folder is a small website covering the firmware architecture, the tunable
parameters, a code walkthrough, the schematics and background reading. Open `docs/index.html` in a browser, or
publish it with GitHub Pages (Settings → Pages → `main`, `/docs`).

## Hardware

| Part | Used for |
|---|---|
| ESP32-S3-DevKitC-1 | Microcontroller, powered and connected over USB |
| 27 mm piezo disc + MCP6004 front end | Picking up the string's vibration |
| Pololu #5200 380:1 HPCB 6 V gearmotor with 12 CPR encoder | Turning the tuning peg |
| TB6612FNG motor driver | Driving the motor from a 5 V USB power bank |
| 1.54″ 240×240 ST7789 LCD, 5-way nav switch | Display and controls |
| 3D-printed handle | Holding the motor on the tuning key ([`hardware/mechanical/handle/`](hardware/mechanical/handle/)) |

Schematics: [`hardware/electrical/`](hardware/electrical/).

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

## Build and flash

Requires [ESP-IDF](https://docs.espressif.com/projects/esp-idf/) v6.1.

```
idf.py set-target esp32s3
idf.py build flash monitor
```

Flash over the DevKit's native **USB** port; the firmware's serial console and the viewer use that port.

## Host tests

The pitch detection and tuning logic run on a PC with gcc and CMake:

```
cmake -S host_test -B host_test/build
cmake --build host_test/build
host_test/build/tests
```

## Viewer

Open `tools/viewer.html` in Chrome or Edge, click **Connect**, and pick the DevKit's USB port. It shows the live
waveform, spectrum and pitch readings, and can jog the motor, calibrate each string and record tuning sessions.

## AI use

Most of the code and documentation was written with Claude (Anthropic). See [AI_POLICY.md](AI_POLICY.md).
