"""Check gamepad menu navigation and saved player settings across two packaged game launches."""
import argparse
import json
import subprocess
import uuid
from pathlib import Path

project=Path(__file__).resolve().parents[1]
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument("--exe",type=Path,default=project.parents[1]/"release/Dust-Circuit-Online/Windows/DustCircuit.exe")
args=parser.parse_args()
exe=args.exe.resolve(strict=True)
profile=project/"Saved/QAProfiles"/("preferences-"+uuid.uuid4().hex[:10])
profile.mkdir(parents=True)
flags=["-RenderOffScreen","-windowed","-ForceRes","-ResX=1280","-ResY=720","-unattended","-nosplash","-d3d12",f"-UserDir={profile.as_posix()}/"]
out=profile/"Saved/Playtests/Preferences"
print(f"Evidence {out}",flush=True)
for file,extra in [("apply",[]),("reload",["-CircuitPreferencesReload"])]:
    subprocess.run([str(exe),*flags,"-CircuitPreferencesCheck",*extra],cwd=exe.parent,check=True,timeout=90)
    result=json.loads((out/(file+".json")).read_text(encoding="utf8"))
    assert all(result[k] for k in ("menuControls","openedWithController","resumed","contrast")),result
    assert result["music"]=="60%" and result["volume"]=="90%" and result["shake"]=="Reduced" and result["impactScale"]==.5,result
    assert result["frameLimit"]=="30 FPS",result
    print(file,result,flush=True)


subprocess.run([str(exe),*flags,"-CircuitControllerDriveCheck"],cwd=exe.parent,check=True,timeout=90)
drive=json.loads((out/"drive.json").read_text(encoding="utf8"))
assert drive["metres"]>10 and drive["turned"] and drive["standardShots"]>0,drive
assert drive["boxes"]>0 and drive["mapOpened"] and drive["mapClosed"],drive
print("drive",drive,flush=True)
