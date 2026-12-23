"""Play a fixture into the real streaming worker. Never open a microphone."""
from pathlib import Path
import subprocess
import tempfile
import time

root = Path(__file__).resolve().parents[2]
data = root / ".aurascribe"
worker = root / "aurascribe_blood/build/AuraScribe Blood.app/Contents/MacOS/recognize"
audio = data / "benchmarks/memory/fixture.wav"
model = data / "models/moonshine_tiny_int8"
expected = subprocess.check_output([worker, "moonshine", model, audio])
with tempfile.TemporaryDirectory(dir=data / "blood/tmp") as folder:
    wav = Path(folder) / "live.wav"
    preview = Path(str(wav) + ".live")
    content = audio.read_bytes()
    wav.write_bytes(content[:100000])
    with subprocess.Popen([worker, "moonlive", model, wav], stdout=subprocess.PIPE) as proc:
        try:
            for _ in range(100):
                if preview.exists() and preview.stat().st_size:
                    break
                time.sleep(.1)
            else:
                raise RuntimeError("No partial transcript before the stop marker")
            with wav.open("ab") as output:
                output.write(content[100000:])
            Path(str(wav) + ".done").touch()
            actual = proc.communicate(timeout=30)[0]
            assert proc.returncode == 0 and expected == actual
            print("Moonshine preview before stop and exact final transcript OK")
        finally:
            if proc.poll() is None:
                proc.terminate()
