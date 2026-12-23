"""Summarize anonymous external-editor measurements. Missing events have no latency."""
import json
import statistics
import sys
from pathlib import Path


def summarize(rows):
    timings = ['captureFileMs', 'stopToWorkerExitMs', 'stopToTextMs',
               'startToTextMs', 'insertToRestoredMs', 'treeIdleMiB',
               'appPeakMiB', 'treePeakMiB', 'workerPeakMiB', 'treeOneSecondAfterWorkerMiB', 'treeEndMiB']
    result = {}
    for app in sorted({r['app'] for r in rows}):
        trials = [r for r in rows if r['app'] == app]
        stats = {}
        for key in timings:
            values = [r[key] for r in trials if r.get(key, -1) >= 0]
            if values:
                stats[key] = dict(n=len(values), median=statistics.median(values),
                                  minimum=min(values), maximum=max(values))
        passed = sum(bool(r.get('played', True) and r['pasteEvents'] == r['textEdits'] == 1 and
                          r['exactWords'] and r['clipboardChanged'] and
                          r['clipboardEqual'] and r['insertToRestoredMs'] >= 0 and
                          not r['focusLost']) for r in trials)
        result[app] = dict(trials=len(trials), passed=passed, metrics=stats)
    return result


if __name__ == '__main__':
    if len(sys.argv) < 2:
        raise SystemExit('Supply one or more editor JSON files')
    rows = [json.loads(Path(p).read_text()) for p in sys.argv[1:]]
    print(json.dumps(dict(summary=summarize(rows), trials=rows), indent=2))
