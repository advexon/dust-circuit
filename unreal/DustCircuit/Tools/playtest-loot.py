"""Check breakage and chassis clearance over fresh boxes and defeated rivals."""
import argparse
import json
from pathlib import Path
import subprocess
from uuid import uuid4

from PIL import Image


def verify(report):
    assert report["wreckDrops"] == 2, report
    labels = ("empty", "full", "last-slot", "wreck-full", "wreck-open")
    assert tuple(t["case"] for t in report["trials"]) == labels, report
    for trial in report["trials"]:
        case = trial["case"]
        wreck = case.startswith("wreck-")
        full = case in ("full", "wreck-full")
        count = 2 if case in ("full", "last-slot") else 1
        assert trial["visibleBefore"] == trial["boxes"] == trial["hiddenAfter"] == count, trial
        assert trial["effects"] == count, trial
        assert trial["fullBreaks"] == (count if full else int(case == "last-slot")), trial
        assert trial["lootBoost"] == (0 if wreck else count * 15), trial
        assert trial["restocked"] == (0 if wreck else count), trial
        assert trial["salvageBreaks"] == int(wreck), trial
        assert trial["salvaged"] == int(case == "wreck-open"), trial
        assert trial["slots"] == (1 if case == "empty" else 3), trial
        assert trial["selected"] == (0 if case == "empty" else 1), trial
        if wreck:
            assert trial["wreckCleared"], trial
        if case == "empty":
            assert trial["deferredUnderCar"], trial
        if full:
            assert trial["before"] == trial["after"] and trial["granted"] == 0, trial
        elif wreck:
            assert trial["after"] == "2/3 3/1 0/7" and trial["granted"] == 7, trial
        else:
            # The existing slots must survive a pair of boxes hit in one frame.
            if case == "last-slot":
                assert trial["after"].startswith("2/3 3/1 "), trial
            gear, charges = map(int, trial["after"].split()[trial["slots"] - 1].split("/"))
            assert (16, 2, 5, 1)[gear] == charges == trial["granted"], trial
        # These are measured from the simulated pawn during and after the pass.
        assert 25 < trial["minSpeedKmh"] < 120 and trial["forwardMetres"] > 24, trial
        assert trial["hull"] == 100, trial


def run(binary, folder, hz):
    name = "Loot-" + uuid4().hex[:8]
    profile = Path(__file__).resolve().parents[1] / "Saved/QAProfiles" / name
    ini = profile / "Saved/Config/Windows/Engine.ini"
    ini.parent.mkdir(parents=True)
    ini.write_text(f"[/Script/Engine.Engine]\nbUseFixedFrameRate=True\nFixedFrameRate={hz}\n", encoding="utf8")
    folder.mkdir(parents=True, exist_ok=True)
    evidence = profile / "Saved/Playtests" / name
    print(evidence, flush=True)
    subprocess.run([
        str(binary), "-CircuitLootCheck", f"-CircuitPlaytest={name}", "-CircuitArena=TidebreakPort",
        "-CircuitSeed=7163", "-CircuitTestFormat=0", "-d3d12", "-RenderOffScreen", "-windowed",
        "-ForceRes", "-ResX=1920", "-ResY=1080", "-unattended", "-NoSplash", "-NoVSync",
        f"-UserDir={profile.as_posix()}/",
    ], cwd=binary.parent, check=True, timeout=180)
    report = json.loads((evidence / "loot.json").read_text(encoding="utf8"))
    report["requestedHz"] = hz
    (folder / "loot.json").write_text(json.dumps(report, indent=2) + "\n", encoding="utf8")
    verify(report)
    for trial in report["trials"]:
        label = trial["case"]
        with Image.open(evidence / (label + ".png")) as image:
            assert image.size == (1920, 1080)
            image.convert("RGB").save(folder / (label + ".jpg"), quality=92)
        print(f"PASS {label} | {trial['boxes']} broken | {trial['minSpeedKmh']:.1f} km/h minimum "
              f"| {trial['forwardMetres']:.1f} m travelled")


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--exe", type=Path, required=True)
    cli.add_argument("--output", type=Path, required=True)
    cli.add_argument("--fixed-hz", type=int, choices=(30, 60, 120), default=60)
    args = cli.parse_args()
    run(args.exe.resolve(strict=True), args.output, args.fixed_hz)
