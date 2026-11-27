"""Drive the packaged options menu through the full preset cycle using a fresh private profile."""
import argparse
import json
from pathlib import Path
import shutil
import subprocess
from uuid import uuid4

project = Path(__file__).resolve().parents[2]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("game", type=Path)
parser.add_argument("output", type=Path)
args = parser.parse_args()
game = args.game.resolve(strict=True)
profile = project / "Saved/QAProfiles" / ("Graphics-" + uuid4().hex[:10])
profile.mkdir(parents=True)
subprocess.run([str(game), "-CircuitMenuCheck", "-CircuitAllTiersCheck", "-RenderOffScreen", "-d3d12",
                "-windowed", "-ForceRes", "-ResX=1280", "-ResY=720", "-NoSplash", "-unattended",
                f"-UserDir={profile.as_posix()}/"], cwd=game.parent, timeout=160, check=True)
evidence = profile / "Saved/Playtests/MenuCheck/tiers.json"
rows = json.loads(evidence.read_text(encoding="utf-8-sig"))["cycle"]
assert [row["preset"] for row in rows] == ["Medium", "High", "Ultra", "Cinematic", "Low", "Medium"], rows
for row, expected in zip(rows, [1, 2, 3, 4, 0, 1]):
    assert row["inOptions"] and all(row[key] == expected for key in ("effects", "viewDistance", "foliage", "shadows")), row
args.output.parent.mkdir(parents=True, exist_ok=True)
shutil.copyfile(evidence, args.output)
print(args.output.resolve())
