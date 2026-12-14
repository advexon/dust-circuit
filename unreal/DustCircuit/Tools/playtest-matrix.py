"""Exercise all 24 packaged district/format combinations and both mountain rally locations."""
import argparse
from concurrent.futures import FIRST_COMPLETED, ThreadPoolExecutor, wait
from contextlib import contextmanager
import errno
import os
import time
import hashlib
import importlib.util
import json
from pathlib import Path
import shutil
import traceback

from PIL import Image, ImageChops

PROJECT = Path(__file__).resolve().parents[1]
GAME = PROJECT.parents[1]
spec = importlib.util.spec_from_file_location("playtest_windows", Path(__file__).with_name("playtest-windows.py"))
playtest = importlib.util.module_from_spec(spec)
spec.loader.exec_module(playtest)

DISTRICTS = ("CinderBasin", "WhiteoutRelay", "TidebreakPort", "EmberCaldera", "Terrain001", "Terrain002", "OsmicRally", "SmallCircuit")
FORMATS = ("solo", "duos", "5v5")


def build_signature(binary):
    files = (binary, binary.parent / "DustCircuit/Binaries/Win64/DustCircuit-Win64-Shipping.exe",
             binary.parent / "DustCircuit/Content/Paks/DustCircuit-Windows.utoc")
    signature = hashlib.sha256()
    for file in files:
        with file.open("rb") as stream:
            signature.update(hashlib.file_digest(stream, "sha256").digest())
    return signature.hexdigest()


def trials():
    mountains = [("Terrain001","solo",9421), ("Terrain002","solo",9422),
                 ("Terrain001","solo",9432), ("Terrain002","solo",9433)]
    early = {("CinderBasin","solo"), ("WhiteoutRelay","duos"), ("TidebreakPort","5v5"),
             ("EmberCaldera","solo"), ("OsmicRally","duos"), ("SmallCircuit","5v5")}
    remaining = [(arena, mode, 28700 + 100*i + j) for j,mode in enumerate(FORMATS)
                 for i,arena in enumerate(DISTRICTS) if mode != "solo" or arena not in ("Terrain001","Terrain002")]
    # Exercise the two tight mountain starts before the rest of the matrix.
    hill_starts = [("Terrain002","duos",29201), ("Terrain001","duos",29101)]
    return hill_starts + mountains + sorted((trial for trial in remaining if trial not in hill_starts),
                                             key=lambda trial: trial[:2] not in early)


def label(trial):
    return "-".join(str(value) for value in trial)


def check_screen_motion(report_dir):
    """Check the actual 1080p HUD regions, ignoring movement elsewhere on screen."""
    def changed(first, second, region):
        with Image.open(report_dir / (first + ".png")) as a, Image.open(report_dir / (second + ".png")) as b:
            assert a.size == b.size == (1920, 1080)
            delta = ImageChops.difference(a.crop(region).convert("RGB"), b.crop(region).convert("RGB"))
            return sum(delta.convert("L").histogram()[20:])

    # The strip runs along the upper edge of the 59-unit deployment footer.
    rail = changed("grid-loading", "grid-loading-late", (78, 986, 1842, 997))
    dial = changed("minimap-local", "minimap-wide", (1450, 610, 1918, 1080))
    assert rail > 30, "Deployment activity indicator did not move"
    assert dial > 1000, "Minimap views look identical"
    frames = report_dir.parents[1] / "LoadingFrames.txt"
    paints = [int(line) for line in frames.read_text(encoding="utf-8-sig").splitlines()]
    assert len(paints) >= 2 and min(paints[:2]) > 1, ("Loading screen failed to animate", paints)
    match = json.loads((report_dir / "match.json").read_text(encoding="utf-8-sig"))
    assert match["localTrailSegments"] > 0, "Viewed vehicle generated no tire marks"
    return {"paintCounts": paints, "railPixelsChanged": rail, "dialPixelsChanged": dial}


def archive(report_dir, destination, result):
    if not report_dir.is_dir():
        return
    destination.mkdir(exist_ok=True)
    result["profile"] = str(report_dir)
    for name in ("match.json", "briefing.json", "result-action.json", "career.json"):
        source = report_dir / name
        if source.is_file():
            shutil.copy2(source, destination / name)
    if not (report_dir / "match.json").is_file():
        return
    report = json.loads((report_dir / "match.json").read_text())
    cars = report["standings"]
    result.update(winner=report["winner"], seconds=round(report["matchSeconds"], 2),
                  driverEliminations=sum(c["kills"] for c in cars),
                  stormKnockouts=sum(e["by"] == "Storm" for e in report["eliminations"]),
                  rallyVisitors=sum(c["reachedRally"] for c in cars),
                  rallyBoxesBroken=sum(c["rallyBoxesBroken"] for c in cars), rally=report["supplyRally"],
                  contestSeconds=round(report["rallyContestedSeconds"], 2),
                  finalDuelStart=round(report["finalPairAt"], 2), finalDuelHit=round(report["finalPairCombatAt"], 2),
                  lastHit=round(report["lastCombatAt"], 2), gridSpan=round(report["spawnSpanM"], 1),
                  surgeWarning=round(report["duelWarningAt"], 2), surgeStarted=round(report["duelSurgeAt"], 2),
                  stormScheduleSeconds=round(report["stormScheduleSeconds"], 2))
    for scene in ("menu", "grid-loading", "grid-loading-late", "grid-reveal", "drive", "boost",
                  "minimap-local", "minimap-wide", "minimap-storm", "minimap-spectator",
                  "rally", "surge", "atlas", "result", "replay"):
        source = report_dir / (scene + ".png")
        if source.is_file():
            with Image.open(source) as image:
                image.thumbnail((960,540))
                image.convert("RGB").save(destination / (scene + ".jpg"), quality=84)


