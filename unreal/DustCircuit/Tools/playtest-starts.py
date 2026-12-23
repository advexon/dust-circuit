"""Deal many random grids in every packaged district and check that starting points really vary."""
import argparse
from concurrent.futures import ThreadPoolExecutor
import json
import math
from pathlib import Path
import statistics
import subprocess
from uuid import uuid4

DISTRICTS = ("CinderBasin", "WhiteoutRelay", "TidebreakPort", "EmberCaldera", "Terrain001", "Terrain002", "OsmicRally", "SmallCircuit")
SIZES = (1, 2, 5)


def run(binary, arena, matches, seed):
    root = Path(__file__).resolve().parents[1]
    name = f"starts-{arena}-{uuid4().hex[:6]}"
    profile = root / "Saved/QAProfiles" / name
    profile.mkdir(parents=True)
    subprocess.run([str(binary), "-RenderOffScreen", "-windowed", "-ForceRes", "-ResX=640", "-ResY=360", "-NoSplash",
                    "-unattended", "-nosound", f"-CircuitPlaytest={name}", f"-CircuitSeed={seed}", f"-CircuitArena={arena}",
                    f"-CircuitStartCheck={matches}", f"-UserDir={profile.as_posix()}/"], cwd=binary.parent, check=True, timeout=300)
    return arena, json.loads((profile / "Saved/Playtests" / name / "starts.json").read_text(encoding="utf-8"))


def check(arena, report):
    radius, summary = report["radiusM"], {}
    mountain = arena.startswith("Terrain")
    for mode, size in enumerate(SIZES):
        rows = [r for r in report["matches"] if r["format"] == mode]
        made = [r for r in rows if r["made"]]
        assert len(made) == len(rows), f"{arena} team size {size}: {len(rows)-len(made)} of {len(rows)} grids failed"
        starts, rival, friend = [], math.inf, 0.
        for row in made:
            cars = [tuple(row["slots"][3*i:3*i+2]) for i in range(10)]
            assert len(row["slots"]) == 30 and max(math.hypot(*c) for c in cars) < radius, (arena, row)
            for i in range(10):
                for k in range(i):
                    gap = math.dist(cars[i], cars[k])
                    assert gap > 7, (arena, size, gap)
                    if i//size != k//size: rival = min(rival, gap)
                    elif not (mountain and size == 5) and arena not in ("OsmicRally", "SmallCircuit"): friend = max(friend, gap)
            starts.append(cars[0])
        # The driver must not reappear beside where they began the previous match.
        hops = [math.dist(a, b) for a, b in zip(starts, starts[1:])]
        distinct = len({(round(x/20), round(y/20)) for x, y in starts})
        # Every part of the map comes up, not one favoured side.
        sectors = len({int((math.atan2(y, x)+math.pi)/(math.pi/4)) % 8 for x, y in starts})
        summary[size] = dict(grids=len(rows), distinct=distinct, sectors=sectors, minHop=round(min(hops)),
                             medianHop=round(statistics.median(hops)), nearestRival=round(rival, 1), widestSquad=round(friend),
                             finals=len({(round(r["finalX"]), round(r["finalY"])) for r in made}),
                             slowestMs=round(max(r["ms"] for r in rows)))
        assert min(hops) > radius*(.1 if mountain else .15), (arena, size, min(hops))
        assert distinct >= len(rows)*(.45 if mountain else .6), (arena, size, distinct)
        assert sectors >= (4 if mountain else 7), (arena, size, sectors)
        assert rival > (40 if arena in ("OsmicRally", "SmallCircuit") else 80), (arena, size, rival)
    return summary


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--exe", type=Path, required=True)
    parser.add_argument("--matches", type=int, default=60, help="Grids per format in each district")
    parser.add_argument("--seed", type=int, default=5150)
    parser.add_argument("--output", type=Path)
    args = parser.parse_args()
    failed = []
    results = {}
    with ThreadPoolExecutor(3) as pool:
        for arena, report in pool.map(lambda a: run(args.exe.resolve(), a, args.matches, args.seed), DISTRICTS):
            if args.output:
                args.output.mkdir(parents=True, exist_ok=True)
                (args.output / f"{arena}.json").write_text(json.dumps(report), encoding="utf-8")
            try:
                results[arena] = check(arena, report)
                print(arena, json.dumps(results[arena]), flush=True)
            except AssertionError as error:
                failed.append(arena)
                print("FAILED", arena, error, flush=True)
    assert not failed, failed
