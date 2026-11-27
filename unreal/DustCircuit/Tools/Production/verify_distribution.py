"""Compare a Windows ZIP byte for byte with its extracted build and inspect the cooked game assets."""
import argparse
import csv
import hashlib
import json
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory
import zipfile

PROJECT = Path(__file__).resolve().parents[2]
GAME = PROJECT.parents[1]
BLOCKED = {".blend", ".glb", ".gltf", ".fbx", ".obj", ".dae", ".stl", ".usd", ".usdz", ".zip", ".7z"}
CREDITS = {
    "Armory.txt": GAME / "assets/weapon-art/CREDITS.txt",
    "CREDITS.txt": PROJECT / "Tools/LootArt/CREDITS.txt",
    "Kenney-LICENSE.md": PROJECT / "Tools/LootArt/Kenney-LICENSE.md",
    "Environment.txt": GAME / "assets/rally/CREDITS.txt",
    "Depot.txt": GAME / "assets/depot/CREDITS.txt",
    "Transit.txt": GAME / "assets/transit/CREDITS.txt",
    "Fleet.txt": GAME / "assets/vehicle-art/CREDITS.txt",
    "Roboto-LICENSE.txt": GAME / "assets/vehicle-art/Roboto-LICENSE.txt",
}


def hash_file(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def verify(folder, archive, paktool):
    files = {p.relative_to(folder).as_posix(): p for p in folder.rglob("*") if p.is_file()}
    manifest = {}
    with zipfile.ZipFile(archive) as package:
        for info in package.infolist():
            if info.is_dir():
                continue
            name = info.filename.replace(chr(92), "/")
            assert name not in manifest and name in files, name
            with package.open(info) as stream:
                digest = hashlib.file_digest(stream, "sha256").hexdigest()
            assert digest == hash_file(files[name]), name
            manifest[name] = digest
    assert set(manifest) == set(files)
    assert len(set(k.casefold() for k in files)) == len(files)
    assert all(Path(name).suffix.lower() not in BLOCKED for name in files)
    for name, original in CREDITS.items():
        assert files["Credits/" + name].read_bytes() == original.read_bytes(), name

    entries = set()
    with TemporaryDirectory(dir=PROJECT / "Saved") as temp:
        for toc in (folder / "DustCircuit/Content/Paks").glob("*.utoc"):
            result = Path(temp) / (toc.stem + ".csv")
            subprocess.run([str(paktool), "-ListContainer=" + str(toc), "-csv=" + str(result), "-unattended"],
                           check=True, stdout=subprocess.DEVNULL, stderr=subprocess.STDOUT)
            if result.is_file():
                with result.open(encoding="utf-8-sig", errors="replace") as stream:
                    for row in csv.DictReader(stream, skipinitialspace=True):
                        filename = (row.get("Filename") or row.get("FileName") or "").strip().strip('"')
                        if filename:
                            entries.add(filename)
        for pak in (folder / "DustCircuit/Content/Paks").glob("*.pak"):
            result = subprocess.run([str(paktool), str(pak), "-List", "-unattended", "-stdout"],
                                    capture_output=True, check=True, encoding="utf-8", errors="replace")
            entries.update(line.split('"')[1] for line in result.stdout.splitlines()
                           if " offset:" in line.lower() and '"' in line)
    assert len(entries) > 500
    assert all(Path(name).suffix.lower() not in BLOCKED and "marketplacesource" not in name.lower() for name in entries)
    present = {Path(entry).stem.lower() for entry in entries}
    assets = PROJECT / "Content/DustCircuit"
    areas = ["Grid", "Transit", "Armory", "Soundscape", "Depot", "Districts/Royale"]
    assert "t_garageportrait" in present, "The briefing portrait was omitted from the cook"
    counts = {"Briefing portrait": 1}
    for area in areas:
        expected = {p.stem.lower() for p in (assets / area).rglob("*") if p.suffix in (".uasset", ".umap")}
        assert expected and expected <= present, (area, sorted(expected - present))
        counts[area] = len(expected)
    return manifest, counts, len(entries)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", type=Path)
    parser.add_argument("archive", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--engine", type=Path, default=Path("D:/Program Files/Epic Games/UE_5.5"))
    args = parser.parse_args()
    folder = args.folder.resolve(strict=True)
    archive = args.archive.resolve(strict=True)
    files, groups, entries = verify(folder, archive, args.engine / "Engine/Binaries/Win64/UnrealPak.exe")
    shipping = files.get("DustCircuit/Binaries/Win64/DustCircuit-Win64-Shipping.exe")
    binary = shipping or files["DustCircuit/Binaries/Win64/DustCircuit.exe"]
    result = dict(archive=archive.relative_to(GAME).as_posix(), bytes=archive.stat().st_size,
                  sha256=hash_file(archive), shipping=shipping, binarySha256=binary, files=len(files),
                  allArchivePathsAndFileHashesMatchWindowsFolder=True, creditsMatchSources=True,
                  verifiedEngineContainerEntries=entries, matchedSourcePackages=groups,
                  looseOrUncookedMarketplaceFilesIncluded=False, archiveContents=files)
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(result, indent=2), encoding="utf-8")
    print({k:v for k,v in result.items() if k != "archiveContents"})


if __name__ == "__main__":
    main()
