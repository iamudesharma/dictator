"""Pace the fixed fixture in 100 ms blocks. Only save timings and equality."""
from pathlib import Path
import tempfile, subprocess, time, wave, json, os
root = Path.cwd().parent / '.aurascribe'
bin_dir = Path('build/AuraScribe Native.app/Contents/MacOS').absolute()
fixture = root/'benchmarks/memory/fixture.wav'
model = root/'models/moonshine_tiny_int8'
para = next((root/'models/gguf/parakeet_v3').glob('*.gguf'))
def now():
    return time.monotonic()
def launch(args):
    return subprocess.Popen([bin_dir/args[0],*args[1:]], stdout=subprocess.PIPE,stderr=subprocess.DEVNULL)
def decode(args):
    child=launch(args)
    try:
        text=child.communicate(timeout=60)[0].strip()
        assert child.returncode==0
        return text
    finally:
        if child.poll() is None: child.kill();child.wait()
def run(tmp):
    path=tmp/'clip.wav'
    with wave.open(str(fixture),'rb') as f:
        assert (f.getframerate(),f.getnchannels(),f.getsampwidth())==(16000,1,2)
        frames=f.readframes(f.getnframes())
    reference=decode(['sherpa',model,fixture])
    assert reference
    with path.open('wb') as dest:
        header=fixture.read_bytes().split(frames,1)[0]
        assert len(header)<4096
        dest.write(header); dest.flush()
        worker=launch(['recognize','moonlive',model,path])
        start=now(); first=None
        try:
            partial=Path(str(path)+'.live')
            for i in range(0,len(frames),3200):
                dest.write(frames[i:i+3200]);dest.flush()
                time.sleep(max(0,start+min(i+3200,len(frames))/32000-now()))
                if first is None and partial.exists() and partial.stat().st_size: first=round((now()-start)*1000)
            end=now()
            Path(str(path)+'.done').touch()
            text=worker.communicate(timeout=30)[0].strip()
            final=round((now()-end)*1000)
            assert first and worker.returncode==0 and text==reference
        finally:
            if worker.poll() is None:worker.kill();worker.wait()
    assert decode(['inference',para,fixture,'cancel'])==b''
    Path(str(path)+".done").unlink()
    worker=launch(['recognize','moonlive',model,path])
    time.sleep(.15)
    assert worker.poll() is None
    when=now();worker.terminate();worker.wait(timeout=5)
    assert worker.returncode<0
    return dict(firstObservedPartialMs=first,stopToFinalMs=final,exact=True,callbackCancelled=True,terminateMs=round(1000*(now()-when),1))
with tempfile.TemporaryDirectory(dir=root/'native-tests') as tmp:
    result=run(Path(tmp))
    print(result)
    (Path(os.environ.get('AURA_EVIDENCE','.'))/'stream.json').write_text(json.dumps(result,indent=2)+'\n')
