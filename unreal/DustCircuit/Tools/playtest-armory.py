"""Exercise loot, all four fitted weapons, actual muzzle sockets and rack depletion on a private render profile."""
import argparse
import json
from pathlib import Path
import subprocess
from uuid import uuid4

from PIL import Image

project = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--exe", type=Path, default=project.parents[1]/"release/Dust-Circuit-PC/Windows/DustCircuit.exe")
args = parser.parse_args()
run_id = "Armory-" + uuid4().hex[:8]
profile = project/"Saved/QAProfiles"/run_id
profile.mkdir(parents=True)
exe = args.exe.resolve(strict=True)
subprocess.run([str(exe), "-CircuitArmoryCheck", f"-CircuitPlaytest={run_id}",
                "-CircuitArena=CinderBasin", "-CircuitSeed=2812", "-windowed", "-ForceRes",
                "-ResX=1920", "-ResY=1080", "-d3d12", "-NoVSync", "-NoSplash", "-RenderOffScreen",
                "-unattended", f"-UserDir={profile.as_posix()}/"], cwd=exe.parent, timeout=120, check=True)
folder = profile/"Saved/Playtests"/run_id
data = json.loads((folder/"armory.json").read_text(encoding="utf-8-sig"))
assert all(data[field] for field in ("pickedAndFitted","selectionAndDiscard","depletedRackCleared","lastShotAndDiscardRecoil","lateShotRestoredAndCleared")), data
assert data["visibleWeaponKinds"]==15 and data["visibleWeaponKicks"]==7 and data["shots"]==6 and data["restoredWeaponKicks"]==1 and data["unresolvedWeaponKicks"]==0, data
for name in ("equipped-chase","roof-hardware","primary-flash","scatter-flash","missile-launch","empty-rack"):
    with Image.open(folder/(name+".png")) as shot:
        assert shot.size==(1920,1080), name
print(folder)
print(json.dumps(data,indent=2))
