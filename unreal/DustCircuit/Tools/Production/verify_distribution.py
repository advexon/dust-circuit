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
BLOCKED = {".blend", ".glb", ".gltf", ".fbx", ".obj", ".dae", ".stl", ".usd", ".usdz", ".zip", ".7z", ".wav", ".flac", ".ogg", ".mp3"}
CREDITS = {
    "Armory.txt": GAME / "assets/weapon-art/CREDITS.txt",
    "CREDITS.txt": PROJECT / "Tools/LootArt/CREDITS.txt",
    "Kenney-LICENSE.md": PROJECT / "Tools/LootArt/Kenney-LICENSE.md",
    "Environment.txt": GAME / "assets/rally/CREDITS.txt",
    "Depot.txt": GAME / "assets/depot/CREDITS.txt",
    "RaceAudio.txt": GAME / "assets/race-audio/CREDITS.txt",
    "GameplayMusic.txt": GAME / "assets/soundscape/MUSIC-CREDITS.txt",
    "Fleet.txt": GAME / "assets/vehicle-art/CREDITS.txt",
    "Roboto-LICENSE.txt": GAME / "assets/vehicle-art/Roboto-LICENSE.txt",
}

RACE_AUDIO = {"s_metaltap", "s_metalcrash", "s_cratebreak", "s_lootequip", "s_missilelaunch", "s_darknessroad"}
DRIVING_AUDIO = {"s_engineidle","s_engineload","s_engineshift"} | {
    f"s_tire{surface}{action}" for surface in ("sand","snow","pavement") for action in ("roll","slide")
}
DISTRICT_AUDIO = {"s_cinderair", "s_relaywind", "s_portair", "s_select", "s_confirm", "s_dispatchtheme",
                  "s_gridtick", "s_gridgo", "s_stormwarning", "s_victory", "s_finish"}
RETIRED_CUES = {"s_coachengine", "s_dooropen", "s_doorclose", "s_bootleft", "s_bootright"}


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
    assert "credits/transit.txt" not in {name.casefold() for name in files}, "Obsolete coach credits in release"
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
    paths = {"/" + entry.replace(chr(92), "/").casefold().lstrip("/") for entry in entries}
    retired = sorted(path for path in paths if "/dustcircuit/transit/" in path or Path(path).stem in RETIRED_CUES)
    assert not retired, ("Retired content in cook", retired)
    for area, cues in (("raceaudio", RACE_AUDIO), ("soundscape", DISTRICT_AUDIO), ("drivingaudio", DRIVING_AUDIO)):
        found = {Path(path).stem for path in paths if "/dustcircuit/" + area + "/" in path}
        assert cues <= found, (area, sorted(cues - found))
    present = {Path(entry).stem.lower() for entry in entries}
    assets = PROJECT / "Content/DustCircuit"
    areas = ["Grid", "Liveries", "DrivingAudio", "RaceAudio", "Armory", "Soundscape", "Depot", "Districts/Royale",
             "Districts/Art/Verge"]
    portraits = {"t_garageportrait", *(f"t_garageportrait_{i}" for i in range(1, 5))}
    assert portraits <= present, ("Missing garage portraits", sorted(portraits - present))
    district_cards = {"briefing_" + name for name in ("cinder", "relay", "port", "caldera", "terrain001", "terrain002", "osmicrally", "smallcircuit")}
    assert district_cards <= present, ("Missing district artwork", sorted(district_cards - present))
    finish = {"m_supplyhardware", "m_mountainsurface", "sm_relief_cinder", "sm_relief_caldera",
              "t_rallyline_osmicrally", "t_rallyline_smallcircuit", "m_road",
              "m_castjersey", "m_columnrock", "m_field_weatheredpaint",
              *("m_field_ground_" + k for k in ("relay", "cinder", "port", "caldera")),
              *("m_course_" + k for k in ("track", "terrain", "terraintransition", "infield"))}
    assert finish <= present, ("Missing world materials or terrain", sorted(finish - present))
    optics = {"t_weatherfield", "t_scree", "m_rallyshell", "m_rallywheels",
              "m_mountainsky_terrain001", "m_mountainsky_terrain002",
              *("m_sky_" + k for k in ("cinder", "relay", "port", "caldera", "osmicrally", "smallcircuit")),
              *("m_escarpment_" + k for k in ("ochre", "glacial", "coastal", "cinder", "granite", "pine"))}
    assert optics <= present, ("Missing weather, ridges or vehicle finishes", sorted(optics - present))
    counts = {"Briefing portraits": len(portraits), "District cards": len(district_cards),
              "World materials and terrain": len(finish), "Sky, relief and vehicle finishes": len(optics)}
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
                  retiredTransitContentAbsent=True, raceAudioCuesVerified=sorted(RACE_AUDIO), drivingAudioCuesVerified=sorted(DRIVING_AUDIO),
                  looseOrUncookedMarketplaceFilesIncluded=False, archiveContents=files)
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(result, indent=2), encoding="utf-8")
    print({k:v for k,v in result.items() if k != "archiveContents"})


if __name__ == "__main__":
    main()
