"""Fetch pinned CC0 transit design sources and check each file before installation."""
import argparse
import hashlib
import json
from pathlib import Path
from tempfile import NamedTemporaryFile
from urllib.request import Request, urlopen

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("destination", type=Path)
    args = parser.parse_args()
    manifest = Path(__file__).resolve().parents[4] / "assets/transit/source-files.json"
    for name, metadata in json.loads(manifest.read_text()).items():
        dest = args.destination / name
        if dest.is_file() and hashlib.sha256(dest.read_bytes()).hexdigest() == metadata["sha256"]:
            continue
        dest.parent.mkdir(parents=True, exist_ok=True)
        request = Request(metadata["url"], headers={"User-Agent": "DustCircuit-asset-fetch/1.0"})
        with NamedTemporaryFile(dir=dest.parent, delete=False) as tmp:
            path = Path(tmp.name)
        try:
            with path.open("wb") as tmp, urlopen(request, timeout=60) as source:
                for chunk in iter(lambda: source.read(1024*1024), b""):
                    tmp.write(chunk)
            if hashlib.sha256(path.read_bytes()).hexdigest() != metadata["sha256"]:
                raise RuntimeError(f"Source fingerprint mismatch for {name}")
            path.replace(dest)
            print(name)
        finally:
            path.unlink(missing_ok=True)

if __name__ == "__main__":
    main()
