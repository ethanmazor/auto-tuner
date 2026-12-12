"""Turn a recorded tuning session into suggested values for the estimated parameters.

Record a session in tools/viewer.html (● Record session … ■ Save session), then:
    python tools/session_report.py session_20261208_143000.log [more.log ...]

It reads the device's text records (timestamps in ms, one record per line) and reports:
  - k (cents per encoder count) and the tightening sign per string, from every tuning move (K records)
  - overshoot after braking per direction, from jogs and tuning moves (M records) -> BRAKE_LEAD_COUNTS
  - how long readings take to settle after a move -> SETTLE_MS
  - how long the attack glide of a pluck lasts -> ONSET_SKIP_MS
  - noise floor vs the RMS gate
  - tuning attempts: success rate, time, moves, final error (A records)
Standard library only.
"""

import math
import statistics
import sys
from collections import defaultdict

NOTES = ["E2", "A2", "D3", "G3", "B3", "E4"]
STABLE_CENTS = 1.0     # settled once readings stay within this of their median ...
STABLE_RUN = 4         # ... for this many readings in a row


def pct(values, q):
    v = sorted(values)
    if not v:
        return math.nan
    i = (len(v) - 1) * q
    lo, hi = math.floor(i), math.ceil(i)
    return v[lo] + (v[hi] - v[lo]) * (i - lo)


def fmt(v, digits=1):
    return "-" if v is None or (isinstance(v, float) and math.isnan(v)) else f"{v:.{digits}f}"


def load(paths):
    records = []
    for path in paths:
        offset = records[-1][0] + 10_000 if records else 0.0  # keep files apart in time
        with open(path, encoding="utf-8") as f:
            for line in f:
                if "\t" not in line:
                    continue
                t, text = line.rstrip("\n").split("\t", 1)
                try:
                    records.append((float(t) + offset, text.split()))
                except ValueError:
                    pass
    return records


def settle_time(readings, t0, limit_s=3.0):
    """Seconds from t0 until STABLE_RUN valid readings in a row lie within STABLE_CENTS of their median."""
    vals = [(t, c) for t, valid, c, _ in readings if t > t0 and t - t0 <= limit_s * 1000 and valid]
    for i in range(len(vals) - STABLE_RUN + 1):
        run = [c for _, c in vals[i:i + STABLE_RUN]]
        mid = statistics.median(run)
        if all(abs(c - mid) <= STABLE_CENTS for c in run):
            return (vals[i][0] - t0) / 1000
    return None


