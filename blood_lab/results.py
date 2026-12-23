"""Validate a full compare.py record before printing Markdown tables."""
from pathlib import Path
from statistics import median
import json,sys
data=json.loads(Path(sys.argv[1]).read_text())
rows=data['runs']
assert len(rows)==36 and len(data['hashes'])==10
def select(case):
    return [r for r in rows if r['case']==case]
def group(case,name):
    rows=[r for r in select(case) if r['name']==name]
    assert sorted(x['iteration'] for x in rows)==[0,1,2]
    return rows
def summary(case,name,metric):
    a=[r[metric]/(1 if metric=='ms' else 2**20) for r in group(case,name)]
    return f'{median(a):.1f} ({min(a):.1f}–{max(a):.1f})'
assert all(r['children']==0 for r in select('idle'))
print('| Measurement | Flutter | Blood + Swift | Swift-free lab |\n|---|---:|---:|---:|')
for case,metric,title in [('idle','foot','Idle physical footprint, MiB'),('idle','rss','Idle tree RSS, MiB'),('moonshine','ms','Moonshine cold, ms'),('moonshine','rss','Moonshine peak RSS, MiB'),('parakeet','ms','Parakeet cold, ms'),('parakeet','rss','Parakeet peak RSS, MiB')]:
    print('|',title,'|',' | '.join(summary(case,n,metric) for n in ('flutter','hybrid','lab')),'|')
pairs=select('moonshine-parity')+select('parakeet-parity')
assert len(pairs)==6 and all(x['exact'] for x in pairs)
print('\nAll six three-way transcript comparisons matched after trimming outer whitespace.')
print('\n| Engine | Setup ms | Three decodes ms | Baseline MiB | After third MiB | 1 s after free MiB |\n|---|---:|---:|---:|---:|---:|')
assert len(select('warm'))==3
for r in select('warm'):
    d=r['durations']
    f=r['foot']
    assert len(d)==len(f)==7 and r['repeat']
    print('|',r['name'],'|',round(d[1],1),'|',', '.join(str(round(x,1)) for x in d[2:5]),'|',' | '.join(f'{f[j]/2**20:.1f}' for j in (0,4,6)),'|')
