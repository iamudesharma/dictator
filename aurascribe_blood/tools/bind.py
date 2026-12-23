"""Keep the Blood Objective-C import allowlist in sync with AppKit bindings."""
import argparse
import json
import re
from pathlib import Path

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--check", action="store_true", help="Fail on drift without editing files")
args = parser.parse_args()
base = Path(__file__).resolve().parents[1]
core = base / "core"
source = (core / "appkit.blood").read_text()
names = set(re.findall(r'@objc(?:_class)?\("([^"]+)"\)', source))
manifest = core / "package.blood"
content = manifest.read_text()
symbols = json.dumps(["aura_*", "sel_registerName", *sorted(names)])
updated, count = re.subn(r"symbols: \[.*?\]", "symbols: " + symbols, content, flags=re.S)
if count != 1:
    raise SystemExit("Expected one FFI declaration in core/package.blood")
if updated != content:
    if args.check:
        raise SystemExit("Review changed bindings, then run python3 tools/bind.py")
    manifest.write_text(updated)

# An Objective-C selector typo otherwise surfaces only when the action runs.
native = "\n".join(p.read_text() for p in (base / "native").glob("*.swift"))
implemented = set(re.findall(r"@objc\((blood[^)]+)\)", native))
missing = {n for n in names if n.startswith("blood")} - implemented
if missing:
    raise SystemExit("Missing Objective-C adapters: " + ", ".join(sorted(missing)))
