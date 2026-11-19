#!/usr/bin/env python3
"""
benchmark.py: Measures and compares HOI4 simulation performance over 1 in-game month (or N days).
Works on both the unmodified base game and modified performance builds.

Usage:
  ./benchmark.py --mode baseline   # Run during 1 month of unmodified gameplay
  ./benchmark.py --mode modified   # Run during 1 month of modified gameplay
  ./benchmark.py --compare         # Compare baseline vs modified results
"""

import argparse
import datetime
import json
import os
import re
import subprocess
import sys
import time

DOCS_DIR = os.path.expanduser("~/Documents/Paradox Interactive/Hearts of Iron IV")
GAME_LOG = os.path.join(DOCS_DIR, "logs", "game.log")
RESULTS_DIR = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "benchmark_results")


def find_hoi4_process():
    try:
        out = subprocess.check_output(["pgrep", "-fl", "hoi4"], text=True)
        for line in out.strip().splitlines():
            parts = line.split(maxsplit=1)
            if len(parts) >= 2 and ("hoi4" in parts[1].lower()):
                pid = int(parts[0])
                cmd = parts[1]
                is_mod = "perf" in cmd
                return pid, cmd, is_mod
    except Exception:
        pass
    return None, None, False


def parse_date_from_log():
    if not os.path.exists(GAME_LOG):
        return None
    try:
        with open(GAME_LOG, "rb") as f:
            # Read last 64KB of game.log
            f.seek(0, os.SEEK_END)
            size = f.tell()
            seek_pos = max(0, size - 65536)
            f.seek(seek_pos)
            data = f.read().decode("utf-8", errors="ignore")

        matches = re.findall(r"\[(\d{4}\.\d{2}\.\d{2}\.\d{2})\]", data)
        if matches:
            last = matches[-1]
            p = [int(x) for x in last.split(".")]
            return datetime.datetime(p[0], p[1], p[2], p[3])
    except Exception:
        pass
    return None


def sample_process(pid):
    try:
        out = subprocess.check_output(["ps", "-p", str(pid), "-o", "%cpu,rss"], text=True)
        lines = out.strip().splitlines()
        if len(lines) >= 2:
            parts = lines[1].replace(",", ".").split()
            cpu = float(parts[0])
            rss_mb = float(parts[1]) / 1024.0
            return cpu, rss_mb
    except Exception:
        pass
    return None, None


