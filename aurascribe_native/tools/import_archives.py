"""Optional, offline Flutter archive importer. Never change a source or overwrite an edit."""
import argparse
import json
import math
import os
from pathlib import Path
import shutil
import tempfile
import uuid


def regular(path):
    return path.is_file() and not path.is_symlink()


def valid_number(value):
    return type(value) in (int, float) and math.isfinite(value)


def document(path):
    if not regular(path):
        raise ValueError("missing or linked metadata")
    data = json.loads(path.read_text())
    if not isinstance(data, dict):
        raise ValueError("invalid metadata")
    return data


def meeting(src, stage):
    meta = document(src / 'meeting.json')
    if meta.get('state') in ('starting', 'recording'):
        raise ValueError('unfinished meeting')
    starts = meta.get('capture', {}).get('starts', {})
    if not isinstance(starts, dict) or not all(valid_number(v) for v in starts.values()):
        raise ValueError('invalid track times')
    names = ['microphone.wav', 'system.wav', 'notes.md', 'transcript.md',
             'transcript.json', 'transcript.partial.json']
    found = [name for name in names if regular(src / name)]
    if not found:
        raise ValueError('empty meeting')
    for name in found:
        shutil.copyfile(src / name, stage / ('segments.json' if name == 'transcript.json' else name))
    (stage / 'tracks.json').write_text(json.dumps(dict(title=str(meta.get('title', '')), starts=starts)))


def capture(src, stage, ident):
    original = src / 'screenshot.png'
    if not regular(original):
        raise ValueError('no original')
    data = document(src / 'annotation.json') if (src / 'annotation.json').exists() else {}
    notes = data.get('notes', '')
    if not isinstance(notes, str):
        raise ValueError('invalid notes')
    strokes = []
    for stroke in data.get('strokes', []):
        line = []
        for x, y in stroke:
            if not all(valid_number(n) and 0 <= n <= 1 for n in (x, y)):
                raise ValueError('bad coordinates')
            line.append([x, 1-y])
        strokes.append(line)
    prefix = ident + '.png'
    (stage / (prefix+'.md')).write_text(notes)
    (stage / (prefix+'.json')).write_text(json.dumps(strokes))
    if regular(src / 'annotated.png'):
        shutil.copyfile(src / 'annotated.png', stage / (prefix+'.marked.png'))
    shutil.copyfile(original, stage / prefix)


def migrate(base, apply=False):
    if base.resolve() != base.absolute():
        raise ValueError('linked root')
    counts = dict(available=0, copied=0, skipped=0, failed=0)
    for kind in ('captures', 'meetings'):
        source = base / kind
        dest = base / 'native' / kind
        if not source.exists():
            continue
        if source.is_symlink() or dest.absolute() != dest.resolve():
            raise ValueError('linked archive directory')
        for folder in source.iterdir():
            if folder.is_symlink() or not folder.is_dir():
                continue
            ident = str(uuid.uuid5(uuid.NAMESPACE_URL, 'aurascribe/' + kind + '/' + folder.name)).upper()
            if (dest / ident).exists() or any(dest.glob(ident+'.png*')):
                counts['skipped'] += 1
                continue
            counts['available'] += 1
            if not apply:
                continue
            dest.mkdir(parents=True, exist_ok=True, mode=0o700)
            try:
                with tempfile.TemporaryDirectory(dir=dest) as work:
                    stage = Path(work)
                    if kind == 'meetings':
                        meeting(folder, stage)
                        stage.rename(dest / ident)
                    else:
                        capture(folder, stage, ident)
                        created = []
                        try:
                            for f in sorted(stage.iterdir(), key=lambda x:x.suffix == '.png' and x.name == ident+'.png'):
                                target = dest / f.name
                                os.link(f, target)
                                created.append(target)
                        except OSError:
                            for item in created:
                                item.unlink()
                            raise
                counts['copied'] += 1
            except (ValueError, TypeError, AttributeError, OSError, OverflowError):
                counts['failed'] += 1
    return counts


if __name__ == '__main__':
    os.umask(0o077)
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--apply', action='store_true', help='copy into Native storage')
    result = migrate(Path(__file__).resolve().parents[2] / '.aurascribe', parser.parse_args().apply)
    print(json.dumps(result))
    raise SystemExit(int(bool(result['failed'])))
