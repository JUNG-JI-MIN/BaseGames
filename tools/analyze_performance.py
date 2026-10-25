"""Summarize BaseGames per-frame CSV logs without external packages or running the game."""

import argparse
import csv
from datetime import datetime
import math
from pathlib import Path
import statistics


def percentile(values, percent):
    ordered = sorted(values)
    position = (len(ordered) - 1) * percent / 100
    lower = int(position)
    upper = min(lower + 1, len(ordered) - 1)
    return ordered[lower] + (ordered[upper] - ordered[lower]) * (position - lower)


def read_session(directory):
    rows = {}
    skipped = 0
    files = sorted(directory.glob("frames-*.csv"))
    if not files:
        raise ValueError(f"No frames-*.csv files in {directory}")
    for filename in files:
        with filename.open(encoding="utf-8-sig", newline="") as source:
            for row in csv.DictReader(source):
                try:
                    values = {key: float(value) for key, value in row.items()}
                    required = (
                        "frame", "interval_ms", "cpu_render_ms", "cpu_update_ms", "swap_ms",
                        "world_draws", "ui_draws", "post_draws", "cache_hits", "cache_misses",
                        "mesh_builds", "disk_loads", "disk_rejects", "atlas_upload_bytes",
                        "instance_upload_bytes", "evictions", "capacity_flushes", "limit_flushes",
                        "triangle_instances", "resident_bytes", "width", "height", "hdr",
                        "scene_sync_ms", "scene_traversal_ms",
                    )
                    if not all(key in values and math.isfinite(values[key]) for key in required):
                        raise ValueError("Incomplete or non-finite row")
                    values["draw_calls"] = sum(values[key] for key in ("world_draws", "ui_draws", "post_draws"))
                    rows[int(values["frame"])] = values
                except (ValueError, TypeError, AttributeError):
                    # A crash or active writer can leave the last row incomplete.
                    skipped += 1
    if not rows:
        raise ValueError(f"No complete profiling rows in {directory}")
    return [rows[key] for key in sorted(rows)], skipped


def metric(rows, key):
    return [row[key] for row in rows]


def summary(rows, warmup):
    samples = [row for row in rows if row["frame"] > warmup and row["interval_ms"] > 0]
    if not samples:
        raise ValueError("No samples remain after the warmup cutoff; record longer or lower --warmup")
    intervals = metric(samples, "interval_ms")
    lookups = sum(row["cache_hits"] + row["cache_misses"] for row in samples)
    result = {
        "Samples": len(samples),
        "FPS (frames / elapsed time)": 1000 * len(samples) / sum(intervals),
        "Frame p50 (ms)": percentile(intervals, 50),
        "Frame p95 (ms)": percentile(intervals, 95),
        "Frame p99 (ms)": percentile(intervals, 99),
        "Frame max (ms)": max(intervals),
        "Drawcalls mean": statistics.fmean(metric(samples, "draw_calls")),
        "Drawcalls max": max(metric(samples, "draw_calls")),
        "World draws mean": statistics.fmean(metric(samples, "world_draws")),
        "UI draws mean": statistics.fmean(metric(samples, "ui_draws")),
        "Post draws mean": statistics.fmean(metric(samples, "post_draws")),
        "CPU render mean (ms)": statistics.fmean(metric(samples, "cpu_render_ms")),
        "CPU render p95 (ms)": percentile(metric(samples, "cpu_render_ms"), 95),
        "CPU update mean (ms)": statistics.fmean(metric(samples, "cpu_update_ms")),
        "Scene sync mean (ms)": statistics.fmean(metric(samples, "scene_sync_ms")),
        "Scene traversal mean (ms)": statistics.fmean(metric(samples, "scene_traversal_ms")),
        "Swap mean (ms)": statistics.fmean(metric(samples, "swap_ms")),
        "Triangle instances mean": statistics.fmean(metric(samples, "triangle_instances")),
        "Instance upload mean (KiB)": statistics.fmean(metric(samples, "instance_upload_bytes")) / 1024,
        "Atlas upload total (KiB)": sum(metric(samples, "atlas_upload_bytes")) / 1024,
        "Mesh builds total": sum(metric(samples, "mesh_builds")),
        "Disk loads total": sum(metric(samples, "disk_loads")),
        "Disk rejects total": sum(metric(samples, "disk_rejects")),
        "Memory evictions total": sum(metric(samples, "evictions")),
        "Capacity flushes total": sum(metric(samples, "capacity_flushes")),
        "Instance-limit flushes total": sum(metric(samples, "limit_flushes")),
        "Resident geometry max (MiB)": max(metric(samples, "resident_bytes")) / 1024**2,
    }
    if lookups:
        result["Memory cache hit rate (%)"] = 100 * sum(metric(samples, "cache_hits")) / lookups
    asset_keys = ("asset_submissions", "animated_asset_submissions", "asset_triangles", "asset_draw_ms")
    if all(all(key in row and math.isfinite(row[key]) for key in asset_keys) for row in samples):
        result["Asset submissions mean"] = statistics.fmean(metric(samples, "asset_submissions"))
        result["Animated asset submissions mean"] = statistics.fmean(metric(samples, "animated_asset_submissions"))
        result["Asset triangles mean"] = statistics.fmean(metric(samples, "asset_triangles"))
        result["Asset draw CPU mean (ms)"] = statistics.fmean(metric(samples, "asset_draw_ms"))
        result["Asset draw CPU p95 (ms)"] = percentile(metric(samples, "asset_draw_ms"), 95)
    return samples, result


