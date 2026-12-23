"""Measure the UI test and live children. Poll only this process tree, never collect text."""
from pathlib import Path
import subprocess as sp
import json, time, threading, os
app = Path('build/AuraScribe Native.app/Contents/MacOS/AuraNative')
def sample(parent):
    values = sp.check_output(['ps','-axo','pid=,ppid=,rss='],text=True)
    rows = [tuple(map(int,line.split())) for line in values.splitlines()]
    parents = {parent}
    while True:
        children = {pid for pid,ppid,_ in rows if ppid in parents}
        if children <= parents:break
        parents.update(children)
    return sum(rss for pid,_,rss in rows if pid in parents)/1024
data = {}
with sp.Popen([app,'--test'],stdout=sp.PIPE,text=True) as p:
    samples=[]
    def poll():
        while p.poll() is None:
            samples.append((time.monotonic(),sample(p.pid)))
            time.sleep(.05)
    thread = threading.Thread(target=poll)
    thread.start()
    start=None
    for line in p.stdout:
        print(line,end='',flush=True)
        if line.startswith('Live prefix'):
            start=time.monotonic()
        elif ' editor ' in line and start:
            end=time.monotonic()
            window=[size for stamp,size in samples if start <= stamp <= end]
            data[line.split()[0]]=dict(approxMs=round(1000*(end-start)),samples=len(window),
                sampledTreePeakMiB=round(max(window,default=0),1))
            start=end
    thread.join()
    assert p.wait()==0 and len(data)==3 and all(x['samples'] for x in data.values())
print(data)
(Path(os.environ.get('AURA_EVIDENCE','.'))/'practice.json').write_text(json.dumps(data,indent=2)+'\n')
