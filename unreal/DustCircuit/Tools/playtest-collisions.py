"""Drive the packaged Chaos chassis into a wall and another buggy at controlled speeds."""
import argparse
import json
from pathlib import Path
import subprocess
from uuid import uuid4

from PIL import Image, ImageChops


def verify(out):
    report = json.loads((out / "collisions.json").read_text(encoding="utf8"))
    rows = {trial["case"]: trial for trial in report["trials"]}
    assert len(rows) == 8 and all(trial["contacts"] == 1 for trial in rows.values())
    for kind in ("wall", "ram"):
        low, high = rows[kind + "_nudge"], rows[kind + "_square"]
        assert 5 <= low["closingKmh"] <= 13 and high["closingKmh"] >= 50
        assert low["driverLoss"] == low["targetLoss"] == 0 and not low["wear"]
        assert high["driverLoss"] > 5 and high["wear"]
    assert rows["wall_glance"]["driverLoss"] < rows["wall_square"]["driverLoss"] * .2
    assert rows["ram_square"]["targetLoss"] > rows["ram_square"]["driverLoss"]
    assert rows["ram_convoy"]["driverLoss"] == rows["ram_convoy"]["targetLoss"] == 0
    assert rows["teammate"]["driverLoss"] == rows["teammate"]["targetLoss"] == 0
    assert rows["wall_square"]["repairedHull"] == 100 and rows["wall_square"]["repairedWearRadius"] == 0
    assert rows["wall_square"]["frontCrush"] >= 14 and rows["wall_square"]["rearCrush"] == 0
    assert rows["wall_square"]["repairedCrush"] == 0 and rows["wall_glance"]["frontCrush"] < 14
    assert rows["ram_square"]["targetRearCrush"] >= 12 and rows["teammate"]["targetRearCrush"] == 0
    assert report["wreckBlasts"] == report["ramKills"] == 1 and rows["ram_wreck"]["targetLoss"] == 8
    # Both square impacts arrive from +X on this fixture. Friendly contact carries no damaging cue.
    assert rows["wall_square"]["cueCause"]==4 and rows["ram_square"]["cueCause"]==3
    assert all(rows[name]["cueFired"] and rows[name]["cueBearing"] in (15,0,1) for name in ("wall_square","ram_square"))
    assert not rows["teammate"]["cueFired"]
    print(json.dumps(report, indent=2), flush=True)

    for name in ("wall_square", "ram_square", "ram_wreck", "body-wear", "body-repaired"):
        assert (out / (name + ".png")).stat().st_size > 10000
    with Image.open(out / "body-wear.png") as worn, Image.open(out / "body-repaired.png") as repaired:
        w, h = worn.size
        vehicle_box = (int(w * .27), int(h * .28), int(w * .73), int(h * .77))
        delta = ImageChops.difference(worn.convert("RGB"), repaired.convert("RGB")).crop(vehicle_box).convert("L")
        changed = sum(delta.histogram()[15:])
        assert changed > delta.width * delta.height * .003, f"Body wear changed only {changed} visible pixels"
        print(f"Visible body pixels changed by repair: {changed}")


if __name__ == "__main__":
    project = Path(__file__).resolve().parents[1]
    default_binary = project.parents[1] / "release/Dust-Circuit-Online/Windows/DustCircuit.exe"
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--exe", type=Path, default=default_binary)
    binary = parser.parse_args().exe.resolve()
    name = "Crash-" + uuid4().hex[:8]
    profile = project / "Saved/QAProfiles" / name
    profile.mkdir(parents=True)
    out = profile / "Saved/Playtests" / name
    print(out, flush=True)
    subprocess.run([
        str(binary), "-CircuitCollisionCheck", f"-CircuitPlaytest={name}", "-CircuitTestFormat=1",
        "-CircuitArena=WhiteoutRelay", "-CircuitSeed=7163", "-d3d11", "-unattended", "-RenderOffScreen",
        "-windowed", "-ForceRes", "-ResX=1280", "-ResY=720", "-NoSplash", "-NoVSync",
        f"-UserDir={profile.as_posix()}/",
    ], cwd=binary.parent, check=True, timeout=140)
    verify(out)
