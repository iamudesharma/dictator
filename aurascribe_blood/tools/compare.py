"""Alternating release measurements. No simulated shortcuts, network or microphone."""
import argparse, json, pathlib, statistics, subprocess as sp, sys, time, uuid
from pathlib import Path
base = Path(__file__).resolve().parents[1]
project = base.parent
sys.dont_write_bytecode = True
sys.path.insert(0,str(project/'tool'))
from measure_memory import sample
shared = project/'.aurascribe'
old = project/'build/macos/Build/Products/Release/AuraScribe.app/Contents'
new = base/'build/AuraScribe Blood.app/Contents'
apps = {'flutter':old/'MacOS/AuraScribe','blood':new/'MacOS/AuraBlood'}
audio = shared/'benchmarks/memory/fixture.wav'
model = shared/'models/moonshine_tiny_int8'
gguf = next((shared/'models/gguf/parakeet_v3').glob('*.gguf'))
out = shared/'blood/reports'
out.mkdir(exist_ok=True,parents=True)
report = out/f'compare-{time.time_ns()}.json'
rows = []
def record(**data):
    rows.append(data)
    report.write_text(json.dumps(rows,indent=2))
    print(json.dumps(data),flush=True)

def idle(name, i, settle):
    proc = sp.Popen([apps[name]] + (["--measure"] if name == "blood" else []),stdout=sp.DEVNULL,stderr=sp.DEVNULL)
    try:
        time.sleep(settle)
        if proc.poll() is not None: raise RuntimeError(f'{name} exited early')
        s = sample(proc.pid)
        record(case='idle',app=name,run=i,settle=settle,footprint=s.get('physicalFootprintBytes'),
               treeRSS=s['treeRssBytes'],children=len(s['childrenRssBytes']))
    finally:
        proc.terminate()
        try: proc.wait(5)
        except sp.TimeoutExpired: proc.kill(); proc.wait()

def worker(name, kind, i):
    dest = shared/'blood/tmp'/f'{uuid.uuid4()}.txt'
    if kind == 'moonshine':
        args = ([old/'Resources/aurascribe-moonshine',old/'Frameworks',model,audio] if name=='flutter' else
                [new/'MacOS/recognize','moonshine',model,audio])
    else:
        exe = old/'Resources/aurascribe-transcribe' if name=='flutter' else new/'MacOS/transcribe'
        args = [exe,'-m',gguf,'-q','--threads','2','--backend','cpu','-l','en','--n-ctx','2048','-o',dest,audio]
    try:
        t = time.perf_counter()
        proc = sp.run(['/usr/bin/time','-l',*args],capture_output=True,timeout=300,check=True,text=True)
        ms = (time.perf_counter()-t)*1000
        peak = next(int(x.split()[0]) for x in proc.stderr.splitlines() if 'maximum resident set size' in x)
        text = (dest.read_text() if kind!='moonshine' else
                json.loads(proc.stdout)['text'] if name=='flutter' else proc.stdout).strip()
        if not text: raise RuntimeError('No transcript')
        record(case=kind,app=name,run=i,ms=round(ms),maxRSS=peak,chars=len(text))
        return text
    finally:
        if dest.exists(): dest.unlink()

parser = argparse.ArgumentParser()
parser.add_argument('--runs',type=int,default=3)
parser.add_argument('--settle',type=float,default=8)
parser.add_argument('--only',choices=['idle','workers','all'],default='all')
args = parser.parse_args()
if args.only != 'workers':
    for path in apps.values():
        if sp.run(['pgrep','-x',path.name],capture_output=True).returncode != 1:
            sys.exit('Close both menu apps before idle sampling.')
print(report,flush=True)
for i in range(1,args.runs+1):
    order = list(apps) if i%2 else list(reversed(apps))
    if args.only != 'workers':
        for name in order: idle(name,i,args.settle)
    if args.only != 'idle':
        for kind in ['moonshine','parakeet_v3']:
            results = [worker(name,kind,i) for name in order]
            record(case=kind+'-parity',run=i,identical=results[0]==results[1])
            result = sp.check_output([apps['blood'],'--benchmark',kind,audio],text=True,timeout=300)
            record(case=kind+'-cli',app='blood',run=i,**json.loads(result))
for case in sorted(set(row['case'] for row in rows)):
    for name in apps:
        group = [row for row in rows if row['case']==case and row.get('app')==name]
        if group: print(case,name,{k:statistics.median(r[k] for r in group) for k in
                 ['footprint','treeRSS','ms','maxRSS','seconds'] if all(r.get(k)!=None for r in group)})
