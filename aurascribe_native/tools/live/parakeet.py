"""macOS paired worker comparison. Supply worker paths with the reference first."""
import json
import os
from pathlib import Path
import statistics
import subprocess
import sys
import tempfile
import time

root = Path(__file__).resolve().parents[2]
share = root.parent / '.aurascribe'
model, = (share/'models/gguf/parakeet_v3').glob('*.gguf')
samples = root.parent/'.reference/transcribe.cpp/samples'
corpus = [share/'benchmarks/memory/fixture.wav', root/'build/tune/phrase.wav']
corpus += [samples/f'{name}.wav' for name in
           ['jobs-silence', 'fleurs-en', 'jfk', 'noise', 'multitalker-2spk-mix', 'dots', 'product-names']]


def run(binary, wav, delay):
    with tempfile.TemporaryFile() as out:
        with subprocess.Popen([binary,model,wav,'recording'],stdin=subprocess.PIPE,
                              stdout=out,stderr=subprocess.DEVNULL) as p:
            time.sleep(delay)
            if p.poll() is not None:
                raise RuntimeError(f'{binary} exited before audio was ready')
            t = time.monotonic()
            p.stdin.close()
            while True:
                pid,status,usage = os.wait4(p.pid,os.WNOHANG)
                if pid:
                    p.returncode=os.waitstatus_to_exitcode(status)
                    break
                if time.monotonic()-t > 60:
                    p.kill()
                    raise TimeoutError(binary)
                time.sleep(.002)
            elapsed = round((time.monotonic()-t)*1000)
            if p.returncode:
                raise RuntimeError(f'{binary} exit {p.returncode}')
            out.seek(0)
            return out.read(),elapsed,round(usage.ru_maxrss/1048576,2)


def main():
    workers = [Path(x).resolve() for x in sys.argv[1:]]
    if len(workers)<2 or len(set(x.name for x in workers))!=len(workers):
        raise SystemExit('Supply at least two uniquely named workers')
    phrase = corpus[1]
    if not phrase.is_file():
        phrase.parent.mkdir(parents=True,exist_ok=True)
        with tempfile.TemporaryDirectory() as tmp:
            audio = Path(tmp)/'phrase.aiff'
            subprocess.run(['say','-v','Samantha','-r','160','-o',audio,
                            'The blue bicycle is parked beside the garden gate.'],check=True)
            subprocess.run(['afconvert',audio,phrase,'-f','WAVE','-d','LEI16@16000','-c','1'],check=True)
    rows=[]
    for i,clip in enumerate(corpus[int(os.getenv('OFFSET',0)):int(os.getenv('CLIPS',len(corpus)))]):
        order=workers[i%len(workers):]+workers[:i%len(workers)]
        data={w:run(w,clip,float(os.getenv('LEAD','1'))) for w in order}
        for w in workers:
            text,ms,rss=data[w]
            rows.append(dict(worker=w.name,wav=clip.name,ms=ms,peakMiB=rss,
                             equal=text==data[workers[0]][0],words=len(text.split())))
        print(json.dumps(rows[-len(workers):]),file=sys.stderr,flush=True)
    if not rows:
        raise SystemExit("No clips selected")
    print(json.dumps(rows,indent=2))
    for w in workers:
        group=[r for r in rows if r['worker']==w.name]
        print(w.name,statistics.median(r['ms'] for r in group),statistics.median(r['peakMiB'] for r in group),
              all(r['equal'] for r in group),file=sys.stderr)

    if not all(row['equal'] for row in rows):
        raise SystemExit("Transcript mismatch")
    if any(r['words']==0 and r['wav'] not in ('noise.wav','jobs-silence.wav') for r in rows):
        raise SystemExit("Unexpected empty speech result")

if __name__=='__main__':
    main()
