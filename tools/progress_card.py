#!/usr/bin/env python3
"""Draw the progress picture of the README and refresh the numbers in its text.

Run after a full build, from the root of the repository:

    python tools/progress_card.py

Reads build/GUNE5D/report.json. Writes .github/assets/progress.svg and the part
of README.md between the two "progress" comments.
"""

import json
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
REPORT = ROOT / "build/GUNE5D/report.json"
CARD = ROOT / ".github/assets/progress.svg"
README = ROOT / "README.md"
BEGIN, END = "<!-- progress:begin -->", "<!-- progress:end -->"

# The same report for commit 4fdf0492, where this fork started (December 28, 2026).
START = {"functions": 2681, "files": 213, "code": 63.760464, "linked": 30.81103, "data": 10.930203}

AREAS = {
    "anim": "Animation", "audio": "Audio", "boss": "Bosses", "crt": "C runtime",
    "enemy": "Enemies", "g3d": "3D graphics", "game": "Core game", "mb": "Drawing (mb)",
    "movie": "Movies", "pb": "Drawing (pb)", "ps2": "PS2 layer", "sfx": "Effects",
    "shop": "Shop", "sound": "Sound", "sys": "System", "ui": "Menus", "world": "World",
}

BG, EDGE, TRACK = "#121715", "#33413a", "#2a3430"
OLD, NEW, AREA = "#1f8a53", "#62e39a", "#b98f3f"
INK, SOFT, GOLD = "#f0eee6", "#aab8b0", "#d3ad62"


def text(x, y, value, size=15, fill=INK, anchor="start", weight=400):
    return (f'<text x="{x}" y="{y}" font-size="{size}" fill="{fill}" '
            f'text-anchor="{anchor}" font-weight="{weight}">{value}</text>')


def bar(x, y, width, height, share, start=None, color=OLD):
    """A bar for `share` (0 to 1). With `start`, the part gained since then is brighter."""
    out = [f'<rect x="{x}" y="{y}" width="{width}" height="{height}" rx="4" fill="{TRACK}"/>']
    first = share if start is None else min(start, share)
    out.append(f'<rect x="{x}" y="{y}" width="{width * first:.1f}" height="{height}" rx="4" fill="{color}"/>')
    if share > first:
        left = x + width * first + 2
        out.append(f'<rect x="{left:.1f}" y="{y}" width="{max(width * (share - first) - 2, 2):.1f}" '
                   f'height="{height}" rx="4" fill="{NEW}"/>')
    return "".join(out)


def read_areas(report):
    areas = {key: [0, 0] for key in AREAS}
    for unit in report["units"]:
        parts = unit["name"].split("/")
        if parts[:2] == ["main", "game"]:
            count = areas.setdefault(parts[2], [0, 0])
            count[0] += unit["measures"].get("matched_functions", 0)
            count[1] += unit["measures"].get("total_functions", 0)
    return {key: count for key, count in areas.items() if count[1]}


def draw(total, areas):
    done, every = total["matched_functions"], total["total_functions"]
    rows = (len(areas) + 1) // 2
    height = 378 + rows * 30
    label = f"{done:,} of {every:,} functions match the original game"
    out = [f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 960 {height}" width="960" height="{height}" '
           f'role="img" aria-label="{label}" font-family="Segoe UI,Helvetica,Arial,sans-serif">',
           f'<rect x="1" y="1" width="958" height="{height - 2}" rx="12" fill="{BG}" stroke="{EDGE}"/>',
           text(40, 82, f"{done:,}", 60, INK, weight=700),
           text(215, 60, f"of {every:,} functions match the original game exactly", 20),
           text(215, 84, f"{every - done:,} are left. {done - START['functions']:,} were added since this fork started.",
                16, SOFT)]

    meters = [
        ("Functions", done / every, START["functions"] / every),
        ("Code, by size", total["matched_code_percent"] / 100, START["code"] / 100),
        ("Code in finished files", total["complete_code_percent"] / 100, START["linked"] / 100),
        ("Data", total["matched_data_percent"] / 100, START["data"] / 100),
    ]
    y = 124
    for name, share, start in meters:
        out += [text(40, y + 14, name), bar(225, y, 600, 18, share, start),
                text(920, y + 15, f"{share * 100:.1f}%", 17, anchor="end", weight=600)]
        y += 38
    out += [f'<rect x="225" y="{y}" width="12" height="12" rx="3" fill="{OLD}"/>',
            text(244, y + 11, "when this fork started, December 28, 2026", 13, SOFT),
            f'<rect x="525" y="{y}" width="12" height="12" rx="3" fill="{NEW}"/>',
            text(544, y + 11, "added since then", 13, SOFT)]

    y += 52
    out += [f'<path d="M40 {y - 20}H920" stroke="{EDGE}"/>',
            text(40, y + 12, "The game\u2019s own code, part by part", 18, GOLD, weight=600),
            text(920, y + 12, "functions that match / all functions", 13, SOFT, "end")]
    y += 38
    ordered = sorted(areas.items(), key=lambda item: (-item[1][0] / item[1][1], item[0]))
    for index, (key, (matched, count)) in enumerate(ordered):
        x = 40 + 460 * (index // rows)
        top = y + 30 * (index % rows)
        out += [text(x, top + 12, AREAS.get(key, key), 14), bar(x + 115, top, 220, 14, matched / count, color=AREA),
                text(x + 420, top + 12, f"{matched} / {count}", 14, anchor="end")]
    return "\n".join(out + ["</svg>", ""])


def describe(total):
    done, every = total["matched_functions"], total["total_functions"]
    rows = [
        ("Functions that match exactly", f"{START['functions']:,} of {every:,}", f"**{done:,} of {every:,}**"),
        ("Matching code, by size", f"{START['code']:.1f}%", f"**{total['matched_code_percent']:.1f}%**"),
        ("Finished files, built from C/C++", f"{START['files']} of {total['total_units']}",
         f"**{total['complete_units']} of {total['total_units']}**"),
        ("Code in finished files", f"{START['linked']:.1f}%", f"**{total['complete_code_percent']:.1f}%**"),
        ("Matching data", f"{START['data']:.1f}%", f"**{total['matched_data_percent']:.1f}%**"),
    ]
    lines = [f'<img src=".github/assets/progress.svg" width="100%" '
             f'alt="Progress: {done:,} of {every:,} functions match the original game. '
             f'The numbers are in the table below.">', "",
             "| | Start of this fork | Now |", "| --- | ---: | ---: |"]
    return "\n".join(lines + [f"| {a} | {b} | {c} |" for a, b, c in rows])


def main():
    report = json.loads(REPORT.read_text(encoding="utf-8"))
    total = report["measures"]
    CARD.parent.mkdir(parents=True, exist_ok=True)
    CARD.write_text(draw(total, read_areas(report)), encoding="utf-8", newline="\n")

    readme = README.read_text(encoding="utf-8")
    before, rest = readme.split(BEGIN)
    after = rest.split(END)[1]
    README.write_text(f"{before}{BEGIN}\n{describe(total)}\n{END}{after}", encoding="utf-8", newline="\n")
    print(f"{total['matched_functions']} of {total['total_functions']} functions")


if __name__ == "__main__":
    main()
