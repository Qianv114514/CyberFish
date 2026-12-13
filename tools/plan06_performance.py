"""Run Plan06's fixed Windows scene, then summarize complete start-to-start frames."""
import argparse
import csv
import math
import statistics
import subprocess
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "artifacts/plan06_20261202/performance"
EXE = ROOT / "build/plan06/desktop_sim/CyberFish.exe"
CASES = {
    "A": ("low", 32, 32, 0),
    "B": ("medium", 32, 32, 0),
    "C": ("high", 32, 32, 0),
    "D": ("high", 32, 32, 400),
    "E": ("high", 32, 48, 400),
    "F": ("high", 32, 32, 200),
}
LIMITS = (8.33, 16.67, 33.3, 100)


def record(label, repetition, tracing):
    quality, cols, rows, particles = CASES[label]
    prefix = "trace" if tracing else "frame-times"
    output = OUT / "raw" / f"{prefix}-{label}-{repetition}.csv"
    if output.exists():
        raise FileExistsError(output)
    command = [str(EXE), "--" + prefix, str(output), "2", "15", quality,
               str(cols), str(rows), str(particles)]
    print(subprocess.list2cmdline(command), flush=True)
    subprocess.run(command, cwd=ROOT, check=True, timeout=90)


def quantile(ordered, p):
    return ordered[math.ceil(p * len(ordered)) - 1]


def write_table(path, columns, rows):
    with path.open("w", newline="", encoding="utf-8") as dst:
        writer = csv.DictWriter(dst, fieldnames=columns)
        writer.writeheader()
        writer.writerows(rows)


def summarize():
    summaries, outliers = [], []
    for source in sorted((OUT / "raw").glob("*.csv")):
        mode, case, repeat = source.stem.rsplit("-", 2)
        quality, width, height, particles = CASES[case]
        with source.open(newline="") as stream:
            data = list(csv.DictReader(stream))
        if not data or any(int(row["input"]) for row in data):
            raise ValueError(f"Missing data or interactive input in {source}")
        for period in ("startup", "steady"):
            group = [row for row in data if row["period"] == period]
            values = sorted(float(row["frame_ms"]) for row in group)
            elapsed = sum(values)
            if period == "steady" and elapsed < 14500:
                raise ValueError(f"Incomplete steady-state sample in {source}")
            mean = statistics.mean(values)
            stats = dict(run=source.stem, mode=mode, case=case, repeat=repeat,
                         quality=quality, flow_grid="32x32", pic_grid=f"{width}x{height}" if particles else "off",
                         pic_particles=particles, period=period, frames=len(values),
                         startup_ms=data[0]["entry_to_loop_ms"], fps=round(1000 / mean, 3),
                         mean_ms=round(mean, 5), median_ms=round(statistics.median(values), 5),
                         p95_ms=quantile(values,.95), p99_ms=quantile(values,.99),
                         p999_ms=quantile(values,.999), max_ms=max(values),
                         peak_sampled_mib=round(max(int(row["working_set_bytes"]) for row in group)/2**20, 3))
            stats.update({f"over_{v}_ms": sum(t > v for t in values) for v in LIMITS})
            summaries.append(stats)
        for row in data:
            if float(row["frame_ms"]) > LIMITS[0]:
                outliers.append(dict(run=source.stem, **row))
    write_table(OUT/"summary.csv", summaries[0].keys(), summaries)
    write_table(OUT/"outlier_frames.csv", ["run", *data[0]], outliers)
    return summaries


def gate(rows):
    steady = [r for r in rows if r["period"] == "steady" and r["case"] == "C"
              and int(r["repeat"]) <= 3]
    pairs = {mode: [r for r in steady if r["mode"] == mode] for mode in ("trace","frame-times")}
    assert all(len(group) == 3 for group in pairs.values())
    ratios = {}
    for metric in ("mean_ms","p95_ms"):
        base, traced = (statistics.median(r[metric] for r in pairs[m])
                        for m in ("frame-times","trace"))
        ratios[metric] = 100 * (traced / base - 1)
        print(f"Median of three runs, {metric}: off={base:.5f} on={traced:.5f} change={ratios[metric]:+.2f}%")
    if max(ratios.values()) > 5:
        raise RuntimeError("Tracing overhead gate: median mean or p95 increased by more than 5%")


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("action", choices=["pilot", "matrix", "summarize"])
    action = parser.parse_args().action
    if action == "pilot":
        for i in range(1, 4):
            for trace in ((False, True) if i % 2 else (True, False)):
                record("C", i, trace)
        gate(summarize())
    elif action == "matrix":
        gate(summarize())
        for i in range(1, 6):
            order = "BCDFEA" if i % 2 else "AEFDCB"
            for case in order:
                if case == "C" and i <= 3:
                    continue
                record(case, i, True)
        summarize()
    else:
        summarize()
