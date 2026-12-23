"""Run from blood_lab, never close pre-existing app instances or save transcripts."""
import hashlib,json,os,subprocess as sp,sys,time,tempfile
from pathlib import Path
sys.dont_write_bytecode=True
root=Path.cwd().parent
sys.path.insert(0,str(root/'tool'))
from measure_memory import sample
f=root/'build/macos/Build/Products/Release/AuraScribe.app/Contents'
b=root/'aurascribe_blood/build/AuraScribe Blood.app/Contents'
lab=Path.cwd()/'build'
models=root/'.aurascribe/models'
wav=root/'.aurascribe/benchmarks/memory/fixture.wav'
moon=models/'moonshine_tiny_int8'
pk=models/'gguf/parakeet_v3/parakeet-tdt-0.6b-v3-Q8_0.gguf'
tiny=root/'.aurascribe/blood/models/whisper/ggml-tiny.en.bin'
apps={'flutter':[f/'MacOS/AuraScribe'],'hybrid':[b/'MacOS/AuraBlood','--measure'],'lab':[lab/'AuraLab.app/Contents/MacOS/AuraLab','idle']}
engines={'moonshine':'sherpa','parakeet':'inference','whisper':'whisper'}
dest=lab/('report-'+str(time.time_ns())+'.json')
print(dest,flush=True)
data={'hashes':{},'runs':[]}
for file in [wav,pk,tiny,*sorted(moon.glob('*.onnx')),moon/'tokens.txt',f/'Resources/aurascribe-transcribe',b/'MacOS/transcribe']:
    with file.open('rb') as src: data['hashes'][str(file.relative_to(root))]=hashlib.file_digest(src,'sha256').hexdigest()
def save(**row):
    data['runs'].append(row)
    dest.write_text(json.dumps(data,indent=2))
    print(row,flush=True)
def idle(name):
    p=sp.Popen(apps[name],stdout=sp.DEVNULL,stderr=sp.DEVNULL)
    try:
        time.sleep(8)
        if p.poll() is not None: raise RuntimeError(name+' exited early')
        s=sample(p.pid)
        save(case='idle',name=name,iteration=i,foot=s['physicalFootprintBytes'],rss=s['treeRssBytes'],children=len(s['childrenRssBytes']))
    finally:
        if p.poll() is None:
            p.terminate()
            try: p.wait(5)
            except sp.TimeoutExpired: p.kill(); p.wait()
def worker(kind,name):
    env=os.environ.copy()
    env.pop("DYLD_LIBRARY_PATH",None)
    with tempfile.TemporaryDirectory(dir=lab) as tmp:
        out=Path(tmp)/'output.txt'
        if name=='lab':
            exe=engines[kind]
            args=[lab/exe]
        elif kind=='moonshine':
            args=[f/'Resources/aurascribe-moonshine',f/'Frameworks',moon,wav] if name=='flutter' else [b/'MacOS/recognize','moonshine',moon,wav]
        else:
            args=[f/'Resources/aurascribe-transcribe' if name=='flutter' else b/'MacOS/transcribe','-m',pk,'-q','--threads','2','--backend','cpu','-l','en','--n-ctx','2048','-o',out,wav]
        t=time.perf_counter()
        p=sp.run(['/usr/bin/time','-l',*args],env=env,text=True,capture_output=True,timeout=180,check=True)
        ms=round(1000*(time.perf_counter()-t))
        rss=next(int(x.split()[0]) for x in p.stderr.splitlines() if 'maximum resident set size' in x)
        text=(out.read_text() if out.exists() else json.loads(p.stdout)['text'] if name=='flutter' else p.stdout).strip()
        if not text: raise RuntimeError('empty transcript')
        save(case=kind,name=name,iteration=i,ms=ms,rss=rss,chars=len(text))
        return text
for i in range(3):
    order=list(apps)[i:]+list(apps)[:i]
    if '--workers' not in sys.argv:
        for name in order: idle(name)
    for kind in ('moonshine','parakeet'):
        texts=[worker(kind,name) for name in order]
        save(case=kind+'-parity',iteration=i,exact=len(set(texts))==1)
for kind,exe in engines.items():
    p=sp.run(['bash','run.sh',exe,'warm'],capture_output=True,text=True,check=True,timeout=180)
    stages=[x.split() for x in p.stderr.splitlines() if x.startswith('sample ')]
    assert [x[1] for x in stages]==list('0122234')
    save(case='warm',name=kind,durations=[float(x[2]) for x in stages],foot=[int(x[3]) for x in stages],repeat=len(p.stdout.splitlines())==3 and len(set(x.strip() for x in p.stdout.splitlines()))==1)
