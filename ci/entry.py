"""Identify the campaign binary and optionally verify it before codegen."""
from pathlib import Path
import hashlib
import json
import re
import sys

manifest, = Path("port").glob("*_manifest.toml")
name = re.search(r'^file_path\s*=\s*"input/([^"/]+\.xex)"', manifest.read_text(), re.M)[1]
expected = json.loads(Path("port/disc-manifest.json").read_text())["discs"]["1"]["executables"][name]
if len(sys.argv) > 1:
    path = Path(sys.argv[1]) / name
    if hashlib.sha256(path.read_bytes()).hexdigest() != expected:
        sys.exit(f"{name} does not match the verified Disc 1 revision in port/disc-manifest.json")
print(name)