def main():
    if len(sys.argv) < 2:
        print(__doc__)
        return 2
    records = load(sys.argv[1:])
    cfg = {"gate": 0.02, "brake_lead": None, "settle_ms": None, "onset_ms": None}
    readings = defaultdict(list)       # note -> [(t, valid, cents, rms)]
    all_rms = []
    k_by_note = defaultdict(list)
    moves = []                         # (t, commanded, moved, ms, result)
    attempts = []

    for t, p in records:
        kind = p[0] if p else ""
        if kind == "C" and len(p) >= 5:
            cfg["gate"] = float(p[2])
            if len(p) >= 8:
                cfg["brake_lead"], cfg["settle_ms"], cfg["onset_ms"] = int(p[5]), int(p[6]), int(p[7])
        elif kind == "P" and len(p) == 8:
            note, valid, cents, rms = p[1], p[2] == "1", float(p[4]), float(p[6])
            readings[note].append((t, valid, cents, rms))
            all_rms.append(rms)
        elif kind == "K" and len(p) == 5 and int(p[2]) != 0:
            k_by_note[p[1]].append((float(p[4]) - float(p[3])) / int(p[2]))
        elif kind == "M" and len(p) >= 5:
            moves.append((t, int(p[1]), int(p[2]), int(p[3]), " ".join(p[4:])))
        elif kind == "A" and len(p) >= 7 and p[2] != "START":
            attempts.append({"note": p[1], "event": p[2], "moves": int(p[3]), "s": int(p[5]) / 1000,
                             "cents": float(p[6]) if p[6] != "nan" else math.nan, "reason": " ".join(p[7:])})

    print(f"{len(records)} records from {len(sys.argv) - 1} file(s)\n")
    suggestions = []

    # ------------------------------------------------------------ k and tightening sign
    print("k (cents per encoder count) from tuning moves")
    print("  string   moves   median k    middle 50 %       sign")
    k_line, sign_line = [], []
    for n in NOTES:
        ks = k_by_note.get(n, [])
        if not ks:
            print(f"  {n:6}   {0:5}          -")
            k_line.append(None); sign_line.append(None)
            continue
        med = statistics.median(ks)
        sign = "+1 ok" if med > 0 else "WRONG: flip TIGHTEN_SIGN"
        print(f"  {n:6}   {len(ks):5}   {med:8.4f}    {pct(ks, .25):.4f}..{pct(ks, .75):.4f}   {sign}")
        k_line.append(abs(med)); sign_line.append(med > 0)
    if any(k is not None for k in k_line):
        print("  (k from the viewer's Calibrate panel is the more direct measurement; these confirm it under real use)")
    print()

    # ------------------------------------------------------------ overshoot
    tuning_moves = [m for m in moves if m[4] == "DONE" and m[1] != 0]
    print("overshoot after braking (moved - commanded, counts) and speed")
    lead = cfg["brake_lead"]
    for label, sel in (("+ direction", lambda m: m[1] > 0), ("- direction", lambda m: m[1] < 0)):
        ms = [m for m in tuning_moves if sel(m)]
        over = [(m[2] - m[1]) * (1 if m[1] > 0 else -1) for m in ms]
        speed = [abs(m[1]) / m[3] * 1000 for m in ms if m[3] > 0]
        print(f"  {label}: {len(ms):3} moves, overshoot median {fmt(pct(over, .5), 0)} "
              f"(10-90 %: {fmt(pct(over, .1), 0)}..{fmt(pct(over, .9), 0)}), speed {fmt(pct(speed, .5), 0)} counts/s")
    all_over = [(m[2] - m[1]) * (1 if m[1] > 0 else -1) for m in tuning_moves]
    if all_over and lead is not None:
        new_lead = max(0, round(lead + statistics.median(all_over)))
        suggestions.append(f"#define BRAKE_LEAD_COUNTS   {new_lead}   // was {lead}; median leftover overshoot "
                           f"{statistics.median(all_over):+.0f} counts over {len(all_over)} moves")
    print()

    # ------------------------------------------------------------ settle after moves
    settles = []
    for t, cmd, moved, ms, result in tuning_moves:
        for n in NOTES:  # the string being read right after the move
            after = [r for r in readings[n] if t < r[0] <= t + 3000]
            if after:
                s = settle_time(readings[n], t)
                if s is not None:
                    settles.append(s)
                break
    print("settle after a move (move result -> readings stable within +/-1 c)")
    if settles:
        p90 = pct(settles, .9)
        print(f"  {len(settles)} moves: median {pct(settles, .5):.2f} s, 90 % within {p90:.2f} s")
        new = int(math.ceil(p90 * 1000 / 50.0) * 50)
        suggestions.append(f"#define SETTLE_MS           {new}   // was {cfg['settle_ms']}; 90 % of moves settled "
                           f"within {p90:.2f} s")
    else:
        print("  no moves followed by a ringing string; jog or tune while the string is still sounding")
    print()

    # ------------------------------------------------------------ pluck attack glide and sustain
    glides, sustains = [], []
    gate = cfg["gate"]
    for n in NOTES:
        rs = readings[n]
        quiet = 2
        for i, (t, valid, cents, rms) in enumerate(rs):
            if rms < gate:
                quiet += 1
                continue
            if quiet >= 2:  # new pluck after a quiet gap
                g = settle_time(rs, t - 1)
                if g is not None:
                    glides.append(g)
                last = t
                for t2, v2, _, r2 in rs[i:]:
                    if r2 < gate:
                        break
                    if v2:
                        last = t2
                sustains.append((last - t) / 1000)
            quiet = 0
    print("pluck attack (pluck -> readings stable within +/-1 c) and usable sustain")
    if glides:
        p90 = pct(glides, .9)
        print(f"  {len(glides)} plucks: glide median {pct(glides, .5):.2f} s, 90 % within {p90:.2f} s; "
              f"sustain median {pct(sustains, .5):.1f} s")
        new = int(math.ceil(p90 * 1000 / 50.0) * 50)
        suggestions.append(f"#define ONSET_SKIP_MS       {new}   // was {cfg['onset_ms']}; 90 % of plucks settled "
                           f"within {p90:.2f} s")
    else:
        print("  no plucks found")
    print()

    # ------------------------------------------------------------ noise floor
    if all_rms:
        floor = pct(all_rms, .1)
        print("noise floor vs gate")
        print(f"  quietest 10 % of windows: rms {floor:.4f}; gate {gate:.4f} "
              f"({20 * math.log10(gate / floor):.0f} dB above)" if floor > 0 else "  no noise data")
        if floor > 0 and gate / floor < 2.5:
            print("  gate is too close to the noise: expect false readings. Raise RMS_GATE "
                  "(check with host_test/build/analyze --sweep).")
        print()

    # ------------------------------------------------------------ attempts
    print("tuning attempts")
    if attempts:
        ok = [a for a in attempts if a["event"] == "IN_TUNE"]
        print(f"  {len(ok)}/{len(attempts)} in tune" +
              (f"; median {pct([a['s'] for a in ok], .5):.1f} s, {pct([a['moves'] for a in ok], .5):.0f} moves, "
               f"final |error| median {pct([abs(a['cents']) for a in ok], .5):.1f} c" if ok else ""))
        by = defaultdict(list)
        for a in attempts:
            by[a["note"]].append(a)
        for n in NOTES:
            if by[n]:
                res = ", ".join(a["reason"] if a["event"] == "FAULT" else a["event"] for a in by[n])
                print(f"  {n}: {res}")
    else:
        print("  none (Push to tune while recording)")
    print()

    # ------------------------------------------------------------ suggestions
    print("suggested changes (main/config.h)")
    if any(k is not None for k in k_line):
        ks = ", ".join(f"{k:.4f}f" if k is not None else "/* keep */" for k in k_line)
        suggestions.insert(0, f"static const float K_CENTS_PER_COUNT[NUM_STRINGS] = {{{ks}}};")
        if any(s is False for s in sign_line):
            suggestions.insert(1, "// TIGHTEN_SIGN: flip the strings marked WRONG above")
    for s in suggestions or ["(not enough data yet)"]:
        print("  " + s)
    return 0


if __name__ == "__main__":
    sys.exit(main())
