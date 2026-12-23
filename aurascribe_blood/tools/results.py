"""Render only numeric comparison results. No transcript or application paths."""
import json
import statistics
import sys
from pathlib import Path

report = Path(sys.argv[1])
rows = json.loads(report.read_text())
runs = len([r for r in rows if r["case"] == "idle" and r["app"] == "blood"])
if runs == 0:
    raise SystemExit("Need a full comparison with idle samples.")
pairs = [r["identical"] for r in rows if r["case"].endswith("-parity")]
if len(pairs) != runs * 2:
    raise SystemExit("Incomplete comparison.")

def summary(case, app, field, divisor):
    group = [r[field] / divisor for r in rows if r["case"] == case and r["app"] == app]
    if len(group) != runs:
        raise SystemExit("Missing measurement for " + case)
    return f"{statistics.median(group):.1f} ({min(group):.1f}–{max(group):.1f})"

print("| Measurement | Flutter median (range) | Blood median (range) |")
print("|---|---:|---:|")
for case, title, field, divisor in [
    ("idle", "Idle physical footprint, MiB", "footprint", 2**20),
    ("idle", "Idle process tree RSS, MiB", "treeRSS", 2**20),
    ("moonshine", "Moonshine worker, ms", "ms", 1),
    ("moonshine", "Moonshine peak RSS, MiB", "maxRSS", 2**20),
    ("parakeet_v3", "Parakeet worker, ms", "ms", 1),
    ("parakeet_v3", "Parakeet peak RSS, MiB", "maxRSS", 2**20),
]:
    cells = [summary(case, app, field, divisor) for app in ("flutter", "blood")]
    print("| " + " | ".join([title] + cells) + " |")
print(f"\n{sum(pairs)} of {len(pairs)} transcript pairs matched after trimming whitespace.")
print(f"The project-local report is `.aurascribe/blood/reports/{report.name}`.")
