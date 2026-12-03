#!/usr/bin/env python3
"""Prepare the original freeware distribution for a local Q2 build.
No game executable is executed. Existing destinations are never overwritten.
"""
import argparse
import hashlib
from pathlib import Path
import shutil
import tempfile
import urllib.request
import zipfile

URLS = (
    "https://www.cavestory.one/downloads/cavestoryen.zip",
    "https://distcache.FreeBSD.org/ports-distfiles/cavestoryen.zip",
    "https://www.cavestory.org/downloads/cavestoryen.zip",
)
SHA256 = "aa87fa30bee9b4980640c7e104791354e0f1f6411ee0d45a70af70046aa0685f"
SIZE = 1136575

def prepare(archive, dest):
    data = archive.read_bytes()
    if len(data) != SIZE or hashlib.sha256(data).hexdigest() != SHA256:
        raise ValueError("Original English freeware ZIP checksum mismatch")
    if dest.exists():
        raise FileExistsError(dest)
    dest.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=dest.parent) as temp:
        root = Path(temp)
        with zipfile.ZipFile(archive) as z:
            for entry in z.infolist():
                name = Path(entry.filename)
                if name.is_absolute() or ".." in name.parts or "\\" in entry.filename:
                    raise ValueError("Unsafe archive path")
                if (entry.external_attr >> 16) & 0o170000 == 0o120000:
                    raise ValueError("Unexpected archive symlink")
            z.extractall(root)
        candidates = [p.parent for p in root.rglob("Doukutsu.exe")
                      if (p.parent / "data/npc.tbl").is_file()]
        if len(candidates) != 1:
            raise ValueError("Expected exactly one original game directory")
        game = candidates[0]
        if not (game / "data/Stage").is_dir():
            raise ValueError("Missing original stages")
        shutil.move(str(game), str(dest))

def main():
    p = argparse.ArgumentParser()
    p.add_argument("destination", type=Path)
    p.add_argument("--archive", type=Path)
    args = p.parse_args()
    dest = args.destination.resolve()
    if args.archive:
        prepare(args.archive, dest)
    else:
        with tempfile.TemporaryDirectory() as tmp:
            archive = Path(tmp) / "cavestoryen.zip"
            for url in URLS:
                try:
                    with urllib.request.urlopen(url, timeout=30) as source:
                        data = source.read(SIZE + 1)
                    if len(data) != SIZE or hashlib.sha256(data).hexdigest() != SHA256:
                        raise ValueError("checksum mismatch")
                    archive.write_bytes(data)
                    break
                except (OSError, ValueError) as exc:
                    print(f"{url}: {exc}")
            else:
                raise SystemExit("No mirror supplied the pinned archive")
            prepare(archive, dest)
    print("Original freeware files staged at", dest)

if __name__ == "__main__":
    main()
