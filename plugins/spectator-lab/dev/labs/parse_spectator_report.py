#!/usr/bin/env python3
"""Parse modkit.log, game.log, and error.log from a spectator-lab run into Markdown."""
import argparse
import collections
import os
import re


def read_lines(path):
    if not os.path.exists(path):
        return []
    with open(path, "r", errors="replace") as f:
        return [ln.rstrip("\n") for ln in f]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--run-dir", required=True)
    ap.add_argument("--restarts", type=int, default=0)
    ap.add_argument("--new-crashes", type=int, default=0)
    ap.add_argument("--wall-secs", type=int, default=0)
    ap.add_argument("--out", required=True)
    args = ap.parse_args()

    modkit = read_lines(os.path.join(args.run_dir, "modkit.log"))
    gamelog = read_lines(os.path.join(args.run_dir, "game.log"))
    errlog = read_lines(os.path.join(args.run_dir, "error.log"))

    p60_lines = [l for l in modkit if "P60" in l]
    p80_perf = [l for l in modkit if "P80 [perf] AI Hourly:" in l]
    p80_save = [l for l in modkit if "P80 [autosave]" in l]
    p17_combat = [l for l in modkit if "P17 " in l]
    p53_raids = [l for l in modkit if "P53 " in l]
    p61_awacs = [l for l in modkit if "P61 " in l]
    plugins_active = [l for l in modkit if re.search(r"plugin .*: (ACTIVE|inactive)", l)]

    milestones = [l for l in gamelog if "TW2030_" in l or "TW2030 " in l]
    ten_y_rows = [l for l in gamelog if "TW2030_10Y:" in l]
    dbg_snaps = [l for l in gamelog if "TW2030_DBG_SNAP:" in l]

    tw_errors = [l for l in errlog if "tw2030" in l.lower() or "total_war" in l.lower()]
    unique_errs = collections.Counter()
    for l in errlog:
        norm = re.sub(r"line: \d+", "line: N", l)
        norm = re.sub(r"\[[0-9:]{8}\]", "", norm).strip()
        if norm:
            unique_errs[norm] += 1

    out = []
    out.append("# Spectator Lab Run Report")
    out.append("")
    out.append("## Summary")
    out.append(f"- Wall duration: `{args.wall_secs}s`")
    out.append(f"- Restarts: `{args.restarts}` | New crash folders: `{args.new_crashes}`")
    out.append(f"- `modkit.log` lines: `{len(modkit)}` | `game.log` lines: `{len(gamelog)}` | `error.log` lines: `{len(errlog)}`")
    out.append(f"- TW2030-specific `error.log` lines: `{len(tw_errors)}`")
    out.append("")

    if plugins_active:
        out.append("## Plugin Status (from last `modkit.log`)")
        for l in plugins_active[-20:]:
            out.append(f"- `{l}`")
        out.append("")

    out.append("## Engine Safeguards & Native Telemetry")
    out.append(f"- `P60` (crash-watch) events: `{len(p60_lines)}`")
    for l in p60_lines[:15]:
        out.append(f"  - `{l}`")
    out.append(f"- `P17` (naval/missile combat) events: `{len(p17_combat)}`")
    out.append(f"- `P53` (missile raid) events: `{len(p53_raids)}`")
    out.append(f"- `P61` (AWACS) events: `{len(p61_awacs)}`")
    out.append(f"- `P80` autosave lines: `{len(p80_save)}` (last: `{p80_save[-1] if p80_save else 'none'}`)")
    if p80_perf:
        out.append(f"- `P80` AI Hourly latest: `{p80_perf[-1]}`")
    out.append("")

    if milestones:
        out.append("## TW2030 Milestones & Events (sample up to 40)")
        for l in milestones[:40]:
            if "TW2030_10Y:" not in l and "TW2030_DBG_SNAP:" not in l:
                out.append(f"- `{l}`")
        out.append("")

    if ten_y_rows:
        out.append("## TW2030_10Y Telemetry Rows")
        for l in ten_y_rows:
            out.append(f"- `{l}`")
        out.append("")

    if dbg_snaps:
        out.append("## TW2030_DBG_SNAP Snapshots")
        for l in dbg_snaps:
            out.append(f"- `{l}`")
        out.append("")

    out.append("## `TW2030` Errors in `error.log`")
    if not tw_errors:
        out.append("- None (0 TW2030 errors).")
    else:
        for l in tw_errors[:30]:
            out.append(f"- `{l}`")
    out.append("")

    out.append("## Top 15 Unique `error.log` Patterns (all mods)")
    for pat, cnt in unique_errs.most_common(15):
        out.append(f"- ({cnt}x) `{pat}`")
    out.append("")

    with open(args.out, "w") as f:
        f.write("\n".join(out) + "\n")


if __name__ == "__main__":
    main()
