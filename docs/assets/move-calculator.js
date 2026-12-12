// Interactive version of the move rule on the Architecture page. Same rule and constants as the firmware
// (see the Code page, "How far to turn"); if those change, change them here too.

const IN_TUNE = 5;          // ± cents
const SHARP_AIM = -15;      // cents
const DAMPING = 0.75;
const MIN_MOVE = 30;        // counts
const MAX_MOVE = 1140;      // counts (¼ turn)
const FAULT_SHARP = 150;    // cents
const ATTEMPT_MAX = 9100;   // counts (2 turns)
const DIRECTION_MIN = 0.2;  // fraction of the predicted change
const COUNTS_PER_TURN = 4550;

const STRINGS = [
  { name: "E2 (low E)", f: 82.41, sign: +1 },
  { name: "A2", f: 110.0, sign: +1 },
  { name: "D3", f: 146.83, sign: +1 },
  { name: "G3", f: 196.0, sign: -1 },
  { name: "B3", f: 246.94, sign: -1 },
  { name: "E4 (high E)", f: 329.63, sign: -1 },
];

// The firmware rounds half away from zero.
const roundAway = (x) => Math.sign(x) * Math.floor(Math.abs(x) + 0.5);

// Returns every intermediate value so the page can show the working.
function moveSize(cents, k) {
  const s = { cents, inTune: Math.abs(cents) <= IN_TUNE };
  if (s.inTune) return { ...s, counts: 0 };
  s.aim = cents > 0 ? SHARP_AIM : 0;
  s.distance = s.aim - cents;
  s.raw = s.distance / k;
  s.damped = roundAway(DAMPING * s.raw);
  let n = s.damped;
  s.guard = n > 0 && cents >= -IN_TUNE;
  if (s.guard) return { ...s, counts: 0 };
  if (n > 0 && n < MIN_MOVE) n = MIN_MOVE;
  else if (n < 0 && n > -MIN_MOVE) n = -MIN_MOVE;
  n = Math.max(-MAX_MOVE, Math.min(MAX_MOVE, n));
  s.clamped = n !== s.damped;
  return { ...s, counts: n };
}

// Idealised attempt: readings are exact and the motor lands exactly on the commanded count.
function simulate(start, kConfig, kReal) {
  const path = [start];
  let c = start, total = 0, moves = 0;
  for (;;) {
    if (c > FAULT_SHARP) return { path, moves, end: "TOO SHARP" };
    if (Math.abs(c) <= IN_TUNE) return { path, moves, end: "IN TUNE" };
    const n = moveSize(c, kConfig).counts;
    if (n === 0) return { path, moves, end: "IN TUNE" };
    if (total + Math.abs(n) > ATTEMPT_MAX) return { path, moves, end: "TURN LIMIT" };
    const before = c;
    c = c + n * kReal;
    total += Math.abs(n);
    moves++;
    path.push(c);
    if (moves === 1) {
      const predicted = n * kConfig, observed = c - before;
      if ((predicted > 0) !== (observed > 0) || Math.abs(observed) < DIRECTION_MIN * Math.abs(predicted)) {
        return { path, moves, end: "DIRECTION" };
      }
    }
  }
}

const $ = (id) => document.getElementById(id);
const fmt = (x, d = 1) => (x > 0 ? "+" : x < 0 ? "−" : "") + Math.abs(x).toFixed(d);

function render() {
  const str = STRINGS[+$("mc-string").value];
  const cents = +$("mc-cents").value;
  const k = Math.max(0.001, +$("mc-k").value);
  const ratio = +$("mc-ratio").value;
  $("mc-cents-out").textContent = fmt(cents) + " c";
  $("mc-ratio-out").textContent = "× " + ratio.toFixed(2);
  const measured = str.f * Math.pow(2, cents / 1200);
  $("mc-freq").textContent = `target ${str.f.toFixed(2)} Hz · this reading is ${measured.toFixed(2)} Hz`;

  const s = moveSize(cents, k);
  const rows = [];
  const row = (step, what, value) => rows.push(`<tr><td>${step}</td><td>${what}</td><td class="val">${value}</td></tr>`);
  row(1, `In tune? (within ±${IN_TUNE} c)`, s.inTune ? "yes → stop" : "no");
  if (!s.inTune) {
    row(2, "Aim", `${fmt(s.aim, 0)} c (${cents > 0 ? "sharp: aim below the note" : "flat: aim at the note"})`);
    row(3, "Distance = aim − reading", `${fmt(s.distance)} c`);
    row(4, "Raw counts = distance ÷ k", `${fmt(s.raw, 1)}`);
    row(5, "× damping 0.75, rounded", `${fmt(s.damped, 0)}`);
    row(6, "String guard (tighten only when flat)", s.guard ? "blocked → no move" : "ok");
    row(7, "Limits 30 … 1140 counts", s.clamped ? `clamped to ${fmt(s.counts, 0)}` : "within limits");
    const motor = s.counts * str.sign;
    row(8, `Direction (this string: ${str.sign > 0 ? "+" : "−"} = tighten)`, `motor ${fmt(motor, 0)} counts`);
  }
  $("mc-steps").innerHTML = rows.join("");

  if (s.counts === 0) {
    $("mc-result").innerHTML = s.inTune ? "<b>In tune</b>: no move." : "No move.";
  } else {
    const deg = (Math.abs(s.counts) / COUNTS_PER_TURN) * 360;
    const expected = cents + s.counts * k;
    $("mc-result").innerHTML =
      `<b>${s.counts > 0 ? "Tighten" : "Loosen"} ${Math.abs(s.counts)} counts</b> ` +
      `(${deg.toFixed(1)}° of the tuner key) → expected reading <b>${fmt(expected)} c</b> if k is right.`;
  }

  const sim = simulate(cents, k, k * ratio);
  const shown = sim.path.slice(0, 14);
  const parts = shown.map((c, i) => {
    const last = i === sim.path.length - 1;
    const cls = last ? (sim.end === "IN TUNE" ? "r ok" : "r bad") : "r";
    return `<span class="${cls}">${fmt(c)}</span>`;
  });
  if (sim.path.length > shown.length) parts.push(`<span class="r">… ${sim.path.length - shown.length} more</span>`);
  $("mc-sim").innerHTML = parts.join('<span class="arrow">→</span>');
  const verdict = sim.end === "IN TUNE"
    ? `In tune after <b>${sim.moves}</b> move${sim.moves === 1 ? "" : "s"}.`
    : `Stops with <b>${sim.end}</b> after ${sim.moves} moves.`;
  $("mc-sim-verdict").innerHTML = verdict;
}

export function initMoveCalculator() {
  const sel = $("mc-string");
  if (!sel) return;
  STRINGS.forEach((s, i) => sel.add(new Option(s.name, i)));
  for (const id of ["mc-string", "mc-cents", "mc-k", "mc-ratio"]) $(id).addEventListener("input", render);
  render();
}

initMoveCalculator();
