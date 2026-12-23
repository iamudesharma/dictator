"""Compare load-on-stop and load-during-recording on the same existing WAV."""
import json
import subprocess
import sys
import time
from pathlib import Path

root = Path(__file__).resolve().parents[2]
shared = root.parent / '.aurascribe'
exe = (Path(sys.argv[1]) if len(sys.argv)>1 else root/'build/AuraScribe Native.app') / 'Contents/MacOS/inference'
model, = (shared/'models/gguf/parakeet_v3').glob('*.gguf')
cmd = [exe, model, shared/'benchmarks/memory/fixture.wav']
rows = []
reference = None
for mode in ('late', 'early', 'early', 'late', 'late', 'early'):
    if mode == 'early':
        p = subprocess.Popen(cmd+['recording'], stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL)
        time.sleep(2)
        assert p.poll() is None, 'exited before clip finalized'
        start = time.monotonic()
        try:
            text, _ = p.communicate(timeout=30)
            assert not p.returncode
        finally:
            if p.poll() is None:
                p.kill()
                p.wait()
    else:
        start = time.monotonic()
        text = subprocess.check_output(cmd, stderr=subprocess.DEVNULL, timeout=30)
    elapsed = round(1000*(time.monotonic()-start))
    if reference is None:
        reference = text
    assert text.strip() and text == reference
    rows.append(dict(mode=mode,stopToExitMs=elapsed))
print(json.dumps(rows, indent=2))
