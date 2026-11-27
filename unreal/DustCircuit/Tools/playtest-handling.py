"""Measure coasting, handbrake rotation and airborne rolling loss on a real Chaos buggy."""
import argparse
import json
from pathlib import Path
import subprocess
from uuid import uuid4


def verify(report):
    rows = report["trials"]
    assert len(rows) == 7
    for row in rows:
        assert 36 < row["entryKmh"] < 58, row
    packed, snow = {}, {}
    for row in rows[:4]:
        dest = snow if row["surface"] == "loose snow" else packed
        dest[row["direction"]] = row
    for direction in (1, -1):
        assert packed[direction]["meanRollingResistanceMps2"] < .12
        assert snow[direction]["meanRollingResistanceMps2"] > .35
    def coast_loss(table):
        return sum(r["entryKmh"]-r["exitKmh"] for r in table.values())/len(table)
    assert coast_loss(snow) > coast_loss(packed) + 1.2, (coast_loss(packed),coast_loss(snow))
    rolling, sliding, airborne = rows[4:]
    assert rolling["peakRearSlide"] == 0
    assert sliding["minRearGripScale"] < sliding["minFrontGripScale"] * .78, sliding
    assert sliding["releaseStartRearSlide"] > .5 and sliding["endRearSlide"] < .04
    assert sliding["peakSideslipDegrees"] > rolling["peakSideslipDegrees"] + 2, (rolling,sliding)
    assert airborne["meanRollingResistanceMps2"] < .01, airborne


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--exe", required=True, type=Path)
    parser.add_argument("--fixed-hz", type=int, choices=(30, 60, 120),
                        help="Repeat at a fixed simulation tick rate to check frame-rate sensitivity")
    args = parser.parse_args()
    project = Path(__file__).resolve().parents[1]
    binary = args.exe.resolve(strict=True)
    name = "Handling-"+uuid4().hex[:8]
    profile = project/"Saved"/"QAProfiles"/name
    profile.mkdir(parents=True)
    output = profile/"Saved"/"Playtests"/name/"handling.json"
    print(output, flush=True)
    command = [str(binary)]
    if binary.name.lower().startswith("unrealeditor"):
        command += [str(project/"DustCircuit.uproject"), "-game"]
    command += ["-CircuitHandlingCheck",f"-CircuitPlaytest={name}","-CircuitArena=WhiteoutRelay",
                "-CircuitSeed=7163","-d3d11","-RenderOffScreen","-windowed","-ResX=960","-ResY=540",
                "-unattended","-NoSplash","-NoVSync",f"-UserDir={profile.as_posix()}/"]
    if args.fixed_hz:
        if binary.name.lower().startswith("unrealeditor"):
            command += ["-UseFixedTimeStep", f"-FPS={args.fixed_hz}"]
        else:
            # Shipping ignores the development-only -FPS override. Configure only
            # this test profile so both render and game time use the requested step.
            engine_ini=profile/"Saved/Config/Windows/Engine.ini"
            engine_ini.parent.mkdir(parents=True, exist_ok=True)
            engine_ini.write_text(f"[/Script/Engine.Engine]\nbUseFixedFrameRate=True\nFixedFrameRate={args.fixed_hz}\n",encoding="utf-8")
    subprocess.run(command, cwd=binary.parent, timeout=120, check=True)
    data=json.loads(output.read_text(encoding="utf-8"))
    verify(data)
    if args.fixed_hz:
        for row in data["trials"]:
            age=row["coastSeconds"]+1
            end=1.45 if row["maneuver"]=="airborne" else 3.0
            assert abs(age*args.fixed_hz-round(age*args.fixed_hz))<.002 and age<end+1/args.fixed_hz+.0001, (args.fixed_hz,age)
    print(json.dumps(data,indent=2))
