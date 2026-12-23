"""Sample concurrent app and worker RSS without reading arguments, audio or text."""
import argparse
import json
from pathlib import Path
import subprocess
import time


def sample(pid):
    data = subprocess.check_output(["ps", "-axo", "pid=,ppid=,rss="], text=True)
    rows = {}
    for line in data.splitlines():
        child, parent, kib = map(int, line.split())
        rows[child] = parent, kib * 1024
    if pid not in rows:
        return None
    family = {pid}
    while True:
        more = {c for c, (parent, _) in rows.items() if parent in family} - family
        if not more:
            break
        family.update(more)
    return dict(root=rows[pid][1], tree=sum(rows[p][1] for p in family),
                children=len(family) - 1)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("app", choices=["blood", "flutter", "practice"])
    parser.add_argument("--seconds", type=float, default=30)
    parser.add_argument("--interval", type=float, default=0.1)
    args = parser.parse_args()
    if not 0.05 <= args.interval <= args.seconds:
        parser.error("Use an interval of at least 0.05 seconds and no longer than the run")
    base = Path(__file__).resolve().parents[1]
    reports = base.parent / ".aurascribe/blood/reports"
    reports.mkdir(parents=True, exist_ok=True)
    name = "AuraScribe" if args.app == "flutter" else "AuraBlood"
    matches = subprocess.run(["pgrep", "-x", name], capture_output=True, text=True)
    if matches.returncode not in (0, 1):
        raise SystemExit("Cannot list app processes")
    pids = matches.stdout.split()
    test = None
    if args.app == "practice":
        if pids:
            raise SystemExit("Close the running Blood app before the private practice test")
        test = subprocess.Popen([base / "build/AuraScribe Blood.app/Contents/MacOS/AuraBlood",
                                 "--practice-test"])
        pid = test.pid
    else:
        if len(pids) != 1:
            raise SystemExit(f"Start exactly one {name} process")
        pid = int(pids[0])
    start = time.monotonic()
    samples = []
    try:
        while time.monotonic() - start < args.seconds:
            if test and test.poll() is not None:
                break
            reading = sample(pid)
            if reading is None:
                break
            samples.append(dict(seconds=round(time.monotonic() - start, 3), **reading))
            time.sleep(args.interval)
        if test and test.wait(timeout=2):
            raise SystemExit("Practice test failed")
    finally:
        if test and test.poll() is None:
            test.terminate()
            test.wait()
    if not samples:
        raise SystemExit("Process exited before first sample")
    path = reports / f"profile-{args.app}-{time.time_ns()}.json"
    path.write_text(json.dumps(samples, indent=2))
    peak = max(samples, key=lambda s: s["tree"])
    print(f'{len(samples)} samples. Peak sampled tree RSS {peak["tree"]/2**20:.1f} MiB, '
          f'app {peak["root"]/2**20:.1f} MiB at that instant, {peak["children"]} children.')
    print(path)


if __name__ == "__main__":
    main()
