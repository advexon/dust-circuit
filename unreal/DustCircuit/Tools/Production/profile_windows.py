"""Capture a Development build using engine memory reports and offline Unreal Insights timing exports."""
import argparse
import json
from pathlib import Path
import shutil
import subprocess
from uuid import uuid4

PROJECT = Path(__file__).resolve().parents[2]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("build", type=Path)
parser.add_argument("output", type=Path)
parser.add_argument("scratch", type=Path, help="A dedicated writable directory without spaces for Insights exports")
parser.add_argument("--engine", type=Path, default=Path("D:/Program Files/Epic Games/UE_5.5"))
args = parser.parse_args()
build = args.build.resolve(strict=True)
verifier = args.engine / "Engine/Binaries/Win64/UnrealInsights.exe"
out = args.output.resolve()
out.mkdir(exist_ok=True, parents=True)
scratch = args.scratch.resolve() / ("Trace-" + uuid4().hex[:10])
scratch.mkdir(parents=True)
profile = scratch / "Profile"
profile.mkdir()
name = "DevelopmentProbe"
trace = scratch / "Depot.utrace"
subprocess.run([str(build), "-CircuitPlaytest=" + name, "-CircuitProfileCapture", "-CircuitSeed=79741",
                "-CircuitArena=CinderBasin", "-CircuitTestRate=3", "-CircuitQuality=0", "-CircuitProfileResolution",
                "-d3d12", "-RenderOffScreen", "-windowed", "-ForceRes", "-ResX=1920", "-ResY=1080", "-NoVSync",
                "-unattended", "-NoSplash", "-trace=default,cpu,gpu,frame,bookmark,counters",
                "-tracefile=" + trace.as_posix(), "-statnamedevents", f"-UserDir={profile.as_posix()}/"],
               cwd=build.parent, check=True, timeout=360)
assert trace.stat().st_size > 10000, trace
match = profile / f"Saved/Playtests/{name}/match.json"
result = json.loads(match.read_text(encoding="utf-8-sig"))
assert result["teamsAlive"] == 1 and len(result["standings"]) == 10
shutil.copyfile(match, out / "development-match.json")
reports = list(profile.rglob("*.memreport"))
assert reports, profile
shutil.copyfile(max(reports, key=lambda p:p.stat().st_size), out / "Depot.memreport")
commands = scratch / "export.rsp"
commands.write_text(f'TimingInsights.ExportThreads "{(scratch/"threads.csv").as_posix()}"\n'
                    f'TimingInsights.ExportTimerStatistics "{(scratch/"timers.csv").as_posix()}"\n', encoding="utf-8")
subprocess.run([str(verifier), "-OpenTraceFile=" + trace.as_posix(), "-AutoQuit", "-NoUI", "-unattended",
                "-ABSLOG=" + (scratch / "Insights.log").as_posix(), "-ExecOnAnalysisCompleteCmd=@=" + commands.as_posix()],
               check=True, timeout=110, creationflags=subprocess.CREATE_NO_WINDOW)
for table in ("threads.csv", "timers.csv"):
    source = scratch / table
    assert source.stat().st_size > 100, table
    shutil.copyfile(source, out / table)
(out / "trace.json").write_text(json.dumps({"trace":str(trace), "bytes":trace.stat().st_size,
                 "map":"CinderBasin", "captureEndGameSeconds":18, "developmentMatchSeconds":result["matchSeconds"],
                 "exported":["timers.csv","threads.csv","Depot.memreport"]}, indent=2), encoding="utf8")
print("Exported", trace, "to", out)
