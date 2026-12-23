"""Stage the local dictation edition. Never edit shared catalogs or weights."""
import json,sys
from pathlib import Path
out=Path(sys.argv[1])
weights=json.loads(Path('weights.json').read_text())
models=json.loads(Path('models.json').read_text())
for key in ('grammar','gemma','nemotron'):
    weights.pop(key,None)
models=[m for m in models if not m['id'].startswith(('nemotron','gemma'))]
for name,items in [('models',models),('weights',weights)]:
    (out/(name+'.json')).write_text(json.dumps(items,indent=2)+'\n')
