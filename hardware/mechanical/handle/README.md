# Motor handle: print and assembly

Holds the Pololu #5200 gearmotor so its body can't turn while the coupler turns a tuning peg.

## Files to print

| File | What it is |
|---|---|
| `motor_handle_fit_test.stl` | Front 20 mm only. Print this first to check the motor fit (~15 min). |
| `motor_handle.stl` | The handle (36 mm across, 90 mm long). |
| `peg_coupler_hub_M3.stl` | The peg coupler (unchanged). |

## Print settings

| Setting | Value |
|---|---|
| Material | PLA or PETG |
| Orientation | As exported: front face (small shaft hole) on the bed, long axis vertical |
| Supports | None |
| Layer height | 0.2 mm |
| Walls / perimeters | 3 |
| Top / bottom layers | 4 |
| Infill | 25 %, gyroid or grid |
| Brim | 5 mm (recommended: the part is tall on a small base) |

## Hardware

| Qty | Part | Required? |
|---|---|---|
| 2 | M3 machine screw, 12 mm | Yes: stops the motor sliding back when you press onto a peg |
| 2 | M1.6 × 4 mm screw | No: extra hold at the front; never longer than 4 mm |

Any M3 length from 8 to 16 mm works: set `stop_screw_length` in `motor_handle.scad` to the length you have and
re-export (shorter screws get a head counterbore so the tips still land in the same place). The M3 screws cut
their own thread in the 2.6 mm holes; no nuts or inserts needed.

## Fit test

1. Slide the motor into the fit-test piece from the open end, gearbox first.
2. It should go in by hand, sit flat against the front wall, and not rotate or rattle.
3. Too tight: set `clearance = 0.3`. Loose: `0.15`. Re-export both STLs (below) and print the handle.

## Assembly

1. Plug the 6-pin cable into the motor's encoder.
2. Push the motor into the back of the handle, gearbox first, connector side toward the wider part of the bore,
   until the gearbox face rests on the front wall.
3. Drive one M3 screw into each side flat. Stop when the head is snug: overtightening strips the plastic.
4. Fit the hub on the shaft about 1.5 mm in front of the handle; tighten its set screw on the shaft's flat.
5. Screw the coupler to the hub with two M3 screws.

## Changing a dimension

Open `motor_handle.scad` in OpenSCAD (Window → Customizer to see the parameters), change a value, then
Design → Render (F6) and File → Export → STL. Command line:

```
openscad -o motor_handle.stl motor_handle.scad
openscad -o motor_handle_fit_test.stl -D fit_test=true motor_handle.scad
```

`assembly.scad` shows the handle with the motor, hub and coupler (preview only, `view = 0 / 1 / 2`).
