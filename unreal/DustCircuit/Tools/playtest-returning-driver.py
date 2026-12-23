"""Relaunch a completed test profile from a fresh Windows install and verify its next career result."""
import argparse
import configparser
import json
import subprocess
from pathlib import Path
from uuid import uuid4

PROJECT = Path(__file__).resolve().parents[1]


def records(profile):
    settings = configparser.RawConfigParser(strict=False)
    settings.read(profile / "Saved/Config/Windows/GameUserSettings.ini", encoding="utf-8-sig")
    return {s: {k: settings.getint(s,k,fallback=0) for k in ("Finishes","Wins","BestEliminations")}
            for s in settings.sections() if s.startswith("DustCircuit.Driver.")}


def run(exe, profile, mode, seed):
    if profile.parent != (PROJECT / "Saved/QAProfiles").resolve():
        raise ValueError("Select a dedicated packaged playtest profile")
    before = records(profile)
    format_id = ("solo","duos","5v5").index(mode)
    section = "DustCircuit.Driver." + ("Solo","Duos","FiveVsFive")[format_id]
    if before.get(section,{}).get("Finishes",0) < 1:
        raise ValueError("This test requires a completed result in the selected format in the profile")
    had_career = "[DustCircuit.Career]" in (profile / "Saved/Config/Windows/GameUserSettings.ini").read_text(encoding="utf-8-sig")
    run_id = "ReturningDriver-" + uuid4().hex[:8]
    subprocess.run([str(exe), "-RenderOffScreen","-windowed","-ForceRes","-ResX=1920","-ResY=1080",
                    "-unattended","-NoSplash","-NoVSync","-CircuitTestRate=1",f"-CircuitTestFormat={format_id}",
                    "-CircuitArena=Terrain001",f"-CircuitSeed={seed}","-CircuitBriefingCheck",
                    "-CircuitProfileResolution","-CircuitQuality=0","-CircuitPlaytest="+run_id,
                    "-UserDir="+profile.as_posix()+"/"], cwd=exe.parent, check=True, timeout=420)
    folder = profile / "Saved/Playtests" / run_id
    result = json.loads((folder / "match.json").read_text(encoding="utf-8-sig"))
    mine = result["standings"][0]
    after = records(profile)
    expected = {**before, section:{"Finishes":before[section]["Finishes"]+1,
                                  "Wins":before[section]["Wins"]+int(mine["team"]==result["winningTeam"]),
                                  "BestEliminations":max(before[section]["BestEliminations"],mine["kills"])}}
    assert result["map"]=="Terrain001" and result["format"]==format_id and result["entrants"]==10 and result["teamsAlive"]==1
    assert result["verifiedRoadRoutes"]==49 and result["viewport"]=="X=1920 Y=1080" and result["simulationRate"]==1
    assert result["graphicsPreset"]=="Performance" and result["frameTiming"]["frames"]>100
    assert after == expected, (before, after, expected)
    ini = configparser.RawConfigParser(strict=False)
    ini.read(profile / "Saved/Config/Windows/GameUserSettings.ini", encoding="utf-8-sig")
    assert ini.getint("DustCircuit.Career", "Xp") == result["xpAfter"] == result["xpBefore"]+result["awardTotal"]
    if not had_career:
        # A profile from before 0.24 starts with credit for its recorded finishes and wins.
        assert result["xpBefore"] == sum(180*r["Finishes"]+220*r["Wins"] for r in before.values()), result["xpBefore"]
    (folder / "returning-driver.json").write_text(json.dumps({"before":before,"after":after},indent=2),encoding="utf8")
    print(folder,flush=True)
    print(json.dumps(result["frameTiming"],indent=2))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--exe",type=Path,required=True)
    parser.add_argument("--profile",type=Path,required=True)
    parser.add_argument("--mode",choices=("solo","duos","5v5"),default="solo")
    parser.add_argument("--seed",type=int,default=9432)
    args = parser.parse_args()
    run(args.exe.resolve(strict=True),args.profile.resolve(strict=True),args.mode,args.seed)

