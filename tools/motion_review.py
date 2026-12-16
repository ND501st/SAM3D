"""Create a file:// review. All data is local to this gallery."""
from pathlib import Path
import json
root=Path(__file__).resolve().parents[1]
d=root/'out/Fleet/Motion'
items=json.loads((d/'verified.json').read_text(encoding='utf8'))
assert len(items)==70 and sum(r['wheels'] for r in items)==620
s=(root/'tools/fleet_motion.html').read_text(encoding='utf8')
(d/'index.html').write_text(s.replace('__FLEET__',json.dumps(items).replace('</','<\\/')),encoding='utf8')
print('Prepared motion gallery for',len(items),'models')
