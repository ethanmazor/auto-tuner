# ECE 4180 Final Project - Automatic Guitar Tuner

This device allows a user to automatically tune a guitar. To use the tuner you hold it on the tuning peg, choose the string with the nav
switch, press the nav switch center and pluck. The device measures the pitch from the string's vibration using the piezo disc, and then turns the peg with a
motor until the string is in tune.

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

**System block diagram**

![System block diagram](hardware/electrical/block_diagram.svg)

**Analog front end**

![Analog front end schematic](hardware/electrical/afe_schematic.svg)

**MCU and digital I/O**

![MCU and digital I/O schematic](hardware/electrical/mcu_schematic.svg)

## Issues

Problems found while building it, and how each was fixed:

- **The motor wouldn't turn.** The motor power supply rail dropped to about 1.5 V whenever the motor
  was driven causing it to not turn. The cause was a 100 Ω resistor that had been placed in series with the dc power supply which caused a large DC voltage drop (V=IR) on the power rail due to the high current being pulled by the motor.
- **The motor body turned instead of the peg.** Holding the motor by its coupler gave the gearbox nothing to push
  against. Fixed with a 3D-printed handle that locks the motor body in a rectangular channel.
- **Periodic noise above the signal gate after adding the LCD.** The 1.65 V bias was created using just a 10 kΩ / 10 kΩ voltage divider
  with no decoupling capacitor, so noise on the 3.3 V supply coupled into the op-amp output. This was fixed by using a
  100 kΩ / 100 kΩ with a 1 µF capacitor.
- **Pitch glide on hard plucks.** A hard pluck starts noticeably sharp and settles over about half a second. The
  firmware ignores the first 600 ms of each pluck.
  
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

- **Automatic string detection:** the tuner works out which string was plucked, so it doesn't have to be selected.
- **Fully battery powered:** run the ESP32-S3 from the power bank too, keeping the serial link through a data-only
  USB connection.
- **I²C battery monitoring:** an INA219 sensor for a battery gauge and a low-battery cutoff.
- **Alternate tunings:** drop D, DADGAD, open G, half-step down and other tunings besides standard EADGBE, chosen
  on the device.
- **Machine learning:** ML-based pitch detection, and a motor controller that learns from each tuning attempt how
  far to drive the motor for a given pitch error, instead of relying on hand-calibrated values for each string.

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

## Citations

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
