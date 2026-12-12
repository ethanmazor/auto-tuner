"""Refresh the code snippets in docs/code.html from the source files.

Each snippet in the page is marked like this:

    <!-- snippet file="main/motor.c" start="^move_result_t motor_move" end="^}" -->
    ...generated, replaced on every run...
    <!-- /snippet -->

start / end are regular expressions matched against whole lines. The snippet runs from the first line
matching `start` to the first line at or after it matching `end` (or the nth one with nth="2").
Optional: lang="ini" for the highlighting language (default c).

It also copies the drawings in hardware/electrical/*.svg to docs/assets/hardware/, because GitHub Pages
only serves the docs/ folder.

Run from anywhere:  python tools/build_docs.py      (add --check to only report what is out of date)
"""

import html
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
PAGE = ROOT / "docs" / "code.html"
DRAWINGS = ROOT / "hardware" / "electrical"
DRAWINGS_OUT = ROOT / "docs" / "assets" / "hardware"

MARKER = re.compile(r'(<!-- snippet (?P<attrs>[^>]*?)-->)(?P<body>.*?)(<!-- /snippet -->)', re.S)
ATTR = re.compile(r'(\w+)="([^"]*)"')


def extract(attrs):
    path = ROOT / attrs["file"]
    lines = path.read_text(encoding="utf-8").splitlines()
    start_re = re.compile(attrs["start"])
    end_re = re.compile(attrs.get("end", "^}"))
    nth = int(attrs.get("nth", "1"))

    first = next((i for i, line in enumerate(lines) if start_re.search(line)), None)
    if first is None:
        raise SystemExit(f"{attrs['file']}: no line matches start={attrs['start']!r}")
    last, seen = None, 0
    for i in range(first, len(lines)):
        if end_re.search(lines[i]):
            seen += 1
            if seen == nth:
                last = i
                break
    if last is None:
        raise SystemExit(f"{attrs['file']}: no line matches end={attrs.get('end')!r} after line {first + 1}")
    return first + 1, last + 1, "\n".join(lines[first:last + 1])


def render(attrs):
    first, last, text = extract(attrs)
    lang = attrs.get("lang", "c")
    span = f"line {first}" if first == last else f"lines {first}–{last}"
    return (f'\n<figure class="code"><figcaption><b>{attrs["file"]}</b> · {span}</figcaption>'
            f'<pre><code class="language-{lang}">{html.escape(text, quote=False)}</code></pre></figure>\n')


def sync_drawings(check):
    """Copy the schematic SVGs into the site. Returns how many were missing or different."""
    stale = 0
    for src in sorted(DRAWINGS.glob("*.svg")):
        dst = DRAWINGS_OUT / src.name
        if not dst.exists() or dst.read_bytes() != src.read_bytes():
            stale += 1
            if not check:
                DRAWINGS_OUT.mkdir(parents=True, exist_ok=True)
                dst.write_bytes(src.read_bytes())
    return stale


def main():
    check = "--check" in sys.argv
    drawings = sync_drawings(check)
    page = PAGE.read_text(encoding="utf-8")
    stale = 0

    def replace(m):
        nonlocal stale
        attrs = dict(ATTR.findall(m.group("attrs")))
        body = render(attrs)
        if body != m.group("body"):
            stale += 1
        return m.group(1) + body + m.group(4)

    new = MARKER.sub(replace, page)
    count = len(MARKER.findall(page))
    if check:
        print(f"{count} snippets, {stale} out of date; {drawings} drawings out of date")
        sys.exit(1 if stale or drawings else 0)
    PAGE.write_text(new, encoding="utf-8", newline="\n")
    print(f"{count} snippets, {stale} updated; {drawings} drawings copied")


if __name__ == "__main__":
    main()
