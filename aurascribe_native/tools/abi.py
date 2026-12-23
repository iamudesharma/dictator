"""Emit the ABI and dispatch surface for the runtime smoke test."""
import re
from pathlib import Path
source = '\n'.join(p.read_text() for p in Path('core').glob('*.blood') if p.is_file())
sels = set(re.findall(r'@objc\("(blood[^"]+)"\)', source))
actions = set(re.findall(r'Kit.invoke\(\w+,ns\("(\w+)"\)\)', source))
for group in re.findall(r'((?:"\w+"\s*\|\s*)*"\w+")\s*=> Kit.invoke\(host,ns\(key\)\)', source):
    actions.update(re.findall(r'"(\w+)"',group))
for sel in sorted(sels | actions):
    print(f'@"{sel}",')
