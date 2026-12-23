"""Check saved paint, briefing inputs and live vehicle materials in a private Windows profile."""
import argparse
import configparser
import itertools
import json
from pathlib import Path
import shutil
import subprocess
import time
import uuid

from PIL import Image, ImageChops, ImageDraw, ImageFont


PROJECT = Path(__file__).resolve().parents[1]
ROOT = PROJECT.parents[1]
NAMES = ("Factory", "Foundry", "Breakwater", "Alpine", "Night Signal")


def read(path):
    return json.loads(path.read_text(encoding="utf-8-sig"))


def validate(folder, profile, target, previous):
    menu = read(folder / "menu.json")
    assert menu["swatches"] == len(NAMES) and menu["initial"] == previous, menu
    assert all(menu[key] for key in ("keyboard", "gamepad", "click")), menu
    assert menu["selected"] == target, menu

    settings = configparser.RawConfigParser(strict=False)
    settings.read(profile / "Saved/Config/Windows/GameUserSettings.ini", encoding="utf-8-sig")
    saved = settings.getint("DustCircuit.Player", "BuggyLivery")
    assert saved == target, (saved, target)

    race = read(folder / "race.json")
    assert race["possessed"] and race["metresDriven"] > 2, race
    for state in ("clean", "dented", "repaired"):
        body = race[state]
        assert body["paintMatches"] and body["livery"] == target, (state, body)
        assert body["wear"] == (state == "dented"), (state, body)
        materials = set(body["materials"])
        assert "MI_OffroadCar_Lights" in materials, (state, body)
        if target:
            paint = "MI_Livery_" + NAMES[target].replace(" ", "")
            assert {paint, paint + "_Side", paint + "_Hood"} <= materials, (state, body)
        else:
            assert "MI_OffroadCar_Main" in materials, (state, body)
    assert "Crumpled" in race["dented"]["mesh"], race["dented"]
    assert race["clean"]["mesh"] == race["repaired"]["mesh"], race
    assert race["clean"]["materials"] == race["repaired"]["materials"], race
    rivals = race["opponents"]
    assert len(rivals) == 9 and all(rig["paintMatches"] for rig in rivals), rivals
    assert len({rig["livery"] for rig in rivals}) >= 4, rivals
    return {"name": NAMES[target], "saved": saved, "menu": menu, **race}


def font(filename, size):
    path = Path("C:/Windows/Fonts") / filename
    return ImageFont.truetype(str(path), size) if path.exists() else ImageFont.load_default(size)


def different_pixels(images):
    differences = {}
    for (a, left), (b, right) in itertools.combinations(images.items(), 2):
        channels = ImageChops.difference(left, right).split()
        mask = ImageChops.lighter(ImageChops.lighter(channels[0], channels[1]), channels[2])
        changed = sum(mask.histogram()[32:]) / (mask.width * mask.height)
        assert changed > .005, (NAMES[a], NAMES[b], changed)
        differences[f"{NAMES[a]} / {NAMES[b]}"] = round(changed, 4)
    return differences


