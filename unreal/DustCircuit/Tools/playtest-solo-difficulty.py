"""Exercise the Solo selector and compare real bot decisions in matched-seed Windows races."""
import argparse
import configparser
from concurrent.futures import ThreadPoolExecutor
import hashlib
import importlib.util
import json
from pathlib import Path
import shutil
import subprocess
from uuid import uuid4

from PIL import Image

PROJECT = Path(__file__).resolve().parents[1]
GAME = PROJECT.parents[1]
spec = importlib.util.spec_from_file_location("playtest_windows", Path(__file__).with_name("playtest-windows.py"))
windows = importlib.util.module_from_spec(spec)
spec.loader.exec_module(windows)
LEVELS = ("Easy", "Medium", "Hard")
# Authored reaction gates and decision interval bounds in simulation seconds.
BEHAVIOR = {"Easy": (.18, .25, .82), "Medium": (.09, .15, .28), "Hard": (.065, .10, .14)}


def read(path):
    return json.loads(path.read_text(encoding="utf-8-sig"))


def save_menu_shot(source, target, size):
    with Image.open(source) as shot:
        assert shot.size == size, (source, shot.size)
        shot.convert("RGB").save(target, quality=90)


def check_menu(exe, out):
    profile = PROJECT / "Saved/QAProfiles" / ("SoloBotMenu-" + uuid4().hex[:8])
    profile.mkdir(parents=True)
    out.mkdir(parents=True, exist_ok=True)
    for phase, size, captures in [
        ("apply", (1024, 768), ("default-medium", "easy", "hard-controller")),
        ("reload", (1920, 1080), ("reloaded-hard",))
    ]:
        run = "SoloBotMenu-" + phase
        flags = ["-CircuitBotMenuReload"] if phase == "reload" else []
        subprocess.run([str(exe), "-CircuitBotMenuCheck", "-CircuitBriefingCheck", "-CircuitArena=WhiteoutRelay",
                        "-CircuitPlaytest=" + run, *flags, "-RenderOffScreen", "-windowed", "-ForceRes",
                        f"-ResX={size[0]}", f"-ResY={size[1]}", "-d3d12", "-NoSplash", "-unattended",
                        f"-UserDir={profile.as_posix()}/"], cwd=exe.parent, check=True, timeout=90)
        evidence = profile / "Saved/Playtests" / run
        data = read(evidence / "menu-check.json")
        assert data["passed"] and data["selected"] == data["active"] == "Hard" and data["visibleChoices"] == 3, (phase, data)
        settings = configparser.RawConfigParser(strict=False)
        settings.read(profile / "Saved/Config/Windows/GameUserSettings.ini", encoding="utf-8-sig")
        assert settings["DustCircuit.Player"]["SoloBotDifficulty"] == "Hard", phase
        for capture in captures:
            save_menu_shot(evidence / (capture + ".png"), out / (capture + ".jpg"), size)
        shutil.copy2(evidence / "menu-check.json", out / (phase + ".json"))
    print("MENU passed: default, mouse, F, controller RB, both team formats and cold restart", flush=True)


