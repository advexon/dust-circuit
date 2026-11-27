"""Collect passing player-facing tests and real screenshots for a packaged Dust Circuit release."""
import argparse
import hashlib
import json
import shutil
import zipfile
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

GAME = Path(__file__).resolve().parents[3]
KIT = GAME / "output/steam-candidate"
REPORT = KIT / "reports/current"
DISTRICTS = {
    "CinderBasin": ("Cinder Basin", "Quarry roads"),
    "WhiteoutRelay": ("Whiteout Relay", "Snow and relay towers"),
    "TidebreakPort": ("Tidebreak Port", "Freight yards"),
    "EmberCaldera": ("Ember Caldera", "Basalt fields"),
    "Terrain001": ("Granite Pass", "Rocky mountain approaches"),
    "Terrain002": ("Slate Highlands", "Highland supply roads"),
    "OsmicRally": ("Osmic Rally", "Winding rally circuit"),
    "SmallCircuit": ("Pavel Circuit", "Close-quarters raceway"),
}
FORMATS = ("solo", "duos", "5v5")


def read(path):
    return json.loads(path.read_text(encoding="utf-8-sig"))


def write(path, data):
    path.write_text(json.dumps(data, indent=2) + "\n", encoding="utf8")


def digest(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def verify_game(folder, archive):
    members = {p.relative_to(folder).as_posix(): p for p in folder.rglob("*") if p.is_file()}
    with zipfile.ZipFile(archive) as z:
        names = {i.filename.replace("\\", "/"): i for i in z.infolist() if not i.is_dir()}
        if set(names) != set(members):
            raise ValueError("Windows ZIP and installed folder contain different files")
        for name, file in members.items():
            with z.open(names[name]) as copy:
                if hashlib.file_digest(copy, "sha256").hexdigest() != digest(file):
                    raise ValueError("Packaged file differs: " + name)
    return len(members)


def stage_match(row, key, suite_folder):
    source = suite_folder / key
    dest = REPORT / "matches" / key
    dest.mkdir(parents=True, exist_ok=True)
    for f in ("match.json", "career.json", "briefing.json", "result-action.json"):
        shutil.copy2(source / f, dest / f)
    data = read(dest / "match.json")
    if (data["map"], data["teamsAlive"], data["entrants"], data["format"]) != (
            row["arena"], 1, 10, FORMATS.index(row["mode"])):
        raise ValueError(f"Unexpected finish in {key}")
    return {k: v for k, v in row.items() if k not in ("error", "profile")}


def stage_visuals(profiles, selection):
    captures = KIT / "screenshots"
    captures.mkdir(exist_ok=True)
    gallery = Image.new("RGB", (1280, 720), (17, 25, 27))
    draw = ImageDraw.Draw(gallery)
    def font(size, bold=False):
        return ImageFont.truetype("arialbd.ttf" if bold else "arial.ttf", size)
    draw.rectangle((0, 0, 1279, 6), fill="#ffbc62")
    draw.text((32, 30), "DUST CIRCUIT", font=font(42, True), fill="#faf3df")
    draw.text((33, 89), "Eight districts", font=font(23), fill="#becac9")
    for i, (key, (title, setting)) in enumerate(DISTRICTS.items()):
        folder = profiles[key][0]
        scenes = {"Terrain001": "rally", "Terrain002": "rally", "OsmicRally": "turn", "SmallCircuit": "turn",
                  "WhiteoutRelay": "turn", "EmberCaldera": "turn"}
        selected = folder / (scenes.get(key,"drive") + ".png")
        if not selected.exists():
            selected = folder / "drive.png"
        if key in selection:
            selected = Path(selection[key])
            capture_match = read(selected.parent / "match.json")
            if selected.parent not in profiles[key] or capture_match["map"] != key or capture_match["teamsAlive"] != 1:
                raise ValueError(f"Screenshot source has no completed match on {key}")
        with Image.open(selected) as shot:
            if shot.size != (1920, 1080):
                raise ValueError("Full HD gameplay capture required")
            shot.convert("RGB").save(captures / (key + ".jpg"), quality=94)
            thumb = shot.convert("RGB").resize((292, 164), Image.Resampling.LANCZOS)
        if key in ("CinderBasin", "EmberCaldera", "WhiteoutRelay"):
            action = next((p / name for name in ("engagement.png","launch.png","turn.png")
                           for p in profiles[key] if (p / name).is_file()), selected)
            with Image.open(action) as combat:
                combat.convert("RGB").save(captures / (key + "-engagement.jpg"), quality=94)
        x, y = 32 + (i % 4) * 308, 147 + (i // 4) * 265
        gallery.paste(thumb, (x, y))
        draw.text((x, y+174), title, font=font(23, True), fill="#fff5df")
        draw.text((x, y+205), setting, font=font(16), fill="#a6bcba")
    gallery.save(KIT / "districts.jpg", quality=94)


def stage_camera(suite, previous):
    key="Terrain002-duos-29201"
    earlier=read(previous)["matches"][key]
    latest=suite["matches"][key]
    dest=REPORT/"camera"
    dest.mkdir(exist_ok=True)
    sheet=Image.new("RGB",(1280,408),(18,27,29))
    draw=ImageDraw.Draw(sheet)
    for index,(row,label) in enumerate(((earlier,"Before"),(latest,"Rebuilt chase camera"))):
        with Image.open(Path(row["profile"])/"drive.png") as picture:
            sheet.paste(picture.convert("RGB").resize((640,360),Image.Resampling.LANCZOS),(index*640,0))
        draw.text((index*640+16,370),label,font=ImageFont.truetype("arialbd.ttf",21),fill="#fff5df")
    sheet.save(dest/"Slate-start.jpg",quality=94)
    data=read(Path(latest["profile"])/"match.json")
    write(dest/"Slate-check.json",{k:data[k] for k in ("map","mountainChaseFrames","mountainSpectateFrames",
        "cameraMinGroundCm","cameraMinBodyDistanceCm","cameraBelowClearance","cameraSightlineBlocked")})


def stage_special(folder, files, label):
    dest = REPORT / label
    dest.mkdir(parents=True, exist_ok=True)
    for name in files:
        shutil.copy2(folder / name, dest / name)


def collect(args):
    suite = read(args.suite)
    rows = suite["matches"]
    wanted = {(a, m) for a in DISTRICTS for m in FORMATS}
    if {(r["arena"], r["mode"]) for r in rows.values() if r["passed"]} != wanted or not all(r["passed"] for r in rows.values()):
        raise ValueError("Missing a passing venue/format combination")
    for key in ("Terrain001", "Terrain002"):
        if len({r["rally"] for r in rows.values() if r["mode"]=="solo" and r["arena"]==key}) < 2:
            raise ValueError("Both mountain rally selections need Solo coverage")
    folder = GAME / "release/Dust-Circuit-Online/Windows"
    archive = GAME / "release/Dust-Circuit-Online-Windows.zip"
    build_id = hashlib.sha256()
    for f in ("DustCircuit.exe", "DustCircuit/Binaries/Win64/DustCircuit-Win64-Shipping.exe", "DustCircuit/Content/Paks/DustCircuit-Windows.utoc"):
        build_id.update(bytes.fromhex(digest(folder / f)))
    if build_id.hexdigest() != suite["build"]:
        raise ValueError("Match runs came from a different Shipping build")
    count = verify_game(folder, archive)
    result = {"version": "0.6.0", "windowsZipSha256": digest(archive), "windowsFilesVerified": count,
              "simulation": "Automated drivers; accelerated simulation for match coverage.",
              "matches": {}, "network": {}}
    profiles = {}
    for key, row in rows.items():
        result["matches"][key] = stage_match(row, key, args.suite.parent)
        profiles.setdefault(row["arena"], []).append(Path(row["profile"]))
    stage_visuals(profiles, read(args.captures) if args.captures else {})
    stage_camera(suite, args.previous)
    measurement=read(args.benchmark)
    if (measurement["simulationRate"],measurement["viewport"],measurement["graphicsPreset"],measurement["teamsAlive"])!=(1,"X=1920 Y=1080","Performance",1):
        raise ValueError("A completed real-time 1080p Performance match is required")
    shutil.copy2(args.benchmark, REPORT / "performance.json")
    shutil.copy2(args.benchmark.parent / "returning-driver.json", REPORT / "returning-driver.json")
    result["performance"]={k:measurement[k] for k in ("gpu","renderer","map","viewport","graphicsPreset","frameTiming")}
    stage_special(args.practice, ["check.json", "complete.png"], "practice")
    stage_special(args.practice720, ["check.json", "complete.png"], "practice-720p")
    stage_special(args.settings, ["apply.json", "reload.json", "drive.json"], "preferences")
    preference_shot = args.settings.parent / "MenuCheck/preferences.png"
    shutil.copy2(preference_shot, REPORT / "preferences/options.png")
    for label,root in (("nearby",args.nearby),("direct",args.direct)):
        host = next((root / "host/Saved/Playtests").glob("*/match.json"))
        guest = root / "guest/Saved/Playtests/Network/guest.json"
        dest = REPORT / "network" / label
        dest.mkdir(parents=True, exist_ok=True)
        shutil.copy2(host, dest / "host.json")
        shutil.copy2(guest, dest / "guest.json")
        result["network"][label] = {"humans":read(guest)["humans"], "winner":read(host)["winner"], "map":read(host)["map"]}
    write(REPORT / "checks.json", result)
    receipt = read(KIT / "release.json")
    receipt.update(version=result["version"], windowsZipSha256=result["windowsZipSha256"],
                   windowsFileCount=count, currentReleaseReport="reports/current/checks.json")
    write(KIT / "release.json", receipt)
    print(f"{len(rows)} matches, {count} Windows files, {result['windowsZipSha256']}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for flag in ("suite", "practice", "practice720", "settings", "nearby", "direct", "benchmark", "previous"):
        parser.add_argument("--" + flag, type=Path, required=True)
    parser.add_argument("--captures",type=Path,help="Optional district to full-size gameplay capture mapping")
    collect(parser.parse_args())