def publish(profile, output, runs):
    output.mkdir(parents=True, exist_ok=True)
    portraits = {}
    doors = {}
    rows = []
    for run in sorted(runs, key=lambda item: item["saved"]):
        target = run["saved"]
        folder = profile / "Saved/Playtests/Liveries" / str(target)
        label = NAMES[target].lower().replace(" ", "-")
        for shot in ("briefing", "body", "dented", "driving"):
            with Image.open(folder / (shot + ".png")) as original:
                assert original.size == (1280, 720), (shot, original.size)
                image = original.convert("RGB")
                image.save(output / f"{label}-{shot}.jpg", quality=86, optimize=True)
                if shot == "briefing":
                    # Exclude swatches and the label to compare only rendered paint on the portrait.
                    portraits[target] = image.crop((384, 84, 840, 331))
                elif shot == "body":
                    doors[target] = image.crop((668, 328, 817, 418))
                    rows.append((run["name"], image.resize((480, 270), Image.Resampling.LANCZOS)))

    if len(rows) == len(NAMES):
        # Every tile comes from a live, player-possessed race buggy at Cinder Basin.
        sheet = Image.new("RGB", (1504, 725), "#111b21")
        draw = ImageDraw.Draw(sheet)
        title = font("segoeuib.ttf", 35)
        caption = font("segoeuib.ttf", 23)
        draw.text((24, 11), "Dust Circuit  /  Buggy liveries", font=title, fill="#f3f0e2")
        for index, (name, frame) in enumerate(rows):
            x = 20 + (index % 3) * 492 + (246 if index >= 3 else 0)
            y = 67 + (index // 3) * 323
            sheet.paste(frame, (x, y))
            draw.text((x + 2, y + 275), name, font=caption, fill="#e8e9e3")
        sheet.save(output / "buggy-liveries.jpg", quality=91, optimize=True)
    return {"briefing": different_pixels(portraits), "raceDoor": different_pixels(doors)}


PRESETS = ("performance", "balanced", "high", "epic", "cinematic")


def inspect_garage(exe, output, preset="high"):
    """Start from a clean preset and turn the live showroom car using the right stick."""
    profile = PROJECT / "Saved/QAProfiles" / ("inspection-" + uuid.uuid4().hex[:10])
    settings = profile / "Saved/Config/Windows/GameUserSettings.ini"
    settings.parent.mkdir(parents=True)
    groups = ("ViewDistance", "AntiAliasing", "Shadow", "GlobalIllumination", "Reflection",
              "PostProcess", "Texture", "Effects", "Foliage", "Shading", "Landscape")
    tier = PRESETS.index(preset)
    settings.write_text("[ScalabilityGroups]\n" + "".join(f"sg.{key}Quality={tier}\n" for key in groups)
                        + "\n[/Script/Engine.GameUserSettings]\nVersion=5\nFullscreenMode=2\n"
                          "ResolutionSizeX=1920\nResolutionSizeY=1080\n", encoding="utf-8")
    subprocess.run([str(exe), "-RenderOffScreen", "-windowed", "-ForceRes", "-ResX=1920", "-ResY=1080",
                    "-d3d12", "-NoSound", "-unattended", "-NoSplash", "-CircuitLiveryCheck",
                    "-CircuitLiveryGoal=4", "-CircuitCheckLivePortrait", f"-UserDir={profile.as_posix()}/"],
                   cwd=exe.parent, check=True, timeout=110)
    folder = profile / "Saved/Playtests/Liveries/4"
    report = validate(folder, profile, 4, 0)
    assert report["menu"]["livePortrait"], report["menu"]
    views = {}
    for name in ("briefing", "inspection"):
        with Image.open(folder / (name + ".png")) as capture:
            assert capture.size == (1920, 1080), capture.size
            views[name] = capture.convert("RGB").crop((620, 170, 1280, 585))
    change = ImageChops.difference(*views.values()).convert("L").histogram()
    assert sum(change[32:]) > sum(change) * .05, "Garage view failed to rotate"
    output.mkdir(parents=True, exist_ok=True)
    for name in ("briefing.png", "inspection.png", "menu.json"):
        shutil.copyfile(folder / name, output / name)
    print(preset.title(), "preset garage inspection passed", folder)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--exe", type=Path, default=ROOT / "release/Dust-Circuit-PC/Windows/DustCircuit.exe")
    parser.add_argument("--output", type=Path)
    parser.add_argument("--inspect", action="store_true", help="Check the 1080p live turntable only")
    parser.add_argument("--inspect-preset", choices=PRESETS, default="high")
    parser.add_argument("--targets", nargs="+", type=int, choices=range(len(NAMES)), default=[1, 3, 4, 2, 0])
    args = parser.parse_args()
    exe = args.exe.resolve(strict=True)
    if args.inspect:
        return inspect_garage(exe, args.output or ROOT / ("output/pc-0.26/garage-" + args.inspect_preset), args.inspect_preset)
    args.output = args.output or ROOT / "output/pc-0.26/liveries"
    profile = PROJECT / "Saved/QAProfiles" / ("liveries-" + uuid.uuid4().hex[:10])
    profile.mkdir(parents=True)
    print(f"Testing {exe}\nProfile {profile}", flush=True)
    flags = ["-RenderOffScreen", "-windowed", "-ForceRes", "-ResX=1280", "-ResY=720", "-d3d11",
             "-NoSound", "-unattended", "-NoSplash", "-CircuitLiveryCheck", f"-UserDir={profile.as_posix()}/"]
    start = time.monotonic()
    runs = []
    previous = 0
    for target in args.targets:
        subprocess.run([str(exe), *flags, f"-CircuitLiveryGoal={target}"], cwd=exe.parent, check=True, timeout=95)
        folder = profile / "Saved/Playtests/Liveries" / str(target)
        run = validate(folder, profile, target, previous)
        print(f"{NAMES[target]} passed, {run['metresDriven']:.1f} m driven", flush=True)
        runs.append(run)
        previous = target
    differences = publish(profile, args.output, runs)
    report = {"game": str(exe), "venue": "Cinder Basin", "format": "Solo", "renderer": "D3D11",
              "elapsedSeconds": round(time.monotonic() - start, 1), "runs": runs, "pixelDifferences": differences}
    (args.output / "liveries.json").write_text(json.dumps(report, indent=2), encoding="utf8")
    print(f"Verified {len(runs)} choices in {report['elapsedSeconds']} seconds", flush=True)


if __name__ == "__main__":
    main()