def describe(directory, rows, samples, skipped, warmup):
    lines = [f"## {directory.name}", "", f"- Source: `{directory.resolve()}`",
             f"- Retained frames: {int(rows[0]['frame'])}–{int(rows[-1]['frame'])}; warmup cutoff: frame {warmup}.",
             f"- Incomplete rows skipped: {skipped}."]
    settings = sorted({(int(row["width"]), int(row["height"]), int(row["hdr"])) for row in samples})
    lines.append(f"- Viewport/HDR combinations: {settings}.")
    if len(settings) > 1:
        lines.append("- WARNING: viewport/HDR changed during this capture; aggregate values mix conditions.")
    if rows[0]["frame"] > 1:
        lines.append("- Earlier rows were rotated out; startup and whole-session totals are incomplete.")
    lines.extend(["", "### Startup / warmup", ""])
    cold = [row for row in rows if row["frame"] <= warmup]
    if cold:
        lines.append(f"Retained warmup frames: {len(cold)}; mesh builds: {sum(metric(cold, 'mesh_builds')):.0f}; "
                     f"disk loads: {sum(metric(cold, 'disk_loads')):.0f}; "
                     f"CPU render max: {max(metric(cold, 'cpu_render_ms')):.3f} ms.")
    else:
        lines.append("No retained warmup rows.")
    lines.extend(["", "### Slowest retained frames after warmup", "",
                  "| Frame | Interval ms | CPU render ms | Swap ms | Drawcalls | Builds | Disk loads | Evictions |",
                  "|---:|---:|---:|---:|---:|---:|---:|---:|"])
    for row in sorted(samples, key=lambda value: value["interval_ms"], reverse=True)[:10]:
        lines.append(f"| {row['frame']:.0f} | {row['interval_ms']:.3f} | {row['cpu_render_ms']:.3f} | "
                     f"{row['swap_ms']:.3f} | {row['draw_calls']:.0f} | {row['mesh_builds']:.0f} | "
                     f"{row['disk_loads']:.0f} | {row['evictions']:.0f} |")
    lines.extend(["", "### Interpretation", ""])
    builds = sum(metric(samples, "mesh_builds"))
    lines.append(f"- Mesh builders ran {builds:.0f} times after warmup. Movement/new content may explain misses; "
                 "use mesh_build keys and frame numbers in events-*.log to distinguish repeated regeneration.")
    if sum(metric(samples, "capacity_flushes")):
        lines.append("- Atlas capacity forced batch splits. Inspect resident bytes, device atlas size and eviction keys.")
    if sum(metric(samples, "limit_flushes")):
        lines.append("- Instance limits forced batch splits. Inspect triangle count before increasing batch size.")
    if sum(metric(samples, "disk_rejects")):
        lines.append("- Invalid cache files were rejected and rebuilt; inspect mesh_reject events.")
    lines.append("- Frame intervals include scheduling, update, swap and logging overhead. CPU render and swap "
                 "are wall-clock measurements; GPU execution time is not measured.")
    lines.append("- The 16 ms application timer can keep FPS near 60 after drawcalls fall. FPS alone does not "
                 "prove or disprove a rendering improvement.")
    return lines


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("sessions", type=Path, nargs="+", help="One or more Diagnostics session directories")
    parser.add_argument("--warmup", type=int, default=120, help="Exclude frame IDs up to this value (default: 120)")
    parser.add_argument("--output", type=Path, help="Write a Markdown report; otherwise print it")
    args = parser.parse_args()
    if args.warmup < 0:
        parser.error("--warmup must be non-negative")
    captures = []
    try:
        for directory in args.sessions:
            rows, skipped = read_session(directory)
            samples, stats = summary(rows, args.warmup)
            captures.append((directory, rows, samples, skipped, stats))
    except (OSError, ValueError) as error:
        parser.error(str(error))
    lines = ["# BaseGames measured performance report", "",
             f"Generated: {datetime.now().astimezone().isoformat(timespec='seconds')}", "",
             "Values below are computed from supplied runtime CSV files. This tool does not run the game.", "",
             "Compare captures only with matching seed, build configuration, viewport, zoom, HDR and gameplay.", "",
             "| Metric | " + " | ".join(item[0].name for item in captures) + " |",
             "|---|" + "---:|" * len(captures)]
    for key in captures[0][4]:
        lines.append(f"| {key} | " + " | ".join(f"{item[4][key]:.3f}" if key in item[4] else "N/A"
                                                  for item in captures) + " |")
    if len(captures) >= 2:
        baseline = captures[0][4]["Drawcalls mean"]
        if baseline:
            lines.extend(["", "Drawcall changes relative to the first capture (not FPS speedups):"])
            for item in captures[1:]:
                reduction = 100 * (1 - item[4]["Drawcalls mean"] / baseline)
                lines.append(f"- {item[0].name}: {reduction:.2f}% fewer drawcalls.")
    for directory, rows, samples, skipped, _ in captures:
        lines.extend([""] + describe(directory, rows, samples, skipped, args.warmup))
    report = "\n".join(lines) + "\n"
    if args.output:
        args.output.parent.mkdir(parents=True, exist_ok=True)
        args.output.write_text(report, encoding="utf-8")
        print(args.output.resolve())
    else:
        print(report)


if __name__ == "__main__":
    main()