def run_benchmark(mode, target_days, out_dir):
    os.makedirs(out_dir, exist_ok=True)
    out_file = os.path.join(out_dir, f"{mode}.json")

    print("=" * 70)
    print(f"  HOI4 PERFORMANCE BENCHMARK: [{mode.upper()}]")
    print(f"  Target Simulation: {target_days} in-game days (~1 month)")
    print("=" * 70)

    print("Waiting for HOI4 process to be detected...")
    pid, cmd, is_mod = None, None, False
    while not pid:
        pid, cmd, is_mod = find_hoi4_process()
        if not pid:
            time.sleep(1)

    print(f"Detected HOI4 (PID: {pid})")
    print(f"Executable: {cmd[:80]}...")
    print(f"Binary type: {'[MODIFIED NATIVE BUILD]' if is_mod else '[BASE / UNMODIFIED BUILD]'}")

    print("\nWaiting for savegame to be loaded...")
    last_detected = None
    while True:
        d = parse_date_from_log()
        if d and d.year > 2000:
            last_detected = d
            break
        time.sleep(0.5)

    print(f"Loaded Save Date Detected: {last_detected.strftime('%Y-%m-%d %H:00')}")
    print("\n>>> UNPAUSE the game (recommended: Speed 5) to begin measuring <<<\n")

    # Wait for the clock to ACTUALLY advance beyond the loaded save date
    cur_date = last_detected
    while cur_date <= last_detected:
        time.sleep(0.1)
        d = parse_date_from_log()
        if d and d > last_detected:
            cur_date = d
            break

    print(f"--- SIMULATION STARTED AT {cur_date.strftime('%Y-%m-%d %H:00')} ---")
    benchmark_start_wall = time.time()
    benchmark_start_date = cur_date
    target_hours = target_days * 24

    cpu_samples = []
    rss_samples = []

    last_print = 0
    while True:
        now_wall = time.time()
        elapsed_wall = now_wall - benchmark_start_wall

        # Check process alive
        cpu, rss = sample_process(pid)
        if cpu is not None:
            cpu_samples.append(cpu)
            rss_samples.append(rss)
        else:
            print("\nWARNING: HOI4 process terminated before benchmark completed.")
            break

        # Check in-game date
        d = parse_date_from_log()
        if d:
            cur_date = d

        simulated_hours = (cur_date - benchmark_start_date).total_seconds() / 3600.0
        simulated_days = simulated_hours / 24.0

        if now_wall - last_print >= 1.0 or simulated_hours >= target_hours:
            last_print = now_wall
            pct = min(100.0, (simulated_hours / target_hours) * 100.0)
            bar_len = 25
            filled = int(bar_len * (pct / 100.0))
            bar = "#" * filled + "-" * (bar_len - filled)

            speed = simulated_days / elapsed_wall if elapsed_wall > 0 else 0
            cur_cpu = cpu if cpu is not None else 0

            status_line = (
                f"[{bar}] {pct:5.1f}% | Day {simulated_days:4.1f}/{target_days} | "
                f"Rate: {speed:4.2f} days/s | CPU: {cur_cpu:5.1f}% | Wall: {elapsed_wall:5.1f}s"
            )
            if sys.stdout.isatty():
                sys.stdout.write(f"\r{status_line}")
                sys.stdout.flush()
            else:
                print(status_line, flush=True)

        if simulated_hours >= target_hours:
            break
        time.sleep(0.5)

    total_wall_sec = time.time() - benchmark_start_wall
    total_hours = (cur_date - benchmark_start_date).total_seconds() / 3600.0
    total_days = total_hours / 24.0

    print("\n\n" + "=" * 70)
    print("  BENCHMARK COMPLETE")
    print("=" * 70)

    avg_cpu = sum(cpu_samples) / len(cpu_samples) if cpu_samples else 0
    max_cpu = max(cpu_samples) if cpu_samples else 0
    avg_rss = sum(rss_samples) / len(rss_samples) if rss_samples else 0
    sec_per_day = total_wall_sec / total_days if total_days > 0 else 0
    hours_per_sec = total_hours / total_wall_sec if total_wall_sec > 0 else 0

    result = {
        "mode": mode,
        "date_recorded": datetime.datetime.now().isoformat(),
        "is_mod": is_mod,
        "start_game_date": benchmark_start_date.strftime("%Y-%m-%d %H:00"),
        "end_game_date": cur_date.strftime("%Y-%m-%d %H:00"),
        "simulated_days": round(total_days, 2),
        "total_wall_seconds": round(total_wall_sec, 2),
        "seconds_per_game_day": round(sec_per_day, 3),
        "game_hours_per_second": round(hours_per_sec, 2),
        "avg_cpu_percent": round(avg_cpu, 1),
        "max_cpu_percent": round(max_cpu, 1),
        "avg_memory_mb": round(avg_rss, 1),
    }

    with open(out_file, "w") as f:
        json.dump(result, f, indent=2)

    print(f"Results saved to: {out_file}\n")
    print(f"  * Total Wall-Clock Time:    {total_wall_sec:.2f} seconds")
    print(f"  * Simulation Speed:         {sec_per_day:.3f} sec/day ({hours_per_sec:.2f} hours/sec)")
    print(f"  * Average CPU Usage:        {avg_cpu:.1f}% (Peak: {max_cpu:.1f}%)")
    print(f"  * Average RAM Usage:        {avg_rss:.1f} MB")
    print("=" * 70)

    # If the counterpart exists, auto-compare!
    other_mode = "baseline" if mode == "modified" else "modified"
    other_file = os.path.join(out_dir, f"{other_mode}.json")
    if os.path.exists(other_file):
        print("\nFound existing run for comparison. Comparing now...\n")
        compare_benchmarks(
            baseline_path=os.path.join(out_dir, "baseline.json"),
            modified_path=os.path.join(out_dir, "modified.json")
        )


