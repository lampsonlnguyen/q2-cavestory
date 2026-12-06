#!/usr/bin/env python3
"""Assemble a local diagnostic card ZIP; never publish automatically."""
import argparse
from pathlib import Path
import subprocess
import zipfile

REQUIRED = ("data/npc.tbl", "stage.dat", "wavetable.dat", "org/theme.org",
            "pxt/fx01.pxt", "endpic/credit01.bmp", "sprites.sif",
            "tilekey.dat", "smalfont.bmp", "LICENSE", "sndcache.pcm", "drum.pcm")
ROOT = Path(__file__).resolve().parent.parent

def collect(assets):
    for name in REQUIRED:
        if not (assets / name).is_file() or not (assets / name).stat().st_size:
            raise ValueError(f"Missing asset: {name}")
    files = []
    for p in sorted(assets.rglob("*")):
        if p.is_symlink():
            raise ValueError(f"Unexpected symlink: {p}")
        if not p.is_file():
            continue
        rel = p.relative_to(assets)
        if p.suffix.lower() in {".exe", ".dll"} or p.name.lower().startswith("profile") or p.name.lower() in {"settings.dat", "debug.txt", "launch.log", "launch-previous.log"} or rel.parts[0] == "replay":
            continue
        files.append((p, rel.as_posix()))
    return files

def main():
    p = argparse.ArgumentParser()
    p.add_argument("--binary", type=Path, default=ROOT/"build/q2/nx")
    p.add_argument("--assets", type=Path, default=ROOT/"build/game-assets")
    p.add_argument("--output", type=Path, default=ROOT/"dist/q2-cavestory-diagnostic.zip")
    args = p.parse_args()
    subprocess.run(["bash", str(ROOT/"tools/check-elf.sh"), str(args.binary)], check=True)
    files = collect(args.assets)
    artwork = ("icon.png", "icon-40.png", "pane.png", "ICON-SOURCE.md")
    if any(name in {"q2app", "q2-cavestory", *artwork} for _,name in files):
        raise ValueError("Asset conflicts with card application")
    for name in artwork:
        if not (ROOT/"card"/name).is_file():
            raise ValueError(f"Missing required card artwork: {name}")
    args.output.parent.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(args.output, "x", zipfile.ZIP_DEFLATED) as z:
        for src,name in files:
            z.write(src, ".cavestory/"+name)
        z.write(ROOT/"card/q2app", ".cavestory/q2app")
        info = zipfile.ZipInfo(".cavestory/q2-cavestory")
        info.create_system = 3
        info.external_attr = 0o100755 << 16
        info.compress_type = zipfile.ZIP_DEFLATED
        z.writestr(info, args.binary.read_bytes())
        for name in artwork:
            path=ROOT/"card"/name
            if not path.is_file():
                raise ValueError(f"Missing required card artwork: {name}")
            z.write(path, ".cavestory/"+name)
    print(args.output)

if __name__ == "__main__":
    main()
