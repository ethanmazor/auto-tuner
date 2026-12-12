# Automatic guitar tuner

An ESP32-S3 device that tunes a guitar string by itself. Hold it on the tuning peg, choose the string with the nav
switch, press to start and pluck. The device measures the pitch from the string's vibration, turns the peg with a
gearmotor until the string is within **±5 cents**, shows IN TUNE, and moves on to the next string.

**How it works:** a piezo disc and an op-amp front end feed the ADC. Every 64 ms the firmware measures the pitch with
the YIN algorithm and converts it to an error in cents. It converts the error into a number of encoder counts, drives
the motor until the encoder has counted that far, then listens again. It repeats until two readings agree that the
string is in tune.

More detail: the [`docs/`](docs/) folder is a small website on the firmware architecture, tunable parameters, code,
schematics and background. Open `docs/index.html` in a browser.

## Peripherals

### Components

| Component | Purpose |
|---|---|
| ESP32-S3-DevKitC-1 | Runs the pitch detection, motor control, display and controls, and the USB serial link to the PC |
| Piezo disc (27 mm) | Picks up the string's vibration through the headstock |
| MCP6004 op-amp front end | Centres the piezo signal on 1.65 V (half the ADC range), amplifies it ×1–11 (trim pot) and band-limits it to 34 Hz–1.56 kHz before the ADC |
| Pololu #5200 gearmotor, 380:1, with 12 CPR encoder | Turns the tuning peg. The encoder gives 4550 counts per output turn, so the firmware can stop at an exact position and detect a stall or a wrong-way turn |
| TB6612FNG motor driver | H-bridge between the ESP32-S3 and the motor: direction, speed (PWM) and standby. Both channels are wired in parallel for more current |
| 1.54″ 240×240 LCD (ST7789) | Shows the target note, a colour cents meter (green when in tune) and the tuner state |
| 5-way nav switch | Left / right select the string; push starts tuning, cancels, or clears a fault |
| USB power bank (5 V, 3 A) | Powers the motor only. Everything else runs from the PC's USB |
| 3D-printed handle, peg coupler, Pololu #1996 hub | Hold the motor so its body can't turn, and couple the motor shaft to the tuning peg |
| PC with the viewer (`tools/viewer.html`) | Diagnostics and calibration: live signal, readings, motor control, recording |

### ESP32-S3 features used

| Feature | Used for |
|---|---|
| **Analog input**: ADC1 in continuous (DMA) mode | Samples the front end's output at 8 kHz, 12 bits, for pitch detection |
| **PWM output**: LEDC | 20 kHz PWM to the motor driver's speed input (always 100 %; the 5 V supply is below the motor's 6 V rating) |
| **Digital input**: GPIO | Nav switch (internal pull-ups, active low, debounced in software) |
| **Digital input**: pulse counter (PCNT) | Counts the encoder's two quadrature signals in hardware: position, direction and stall detection |
| **Digital output**: GPIO | Motor direction (IN1 / IN2) and standby, LCD data/command and reset |
| **SPI** | Sends frames to the LCD at 40 MHz using DMA |
| **Serial communication**: USB serial | Streams raw samples, pitch readings and motor results to the viewer and takes its commands (select string, start, jog, calibrate) |
| **Threaded program**: two FreeRTOS tasks | Core 1: audio, pitch detection and motor control. Core 0: display, nav switch and serial commands. They communicate through a queue and a shared status snapshot |
| **Watchdog timer**: task watchdog | Resets the chip if the tuning task stops responding for 1 s. A pull-down on the driver's standby pin keeps the motor off during the reset |

## Circuit diagram

Click a drawing to open it full size. Source files: [`hardware/electrical/`](hardware/electrical/).

**System block diagram.** How every peripheral connects to the ESP32-S3.

![System block diagram](hardware/electrical/block_diagram.svg)

**Analog front end.** Piezo → bias, gain and filter → ADC.

![Analog front end schematic](hardware/electrical/afe_schematic.svg)

**MCU and digital I/O.** Motor driver, gearmotor and encoder, LCD, nav switch and power. Connections are shown by
net name: wires with the same label are connected.

![MCU and digital I/O schematic](hardware/electrical/mcu_schematic.svg)

All grounds are connected. The power bank's negative goes directly to the driver's GND, and one wire joins the
driver's GND to the DevKit's GND. This keeps the motor current out of the front end's ground.

## Issues

Problems found while building it, and how each was fixed:

- **The motor wouldn't turn (STALL on every jog).** The motor supply dropped to about 1.5 V whenever the motor
  started, and the LCD flickered. Cause: a 100 Ω resistor had been placed in series with the motor supply. Removed.
- **Encoder faults.** One encoder channel had a bad connection, so the count only flickered by ±1 while the motor
  ran. That was enough to keep resetting the stall timer. The wiring was fixed, and the firmware now resets the stall
  timer only on real progress. After that, the encoder counted backwards; the A and B inputs were swapped in firmware.
- **The motor body turned instead of the peg.** Holding the motor by its coupler gave the gearbox nothing to push
  against. Fixed with a 3D-printed handle that locks the motor body in a rectangular channel.
- **Periodic noise above the signal gate after adding the LCD.** The 1.65 V bias was a plain 10 kΩ / 10 kΩ divider
  with no capacitor, so noise on the 3.3 V supply went straight into the signal. Fixed in front-end Rev 2:
  100 kΩ / 100 kΩ with a 1 µF capacitor.
- **Pitch glide on hard plucks.** A hard pluck starts noticeably sharp and settles over about half a second. The
  firmware ignores the first 600 ms of each pluck.
- **The LCD and the viewer pause during every motor move.** This is by design: the tuning task is busy driving the
  motor, and audio recorded while the motor runs is thrown away.
- **Still open:**
  - The pitch change per motor count (k) for each string, and the braking distance, are estimates until each string
    is calibrated on the guitar. A string whose real k is more than about 1.7× the configured value overshoots back
    and forth until the 2-turn safety limit stops it.
  - Calibration values are compiled into the firmware, so changing them means reflashing.
  - The serial link is the ESP32-S3's built-in USB serial port, not a separate UART.

## Comparison with similar products

There are few automatic guitar tuners on the market, and they are generally expensive. The best known is the
**Roadie 3**, a handheld robotic tuner. Some guitars instead ship with **robotic tuning machines built into the
headstock**, such as Tronical's systems used on some Gibson models.

This tuner differs in three ways:
- **Cost:** it is built from low-cost lab-kit parts.
- **Sensing:** it reads the string through a piezo disc and its own analog front end rather than a microphone.
- **Openness:** it streams the raw signal, spectrum, pitch readings and motor data to a PC. Every stage can be
  inspected, each string can be calibrated from measured data, and the tuning parameters are documented and tunable.

## Future work

- **Wi-Fi:** a web page that mirrors the LCD and lets the user control the tuner from a phone.
- **Automatic string detection:** the tuner works out which string was plucked, so it doesn't have to be selected.
- **Fully battery powered:** run the ESP32-S3 from the power bank too, keeping the serial link through a data-only
  USB connection.
- **I²C battery monitoring:** an INA219 sensor for a battery gauge and a low-battery cutoff.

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