def check_match(exe, out, mode, selected, seed):
    active = selected if mode == "solo" else "Medium"
    evidence = windows.run(seed, 1920, 1080, executable=exe, arena="WhiteoutRelay", offscreen=True,
                           renderer="d3d12", simulation_rate=3, graphics="performance", mode=mode,
                           bot_difficulty=selected)
    report = read(evidence / "match.json")
    assert report["selectedBotDifficulty"] == selected and report["activeBotDifficulty"] == active, (mode, selected)
    assert report["seed"] == seed and report["map"].endswith("WhiteoutRelay"), report["map"]
    driver, *bots = report["standings"]
    assert driver["botDecisions"] == driver["botFirstShots"] == 0 and len(bots) == 9
    decisions = sum(r["botDecisions"] for r in bots)
    total_delay = sum(r["botDecisionSeconds"] for r in bots)
    first_shots = sum(r["botFirstShots"] for r in bots)
    assert first_shots > 0 and all(r["botDecisions"] > 0 for r in bots)
    low, high, gate = BEHAVIOR[active]
    for bot in bots:
        mean = bot["botDecisionSeconds"] / bot["botDecisions"]
        assert low - .0001 <= mean <= high + .0001, (mode, active, bot["name"], mean)
        if bot["botFirstShots"]:
            assert bot["botMinFirstShotSeconds"] >= gate - .001, (bot["name"], active, gate, bot["botMinFirstShotSeconds"])
        else:
            assert bot["botMinFirstShotSeconds"] == -1
    fastest = min(r["botMinFirstShotSeconds"] for r in bots if r["botFirstShots"])
    result = dict(mode=mode, selected=selected, active=active, seed=seed, winner=report["winner"],
                  matchSeconds=round(report["matchSeconds"], 2), automatedDriverPlace=report["playerPlace"],
                  botDecisions=decisions, meanScheduledDecisionSeconds=round(total_delay / decisions, 4),
                  firstShotsAfterSight=first_shots, quickestFirstShotSeconds=round(fastest, 4),
                  meanFirstShotSeconds=round(sum(r["botFirstShotSeconds"] for r in bots) / first_shots, 4),
                  botShots=sum(r["shots"] for r in bots), botHits=sum(r["hits"] for r in bots),
                  botCrates=sum(r["boxesBroken"] for r in bots), killsByBots=sum(r["kills"] for r in bots),
                  botLootUses=sum(sum(i["used"] for i in r["inventory"][:3]) for r in bots))
    folder = out / f"{mode}-{selected.lower()}"
    folder.mkdir(parents=True, exist_ok=True)
    for file in ("match.json", "career.json"):
        shutil.copy2(evidence / file, folder / file)
    save_menu_shot(evidence / "result.png", folder / "result.jpg", (1920, 1080))
    print("MATCH " + json.dumps(result), flush=True)
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--exe", type=Path, required=True)
    parser.add_argument("--output", type=Path, default=GAME / "output/pc-0.9/difficulty")
    parser.add_argument("--seed", type=int, default=70391)
    parser.add_argument("--workers", type=int, choices=range(1, 5), default=2)
    group = parser.add_mutually_exclusive_group()
    group.add_argument("--menu-only", action="store_true")
    group.add_argument("--matches-only", action="store_true")
    args = parser.parse_args()
    exe = args.exe.resolve(strict=True)
    out = args.output.resolve()
    out.mkdir(parents=True, exist_ok=True)
    if not args.matches_only:
        check_menu(exe, out / "menu")
    if args.menu_only:
        return
    cases = [("solo", level) for level in LEVELS] + [("duos", "Hard"), ("5v5", "Easy")]
    with ThreadPoolExecutor(max_workers=args.workers) as pool:
        tasks = [pool.submit(check_match, exe, out, mode, level, args.seed) for mode, level in cases]
        results = [task.result() for task in tasks]
    solo = results[:3]
    assert solo[0]["meanScheduledDecisionSeconds"] > solo[1]["meanScheduledDecisionSeconds"] > solo[2]["meanScheduledDecisionSeconds"]
    assert solo[0]["quickestFirstShotSeconds"] > solo[1]["quickestFirstShotSeconds"] > solo[2]["quickestFirstShotSeconds"]
    with (exe.parent / "DustCircuit/Binaries/Win64/DustCircuit-Win64-Shipping.exe").open("rb") as file:
        sha = hashlib.file_digest(file, "sha256").hexdigest()
    summary = {"shippingSha256": sha, "map": "Whiteout Relay", "seed": args.seed, "matches": results}
    path = out / "matches.json"
    path.write_text(json.dumps(summary, indent=2) + "\n", encoding="utf-8")
    print("Verified " + str(path), flush=True)


if __name__ == "__main__":
    main()
