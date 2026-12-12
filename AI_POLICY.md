# AI use policy

This project was built with substantial help from generative AI. This file states what was AI-generated and what was
not, so readers, graders and contributors can judge the work accordingly.

## Tool

- **Claude Opus 5.5** (Anthropic), used through **Claude Code**, an AI coding assistant that reads and writes files in
  the project and runs commands (builds, tests, scripts) when the author asks it to.

## What was AI-generated

Unless listed under "Not AI-generated" below, the files in this repository were written by the AI at the author's
request, and then revised over many rounds of the author's feedback and bench testing. This includes:

| Area | Files |
|---|---|
| Firmware | `main/` (all `.c` / `.h`), `CMakeLists.txt` files, `sdkconfig.defaults` |
| Signal processing and tuning logic | `components/tuner_core/` (YIN pitch detection, analysis window, move calculation) |
| Host tests and analysis tool | `host_test/*.c`, `host_test/*.h`, `host_test/CMakeLists.txt` |
| PC tools | `tools/viewer.html`, `tools/session_report.py`, `tools/scope_to_recording.py`, `tools/make_fonts.py`, `tools/build_docs.py` |
| Generated data | `main/fonts.c` (produced by `tools/make_fonts.py` from DejaVu Sans Bold) |
| Documentation website | `docs/` (text, diagrams, interactive calculator, styles) |
| Project report | `README.md`: drafted by the AI from the author's requests and the project proposal (peripherals, issues, comparison, future work, citations), then edited by the author |
| Electrical drawings | `hardware/electrical/*.svg` (block diagram, analog front-end and MCU schematics, drawn by an AI-written script from the author's circuit) |
| Mechanical design | `hardware/mechanical/handle/*.scad` and the STL and PNG files rendered from them, including `preview/motor_handle_half.stl` |

The AI also proposed many of the technical choices: the firmware architecture, the pitch-detection method, the
tuning algorithm and its parameters, and the safety checks. It also made the simulations quoted in the docs.

## Not AI-generated

- **Requirements and decisions.** The project idea, the requirements, and the final say on every design choice.
  The AI asked questions and made recommendations; the author chose.
- **Hardware.** Selecting parts, building and wiring the circuit, building the analog front end, and assembling
  the motor, handle and coupler.
- **Measurements and testing.** All recordings in `data/` and `host_test/data/`, oscilloscope captures, flashing
  the firmware, and testing it on the guitar and on the bench. Hardware faults found during testing (for example
  in the motor supply and encoder wiring) were diagnosed by the author with the AI's help.
- **Development environment.** `.devcontainer/` and `.vscode/` come from the ESP-IDF project template. The KiCad
  project in `hardware/mechanical/tuner/` was created by the author.

## Third-party content

- `hardware/mechanical/handle/preview/pololu_5200_motor.stl` and `pololu_1996_hub.stl` are converted from
  Pololu's published CAD models of the gearmotor and shaft hub. `peg_coupler_hub_M3.stl` is the coupler part
  the author uses.
- `main/fonts.c` contains glyphs rendered from the DejaVu Sans Bold font (Bitstream Vera / DejaVu license).
- The documentation website loads Mermaid and highlight.js from public CDNs.

## Review and responsibility

The author reviewed the AI's output and tested the firmware on the actual hardware. The author is responsible for
the project as submitted. AI output can contain mistakes. The physics estimates and simulated results in the
documentation are labelled as such and should be checked against measurements.

Commits that include AI-written changes carry a `Co-Authored-By: Claude` trailer.
