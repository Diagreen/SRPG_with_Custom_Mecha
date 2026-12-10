import csv
from itertools import islice
import json
import math
import statistics
import sys
from pathlib import Path

csv.field_size_limit(4 * 1024 * 1024)
root = Path(sys.argv[1])
for run in ("0000A", "2000A", "2000B", "0000B"):
    path = max((root / run / "Saved" / "Profiling" / "CSV").glob("*.csv"), key=lambda p: p.stat().st_mtime)
    with path.open(encoding="utf-8-sig", newline="") as stream:
        rows = list(islice(csv.DictReader(stream), 300, 1800))
    assert len(rows) == 1500, (run, len(rows))
    frames = [float(row["FrameTime"]) for row in rows]
    draw_calls = [float(row["RHI/DrawCalls"]) for row in rows]
    samples = []
    moved = 0
    for row in rows:
        ticks = int(float(row["MechaLogistics/TickCount"] or 0))
        items = int(float(row["MechaLogistics/MovedItems"] or 0))
        assert items == int(run[:4]) * ticks, (run, ticks, items)
        assert ticks in (0, 1), (run, ticks)
        if ticks:
            cost = float(row["MechaLogistics/GameThread/ConveyorStep"])
            samples.append(cost)
            moved += items
    assert len(samples) >= 30, (run, len(samples))

    def stats(values):
        return [round(statistics.mean(values), 3), round(statistics.median(values), 3),
                round(sorted(values)[math.ceil(0.95 * len(values)) - 1], 3)]

    print(json.dumps({"run": run, "frames": len(frames), "ticks": len(samples),
                      "moved": moved, "frame_ms_mean_median_p95": stats(frames),
                      "step_ms_mean_median_p95": stats(samples),
                      "mean_draw_calls": round(statistics.mean(draw_calls), 1)}))
