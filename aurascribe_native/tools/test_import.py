import json
import tempfile
from pathlib import Path
from import_archives import migrate

with tempfile.TemporaryDirectory() as directory:
    root = Path(directory).resolve()
    cap = root/'captures/demo'
    meeting = root/'meetings/demo'
    cap.mkdir(parents=True)
    meeting.mkdir(parents=True)
    (cap/'screenshot.png').write_bytes(b'fixture')
    (cap/'annotation.json').write_text('{"notes":"demo","strokes":[[[0.1,0.25]]]}')
    (meeting/'meeting.json').write_text('{"capture":{"starts":{"system":8}}}')
    (meeting/'notes.md').write_text('test')
    (root/'meetings/link').symlink_to(cap)
    assert migrate(root)['available']==2 and not (root/'native').exists()
    assert migrate(root, True)['copied']==2
    notes = next((root/'native/meetings').glob('*/notes.md'))
    assert json.loads((notes.parent/'tracks.json').read_text())['starts']['system']==8
    assert json.loads(next((root/'native/captures').glob('*.png.json')).read_text())==[[[.1,.75]]]
    notes.write_text('user edit')
    assert migrate(root, True)['skipped']==2
    assert notes.read_text()=='user edit' and (meeting/'notes.md').read_text()=='test'
    print('Synthetic archive import, linked-folder exclusion and preserving edits passed')
