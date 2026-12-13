"""Check real mouse-axis input, camera pitch and HUD captures in an isolated packaged game."""
import argparse
import json
from pathlib import Path
import subprocess
import uuid

PROJECT = Path(__file__).resolve().parents[1]
DEFAULT_EXE = PROJECT.parents[1] / "release/Dust-Circuit-PC/Windows/DustCircuit.exe"


def verify(folder, venue):
    data = json.loads((folder / "look.json").read_text(encoding="utf-8-sig"))
    assert data["venue"] == venue and data["alive"], data
    for name in ("normal", "up", "down", "hood", "hoodUp", "hoodDown"):
        image = folder / f"{name}.png"
        assert image.stat().st_size > 1024 and image.read_bytes()[:8] == b"\x89PNG\r\n\x1a\n", image
    for base, up, down in (("normal", "up", "down"), ("hood", "hoodUp", "hoodDown")):
        camera = "BackCamera" if base == "normal" else "FrontCamera"
        assert all(data[k]["camera"].startswith(camera) for k in (base, up, down)), data
        # 180 counts up, then 400 down. Extra frames cannot add mouse movement.
        assert abs(data[up]["offset"] - 12.6) < .05, data
        assert abs(data[down]["offset"] + 15.4) < .05, data
        assert data[up]["pitch"] > data[base]["pitch"] + 3, data
        assert data[down]["pitch"] < data[base]["pitch"] - 3, data
    for name in ("chart", "chartMoved"):
        assert data[name]["chart"] and data[name]["cursor"], data
    assert not data["closed"]["chart"] and not data["closed"]["cursor"], data
    assert data["back"]["camera"].startswith("BackCamera"), data
    for name in ("normal", "reset", "chart", "chartMoved", "closed", "hood", "hoodReset", "back", "final"):
        assert abs(data[name]["offset"]) < .25, (name, data)
    assert abs(data["maxUp"]["offset"] - 30) < .25, data
    assert abs(data["maxDown"]["offset"] + 42) < .25, data
    print("Passed", venue, {k: round(data[k]["pitch"], 1)
                            for k in ("normal", "up", "down", "hood", "hoodUp", "hoodDown")}, flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--exe", type=Path, default=DEFAULT_EXE)
    parser.add_argument("--venue", type=int, choices=range(8), nargs="+", default=[0, 4])
    args = parser.parse_args()
    exe = args.exe.resolve(strict=True)
    for venue in args.venue:
        profile = PROJECT / "Saved/QAProfiles" / f"look-{venue}-{uuid.uuid4().hex[:10]}"
        profile.mkdir(parents=True)
        folder = profile / "Saved/Playtests/MouseLook"
        print("Evidence", folder, flush=True)
        subprocess.run([str(exe), "-RenderOffScreen", "-windowed", "-ForceRes", "-ResX=1920",
                        "-ResY=1080", "-unattended", "-nosplash", "-d3d12", "-nosound",
                        f"-UserDir={profile.as_posix()}/", "-CircuitLookCheck", f"-CircuitLookVenue={venue}"],
                       cwd=exe.parent, check=True, timeout=90)
        verify(folder, venue)


if __name__ == "__main__":
    main()