@contextmanager
def rendering_slot():
    """Share the four offscreen test slots between simultaneous Windows suites."""
    if os.name != "nt":
        yield
        return
    import msvcrt

    # Process-local worker limits alone do not protect the GPU when separate
    # builds are checked at once. Byte locks are released on process exit.
    slots = PROJECT / "Saved/QAProfiles/render-slots.lock"
    slots.parent.mkdir(exist_ok=True, parents=True)
    with slots.open("a+b") as lock:
        while True:
            for offset in range(4):
                lock.seek(offset)
                try:
                    msvcrt.locking(lock.fileno(), msvcrt.LK_NBLCK, 1)
                except OSError as error:
                    if error.errno not in (errno.EACCES, errno.EAGAIN, errno.EDEADLK):
                        raise
                    continue
                try:
                    yield
                finally:
                    lock.seek(offset)
                    msvcrt.locking(lock.fileno(), msvcrt.LK_UNLCK, 1)
                return
            time.sleep(.25)


def one(binary, folder, trial):
    with rendering_slot():
        return run_match(binary, folder, trial)


def run_match(binary, folder, trial):
    arena, mode, seed = trial
    name = label(trial)
    print("START", name, flush=True)
    profiles = PROJECT / "Saved/QAProfiles"
    before = set(profiles.glob(f"{arena}-{seed}-*"))
    result = {"arena":arena, "mode":mode, "seed":seed, "passed":False}
    try:
        report_dir = playtest.run(seed, 1920, 1080, executable=binary, arena=arena, mode=mode, offscreen=True,
                                  renderer="d3d12", simulation_rate=3, verify_minimap=True, graphics="performance")
        result["hud"] = check_screen_motion(report_dir)
        result["passed"] = True
    except Exception:
        result["error"] = traceback.format_exc()
        print(name, result["error"], flush=True)
        created = set(profiles.glob(f"{arena}-{seed}-*")) - before
        if len(created) != 1:
            return result
        profile = created.pop()
        report_dir = profile / "Saved/Playtests" / profile.name
    archive(report_dir, folder / name, result)
    return result


def run_suite(binary, folder, workers, worker_limit=None, representative=False):
    folder.mkdir(parents=True, exist_ok=True)
    index = folder / "suite.json"
    signature = build_signature(binary)
    state = json.loads(index.read_text()) if index.is_file() else {"build":signature, "matches":{}}
    if state["build"] != signature:
        raise ValueError("The output contains results for a different Windows build. Use a fresh output directory.")
    cases = trials()
    if representative:
        cases = [("Terrain002","duos",29201),("Terrain001","duos",29101),
                 ("WhiteoutRelay","duos",28801),("CinderBasin","solo",28700),
                 ("TidebreakPort","5v5",28902),("EmberCaldera","solo",29000),
                 ("OsmicRally","duos",29301),("SmallCircuit","5v5",29402)]
    pending = [trial for trial in cases if not state["matches"].get(label(trial), {}).get("passed")]
    with ThreadPoolExecutor(max_workers=workers) as pool:
        tasks = {}
        while pending or tasks:
            capacity = workers
            if worker_limit and worker_limit.is_file():
                capacity = max(1,min(workers,int(worker_limit.read_text().strip())))
            while pending and len(tasks) < capacity:
                trial = pending.pop(0)
                tasks[pool.submit(one, binary, folder, trial)] = label(trial)
            completed, _ = wait(tasks, timeout=2, return_when=FIRST_COMPLETED)
            for task in completed:
                name = tasks.pop(task)
                row = task.result()
                state["matches"][name] = row
                temporary = index.with_suffix(".tmp")
                temporary.write_text(json.dumps(state, indent=2), encoding="utf-8")
                temporary.replace(index)
                print("MATCH", json.dumps({key:value for key,value in row.items() if key not in ("profile","error")}), flush=True)
    return all(state["matches"][label(trial)]["passed"] for trial in cases)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--exe", type=Path, default=GAME / "release/Dust-Circuit-Online/Windows/DustCircuit.exe")
    parser.add_argument("--output", type=Path, default=GAME / "output/professional-update/matches-release")
    parser.add_argument("--workers", type=int, choices=(1,2,3,4), default=1,
                        help="Concurrent regression instances. Use a single separate real-time run to benchmark frame rates.")
    parser.add_argument("--worker-limit", type=Path, help="Optional file containing a lower worker cap while the GPU is shared.")
    parser.add_argument("--representative", action="store_true", help="Play one full match per district across all three formats")
    args = parser.parse_args()
    raise SystemExit(0 if run_suite(args.exe.resolve(), args.output.resolve(), args.workers, args.worker_limit, args.representative) else 1)
