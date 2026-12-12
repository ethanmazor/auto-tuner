"""Convert an oscilloscope CSV capture of the analog front end output into a recording
the firmware pipeline can analyze (raw 12-bit ADC codes at 8 kHz, one per line).

Usage:
    python tools/scope_to_recording.py data/hard_pluck_open_low_e.csv E2_scope_hard_pluck

Writes host_test/data/<name>.txt. The name must start with the plucked string (E2_, A2_, ...)
so the host tests and analyze tool know the target. Standard library only.

Input format (Keysight "x-axis,1 / second,Volt" CSV): two header lines, then time,volts rows.
Volts become ADC codes assuming 0 V → 0 and ADC_FULL_SCALE_V → 4095. The real ESP32-S3 ADC
is not perfectly linear, so treat the codes as approximate.
"""

import argparse
import pathlib
import sys

SAMPLE_RATE_HZ = 8000
ADC_FULL_SCALE_V = 3.3
NOTES = ("E2", "A2", "D3", "G3", "B3", "E4")
DATA_DIR = pathlib.Path(__file__).resolve().parent.parent / "host_test" / "data"


def read_scope_csv(path):
    times, volts = [], []
    for line in pathlib.Path(path).read_text().splitlines():
        parts = line.split(",")
        try:
            t, v = float(parts[0]), float(parts[1])
        except (ValueError, IndexError):
            continue  # header lines
        times.append(t)
        volts.append(v)
    return times, volts


def resample(times, values, rate):
    """Linear interpolation onto a uniform grid at `rate` Hz."""
    out = []
    step = 1.0 / rate
    t = times[0]
    i = 0
    while t <= times[-1]:
        while times[i + 1] < t:
            i += 1
        frac = (t - times[i]) / (times[i + 1] - times[i])
        out.append(values[i] + frac * (values[i + 1] - values[i]))
        t += step
    return out


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("csv", help="oscilloscope CSV file")
    parser.add_argument("name", help="output name, e.g. E2_scope_hard_pluck")
    args = parser.parse_args()

    if args.name[:3] not in tuple(n + "_" for n in NOTES):
        print(f"name must start with one of {', '.join(n + '_' for n in NOTES)}")
        return 1

    times, volts = read_scope_csv(args.csv)
    if len(times) < 2:
        print("no data rows found")
        return 1
    scope_rate = (len(times) - 1) / (times[-1] - times[0])

    resampled = resample(times, volts, SAMPLE_RATE_HZ)
    codes = [min(4095, max(0, round(v / ADC_FULL_SCALE_V * 4095))) for v in resampled]

    DATA_DIR.mkdir(parents=True, exist_ok=True)
    out = DATA_DIR / f"{args.name}.txt"
    out.write_text("\n".join(map(str, codes)) + "\n")

    print(f"{len(times)} scope samples at {scope_rate:.0f} Hz, {min(volts):.3f} to {max(volts):.3f} V")
    print(f"-> {len(codes)} samples at {SAMPLE_RATE_HZ} Hz, codes {min(codes)} to {max(codes)} -> {out}")
    if scope_rate < 2 * 1560:  # front end low-pass corner (Rev 2)
        print("warning: scope sample rate is below twice the front-end bandwidth; upper harmonics are aliased")
    return 0


if __name__ == "__main__":
    sys.exit(main())
