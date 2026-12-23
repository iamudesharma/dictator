"""Development-only release check. No downloads of runtime code or changes to pins."""
import concurrent.futures
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import time

root = Path(__file__).resolve().parents[1]
cache = root / 'build/dependency-status.json'
projects = ('anomalyco/blood', 'anomalyco/transcribe.cpp', 'k2-fsa/sherpa-onnx', 'microsoft/onnxruntime')


def query(name):
    head = name.endswith('transcribe.cpp')
    suffix = 'commits/HEAD' if head else 'releases?per_page=8'
    url = 'https://api.github.com/repos/' + name + '/' + suffix
    result = subprocess.run(['curl', '-qfsS', '--max-time', '15', url],
                            capture_output=True, timeout=18, check=True)
    value = json.loads(result.stdout)
    if head:
        return value['sha']
    stable = [item['tag_name'] for item in value if not item['prerelease']
              and not item['draft'] and re.fullmatch(r'v[0-9]+\.[0-9]+\.[0-9]+', item['tag_name'])]
    return max(stable, key=lambda tag: tuple(map(int,tag[1:].split('.'))))


def pins():
    frameworks = root / 'build/AuraScribe Native.app/Contents/Frameworks'
    ort, = frameworks.glob('libonnxruntime.*.dylib')
    import ctypes
    runtime = ctypes.CDLL(str(ort), mode=ctypes.RTLD_GLOBAL)
    lib = ctypes.CDLL(str(frameworks/'libsherpa-onnx-c-api.dylib'))
    lib.SherpaOnnxGetVersionStr.restype = ctypes.c_char_p
    sherpa = lib.SherpaOnnxGetVersionStr().decode()
    blood = re.search(r'refs/tags/(v[\d.]+)', (root/'inference/package.lock').read_text())[1]
    revision = subprocess.check_output(['git', '-C', str(root.parent/'.reference/transcribe.cpp'),
                                        'rev-parse', 'HEAD'], text=True).strip()
    return dict(zip(projects,[blood,revision,'v'+sherpa,'v'+ort.name.removeprefix('libonnxruntime.').removesuffix('.dylib')]))


def main():
    local = pins()
    if '--cached' in sys.argv and cache.exists() and 0 <= time.time()-cache.stat().st_mtime < 86400:
        remote = json.loads(cache.read_text())['upstream']
    else:
        with concurrent.futures.ThreadPoolExecutor(max_workers=4) as pool:
            remote = dict(zip(projects,pool.map(query,projects)))
        cache.parent.mkdir(exist_ok=True)
        tmp = cache.with_suffix('.'+str(os.getpid())+'.tmp')
        tmp.write_text(json.dumps(dict(checked=int(time.time()),local=local,upstream=remote),indent=2))
        tmp.replace(cache)
    for project, version in local.items():
        latest = remote[project]
        print(project,version[:12], 'current' if latest==version else 'review '+latest[:12])


if __name__=='__main__':
    try:
        main()
    except (ValueError, KeyError, TypeError, OSError, subprocess.SubprocessError) as exc:
        print('Release metadata unavailable:',exc,file=sys.stderr)
        sys.exit(1)