def compare_benchmarks(baseline_path, modified_path):
    if not os.path.exists(baseline_path):
        print(f"Baseline file missing: {baseline_path}")
        return
    if not os.path.exists(modified_path):
        print(f"Modified file missing: {modified_path}")
        return

    with open(baseline_path) as f:
        base = json.load(f)
    with open(modified_path) as f:
        mod = json.load(f)

    base_time = base["total_wall_seconds"]
    mod_time = mod["total_wall_seconds"]
    speedup = ((base_time - mod_time) / base_time) * 100.0 if base_time > 0 else 0

    base_spd = base["seconds_per_game_day"]
    mod_spd = mod["seconds_per_game_day"]

    base_rate = base["game_hours_per_second"]
    mod_rate = mod["game_hours_per_second"]
    rate_gain = ((mod_rate - base_rate) / base_rate) * 100.0 if base_rate > 0 else 0

    base_cpu = base["avg_cpu_percent"]
    mod_cpu = mod["avg_cpu_percent"]

    print("=" * 78)
    print("                    HOI4 PERFORMANCE COMPARISON REPORT")
    print("=" * 78)
    print(f"{'Metric':<32} | {'Baseline (Unmodified)':<18} | {'Modified (Overhaul)':<18} | {'Delta / Gain':<10}")
    print("-" * 78)
    print(f"{'Simulated In-Game Days':<32} | {base['simulated_days']:<18} | {mod['simulated_days']:<18} | -")
    print(f"{'Total Elapsed Time (seconds)':<32} | {base_time:<18.2f} | {mod_time:<18.2f} | {speedup:+6.1f}%")
    print(f"{'Seconds Per In-Game Day':<32} | {base_spd:<18.3f} | {mod_spd:<18.3f} | {((mod_spd - base_spd)/base_spd)*100:+6.1f}%")
    print(f"{'Simulation Rate (hours/sec)':<32} | {base_rate:<18.2f} | {mod_rate:<18.2f} | {rate_gain:+6.1f}%")
    print(f"{'Average CPU Utilization (%)':<32} | {base_cpu:<18.1f} | {mod_cpu:<18.1f} | {mod_cpu - base_cpu:+6.1f}%")
    print(f"{'Average RAM (MB)':<32} | {base['avg_memory_mb']:<18.1f} | {mod['avg_memory_mb']:<18.1f} | {mod['avg_memory_mb'] - base['avg_memory_mb']:+6.1f} MB")
    print("=" * 78)

    if speedup > 0:
        print(f"\n>>> RESULT: The modified version is {speedup:.1f}% FASTER ({rate_gain:+.1f}% more hours/sec) <<<\n")
    else:
        print(f"\n>>> RESULT: The modified version was {abs(speedup):.1f}% slower. <<<\n")


def main():
    parser = argparse.ArgumentParser(description="Hearts of Iron IV Simulation Performance Benchmark")
    parser.add_argument("--mode", choices=["baseline", "modified"], default=None,
                        help="Benchmark profile: 'baseline' (unmodified game) or 'modified' (overhaul build)")
    parser.add_argument("--days", type=int, default=30,
                        help="Number of in-game days to measure (default: 30 days = 1 month)")
    parser.add_argument("--out-dir", default=RESULTS_DIR,
                        help="Directory to store benchmark JSON outputs")
    parser.add_argument("--compare", action="store_true",
                        help="Directly compare existing baseline and modified results")

    args = parser.parse_args()

    if args.compare:
        compare_benchmarks(
            baseline_path=os.path.join(args.out_dir, "baseline.json"),
            modified_path=os.path.join(args.out_dir, "modified.json")
        )
        return

    mode = args.mode
    if not mode:
        # Auto-detect or ask
        _, _, is_mod = find_hoi4_process()
        mode = "modified" if is_mod else "baseline"
        print(f"Auto-selected mode: [{mode}] based on detected running binary.")

    run_benchmark(mode=mode, target_days=args.days, out_dir=args.out_dir)


if __name__ == "__main__":
    main()
