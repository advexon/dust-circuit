"""Drive the packaged buggy down the same freight lane with and without boost."""
import argparse
import json
from pathlib import Path
import subprocess
from uuid import uuid4
from PIL import Image

def verify(report):
    regular, keys, pad, slide=report["trials"]
    assert [t["control"] for t in report["trials"]]==["throttle","Shift","L3","drift"]
    assert regular["spent"]==0 and regular["endCharge"]==100
    assert keys["speedKmh"]>regular["speedKmh"]+8 and keys["boostSeconds"]>1,keys
    assert keys["peakIntake"]>.01 and report["jetFrames"]>8
    assert pad["lockedAtEmpty"] and not pad["endLocked"] and pad["endCharge"]>=25,pad
    # The rolling start can earn one frame of road charge before L3 arrives.
    assert 25<=pad["chargeAtActivation"]<=25+8/report["requestedHz"]+.01,pad
    assert abs(pad["spent"]-pad["chargeAtActivation"])<.01 and pad["fromRoad"]>=25,pad
    assert slide["fromDrift"]>0 and slide["spent"]==0,slide
    for run in report["trials"]:
        assert not run["endActive"] and not run["pushedWithHandbrake"],run
        expected=run["startingCharge"]-run["spent"]+run["fromRoad"]+run["fromDrift"]
        assert 0<=run["endCharge"]<=100 and abs(expected-run["endCharge"])<.1,run

def run(binary,folder,hz):
    name="Boost-"+uuid4().hex[:8]
    profile=Path(__file__).resolve().parents[1]/"Saved/QAProfiles"/name
    ini=profile/"Saved/Config/Windows/Engine.ini"
    ini.parent.mkdir(parents=True)
    ini.write_text(f"[/Script/Engine.Engine]\nbUseFixedFrameRate=True\nFixedFrameRate={hz}\n",encoding="utf8")
    folder.mkdir(parents=True,exist_ok=True)
    evidence=profile/"Saved/Playtests"/name
    print(evidence,flush=True)
    subprocess.run([str(binary),"-CircuitBoostCheck",f"-CircuitPlaytest={name}","-CircuitArena=TidebreakPort",
                    "-CircuitSeed=7163","-d3d12","-RenderOffScreen","-windowed","-ForceRes","-ResX=1920","-ResY=1080",
                    "-unattended","-NoSplash","-NoVSync",f"-UserDir={profile.as_posix()}/"],
                   cwd=binary.parent,check=True,timeout=180)
    report=json.loads((evidence/"boost.json").read_text(encoding="utf8"))
    report["requestedHz"]=hz
    for shot in ("boosting","recharge","drift"):
        with Image.open(evidence/(shot+".png")) as image:
            assert image.size==(1920,1080)
            image.convert("RGB").save(folder/(shot+".jpg"),quality=94)
    (folder/"boost.json").write_text(json.dumps(report,indent=2),encoding="utf8")
    verify(report)
    print(json.dumps(report,indent=2))

if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--exe",type=Path,required=True)
    parser.add_argument("--output",type=Path,required=True)
    parser.add_argument("--fixed-hz",type=int,choices=(30,60,120),default=60)
    args=parser.parse_args()
    run(args.exe.resolve(strict=True),args.output,args.fixed_hz)
