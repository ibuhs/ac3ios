"""Replace a clean template port with a local ReXGlue project."""
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile

source = Path(sys.argv[1]).resolve(strict=True)
os.chdir(Path(__file__).resolve().parents[1])
port = Path("port")
if subprocess.check_output(["git", "status", "--porcelain", "--ignored", "--", "port"]):
    sys.exit("Save your port changes and move ignored files out of port/ first.")

directories = {"ios-app", "ios-cpu", "mac-app", "metal-driver", "runtime-patches",
               "templates", "third-party", "tools"}
extensions = {".c", ".cpp", ".cc", ".h", ".hpp", ".m", ".mm", ".inc", ".in",
              ".inja", ".plist", ".entitlements", ".toml", ".md", ".py", ".sh",
              ".patch", ".cmake", ".metal"}
names = {"CMakeLists.txt", "disc-manifest.json", ".gitignore", "LICENSE"}
skip = {"local", "build", "generated", "out", "__pycache__", ".git"}

with tempfile.TemporaryDirectory(dir=".") as tmp:
    new = Path(tmp) / "new"
    if (source / ".git").exists():
        archive = Path(tmp) / "port.tar"
        subprocess.run(["git", "-C", source, "archive", "-o", archive.absolute(), "HEAD"], check=True)
        new.mkdir()
        subprocess.run(["tar", "-xf", archive, "-C", new], check=True)
    else:
        for root, folders, files in os.walk(source):
            base = Path(root).relative_to(source)
            folders[:] = [d for d in folders if d not in skip and
                          (base.parts or d in directories)]
            for filename in files:
                item = Path(root) / filename
                if item.is_symlink() or not (filename in names or filename.endswith("-LICENSE")
                                             or item.suffix in extensions):
                    continue
                (new / base).mkdir(parents=True, exist_ok=True)
                shutil.copy2(item, new / base / filename)
    if any((new / name).exists() for name in skip):
        sys.exit("Unexpected private or build directory in source")
    app = (new / "ios-app/CMakeLists.txt").read_text()
    cpu = (new / "ios-cpu/CMakeLists.txt").read_text()
    prefixes = re.findall(r"^set\((\w+)_METAL_DRIVER ", app, re.M)
    if len(prefixes) != 1 or f"set({prefixes[0]}_GENERATED_DIR " not in cpu:
        sys.exit("Expected matching Metal and generated source settings")
    old = port.rename(Path(tmp) / "previous")
    try:
        new.rename(port)
    except OSError:
        old.rename(port)
        raise
print("Imported", prefixes[0], "from", source, "Review git status before committing.")
