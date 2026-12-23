"""Run and verify one complete real-time match in the packaged Windows executable."""
import argparse
import configparser
import json
import math
from pathlib import Path
import subprocess
from uuid import uuid4

FORMATS = {"solo":0, "duos":1, "5v5":2}
GRAPHICS = {"low":"performance", "medium":"balanced", "ultra":"epic"}

def run(seed, width, height, executable=None, verify_player_loadout=False, arena="CinderBasin", offscreen=False, renderer=None, simulation_rate=1, verify_minimap=False, graphics=None, mode="solo", verify_surface=False, verify_combat=False, verify_damage=False, verify_squad=False, bot_difficulty=None):
    root = Path(__file__).resolve().parents[1]
    binary = (executable or (root.parents[1] / "release/Dust-Circuit-Online/Windows/DustCircuit.exe")).resolve()
    run_name = f"{arena}-{seed}-{uuid4().hex[:6]}"
    profile = root / "Saved/QAProfiles" / run_name
    profile.mkdir(parents=True)
    graphics = GRAPHICS.get(graphics, graphics)
    graphics_args = []
    if graphics:
        graphics_args.append("-CircuitProfileResolution")
        if graphics != "default":
            graphics_args.append(f"-CircuitQuality={['performance','balanced','high','epic','cinematic'].index(graphics)}")
    bot_args = [f"-CircuitBotDifficulty={bot_difficulty}"] if bot_difficulty else []
    subprocess.run([
        str(binary), *bot_args, *(["-CircuitSquadCheck"] if verify_squad else []), *(["-CircuitDamageCheck"] if verify_damage else []), *(["-CircuitMouseCheck"] if verify_combat else []), f"-CircuitTestFormat={FORMATS[mode]}", *(["-CircuitBriefingCheck"] if verify_minimap else []), *graphics_args, f"-CircuitTestRate={simulation_rate}", *(["-"+renderer] if renderer else []), *(["-RenderOffScreen"] if offscreen else []), "-windowed", "-ForceRes", f"-ResX={width}", f"-ResY={height}",
        "-NoSplash", "-unattended", "-NoVSync", f"-CircuitPlaytest={run_name}",
        f"-CircuitSeed={seed}", f"-CircuitArena={arena}", f"-UserDir={profile.as_posix()}/",
    ], cwd=binary.parent, check=True, timeout=360)
    output = profile / "Saved/Playtests" / run_name
    verify_report(output, profile, arena, mode, graphics, verify_minimap, verify_player_loadout, verify_surface, verify_combat, verify_damage, verify_squad)
    return output

def verify_report(output, profile, arena, mode, graphics=None, verify_minimap=False,
                  verify_player_loadout=False, verify_surface=False, verify_combat=False, verify_damage=False, verify_squad=False):
    report = json.loads((output / "match.json").read_text(encoding="utf-8"))
    if "replayFrames" in report:
        assert report["replayFrames"] > 2 and report["replayControls"], "Replay did not record or seek"
        assert (output / "replay.png").stat().st_size > 10000
    if verify_squad:
        assert mode != "solo" and report["squadCalls"] >= 2 and report["squadCancels"] >= 1 and report["wingmanRouteDecisions"] > 0, {k: report[k] for k in ("squadCalls","squadCancels","wingmanRouteDecisions")}
    cars = report["standings"]
    assert report["introShots"] == report["finaleShots"] == 1 and report["wreckShots"] <= 1, "Match shots did not play once each"
    settings=profile/"Saved/Config/Windows/GameUserSettings.ini"
    career=configparser.ConfigParser(interpolation=None,strict=False)
    career.read(settings,encoding="utf-8-sig")
    suffix={"solo":"Solo","duos":"Duos","5v5":"FiveVsFive"}[mode]
    section=career["DustCircuit.Driver."+suffix]
    expected={"Finishes":1,"Wins":int(cars[0]["teamPlace"]==1),"BestEliminations":cars[0]["kills"]}
    actual={field:section.getint(field) for field in expected}
    assert actual==expected, (mode,expected,actual)
    for alternate in ("Solo","Duos","FiveVsFive"):
        name="DustCircuit.Driver."+alternate
        if alternate!=suffix and career.has_section(name):
            assert career.getint(name,"Finishes",fallback=0)==0, "Wrong mode's career record was incremented"
    if "award" in report:
        # Recompute the whole award from the match facts instead of trusting the game's sum.
        me, teams = cars[0], len({c["teamPlace"] for c in cars})
        award = report["award"]
        base = {"Finish": 100, "Placement": round(180*(teams-me["teamPlace"])/(teams-1)),
                "Victory": 200*(me["teamPlace"] == 1), "Eliminations": 50*me["kills"],
                "Damage": min(250, int(me["damageDealt"]*.25)), "Crates": 5*min(20, me["boxesBroken"])}
        for label, xp in base.items():
            assert abs(award.get(label, 0)-xp) <= (label in ("Placement", "Damage")), (label, xp, award)
        rate = {"Easy bots": -.25, "Hard bots": .25}
        earned = sum(award.get(k, 0) for k in base)
        for label, share in rate.items():
            assert label not in award or abs(award[label]-share*earned) <= 1, award
        assert report["awardTotal"] == sum(award.values()) == report["xpAfter"]-report["xpBefore"], award
        assert (report["contractsCompleted"] > 0) == ("Contracts" in award)
        ladder = career["DustCircuit.Career"]
        assert ladder.getint("Xp") == report["xpAfter"]
        assert len({ladder.getint(f"Contract{i}") for i in range(3)}) == 3
        # The winner shot replaces the HUD on the very frame a match ends, so a lone hit on that frame has no marker.
        ended_on_it = me["hits"] == 1 and report["lastCombatAt"] == report["matchSeconds"]
        assert (report["strikesShown"] > 0) == (me["damageDealt"] > 0) or ended_on_it, (report["strikesShown"], me["damageDealt"])
        # One buggy can lose at most a full hull plus whatever its repairs put back.
        assert 0 <= me["damageDealt"] <= sum(100+100*sum(i["used"] for i in c["inventory"][3:]) for c in cars[1:])
        assert me["damageDealt"] >= me["kills"]*.1
    (output/"career.json").write_text(json.dumps({"section":section.name,**actual},indent=2),encoding="utf-8")
    size={"solo":1,"duos":2,"5v5":5}[mode]
    assert report["format"]==FORMATS[mode] and report["teamSize"]==size
    assert report["entrants"]==10 and len(cars)==10 and report["teamsAlive"]==1
    winners=[c for c in cars if c["alive"]]
    assert 1<=len(winners)<=size and len(winners)==report["survivors"]
    assert all(c["team"]==report["winningTeam"] and c["place"]==1 for c in winners)
    for team in range(10//size):
        members=[c for c in cars if c["team"]==team]
        assert len(members)==size and len({c["teamPlace"] for c in members})==1
    assert {c["teamPlace"] for c in cars}==set(range(1,10//size+1))
    assert sorted(e["place"] for e in report["eliminations"])==list(range(len(winners)+1,11))
    by_name={c["name"]:c for c in cars}
    environmental = {"Storm","Crash"}
    assert all(e["by"] in environmental or by_name[e["by"]]["team"]!=by_name[e["eliminated"]]["team"] for e in report["eliminations"])
    assert sum(car["kills"] for car in cars) == sum(e["by"] not in environmental for e in report["eliminations"])
    assert min(car["drivenMetres"] for car in cars) > 1
    for car in cars:
        earned=car["boostFromRoad"]+car["boostFromDrift"]+car["boostFromLoot"]
        assert 0<=car["boostLeft"]<=100 and car["boostSpent"]>=0
        assert abs(100+earned-car["boostSpent"]-car["boostLeft"])<.1, car
        assert 0<=car["wreckPickups"]<=car["salvageBreaks"]<=car["boxesBroken"]
        assert 0<=car["salvageBreaks"]-car["wreckPickups"]<=car["fullRackBreaks"]<=car["boxesBroken"]
        assert car["boostFromLoot"]<=15*(car["boxesBroken"]-car["salvageBreaks"])+.01
        assert abs(car["boostSeconds"]*100/2.3-car["boostSpent"])<.1
    stranded = [c["name"] for c in cars if c.get("recoveryAttempts", 0) >= 6 and c["drivenMetres"] < 30]
    assert not stranded, f"Repeated recovery without clearing the grid: {stranded}"
    assert report["map"].endswith(arena) and report["landmarks"] == 7
    courses={"Terrain001":(1650,500,42),"Terrain002":(1650,500,42),"OsmicRally":(390,400,30),"SmallCircuit":(285,300,30)}
    radius,grid_span,stops=courses.get(arena,(900,1000,25))
    assert report["placedAssets"] >= (28 if arena in courses else 450)
    assert report["spawnSpanM"] > grid_span and report["stockedStops"] >= stops, (report["spawnSpanM"],report["stockedStops"])
    assert max(c["drivenMetres"] for c in cars) > 300 and math.isclose(report["openingZoneRadiusM"], radius, abs_tol=.01)
    if arena in courses:
        assert sum(c["roadsideBoxesBroken"] for c in cars)>0, "No surveyed depot was looted"
        assert any(c["kills"] for c in cars), "The field was decided entirely by hazards"
        assert all(c["routedDecisions"]>0 for c in cars[1:]), "An AI driver never used the district road network"
    if arena in ("Terrain001","Terrain002"):
        junctions={"Terrain001":{"South Spur","Ridge Camp"},"Terrain002":{"Relay Yard","Summit Camp"}}
        assert report["supplyRally"] in junctions[arena]
        assert report["rallyCrates"]>=5, "The junction must have supplies on at least two approaching roads"
        rally=(report["rallyXM"],report["rallyYM"])
        starts=[(c["startXM"],c["startYM"]) for c in cars]
        gaps=[math.dist(p,q) for i,p in enumerate(starts) for q in starts[:i]]
        assert math.isclose(min(gaps),report["minGridGapM"],abs_tol=.5)
        assert min(gaps)>=(7 if size==2 else 20), "A starting buggy overlaps another approach"
        assert max(math.dist(p,rally) for p in starts)<800, "A driver deployed outside the approach network"
        assert len({tuple(round(v) for v in p) for p in starts})==10
        assert all(c["rallyBoxesBroken"]<=c["roadsideBoxesBroken"] for c in cars)
        assert sum(c["visibleTargetAcquisitions"] for c in cars[1:])>0, "Bots did not acquire a visible opponent"
        assert 0<=report["firstCombatAt"]<=report["lastCombatAt"]<=report["matchSeconds"]
        assert 0<=report["finalPairAt"]<=report["matchSeconds"]
        assert 0<=report["rallyContestedSeconds"]<=report["matchSeconds"]
    survivors = {c["name"]: c["team"] for c in cars}
    expected_warning = -1.
    for event in report["eliminations"]:
        del survivors[event["eliminated"]]
        if arena in ("Terrain001", "Terrain002") and len(survivors)==2 and len(set(survivors.values()))==2:
            expected_warning = event["second"]
    assert math.isclose(report["duelWarningAt"], expected_warning, abs_tol=.05), (report["duelWarningAt"], expected_warning)
    clock = report["matchSeconds"]
    since_surge = max(0., clock - expected_warning - 12.) if expected_warning >= 0 else 0.
    if since_surge > .01:
        assert expected_warning + 11.99 <= report["duelSurgeAt"] <= expected_warning + 12.5, report["duelSurgeAt"]
        assert (output / "surge.png").stat().st_size > 10000
    elif since_surge == 0:
        assert report["duelSurgeAt"] == -1 or math.isclose(clock,expected_warning+12.,abs_tol=.01)
    ramp = min(4., since_surge)
    expected_schedule = clock + ramp*ramp/4. + 2.*(since_surge-ramp)
    assert math.isclose(report["stormScheduleSeconds"], expected_schedule, abs_tol=.01)
    if arena in ("Terrain001", "Terrain002"):
        remaining = expected_schedule
        previous_radius = 1650.
        # Check the real circle against the unchanged mountain route and radius schedule.
        for seconds, next_radius in ((30,900),(48,610),(16,610),(40,360),(12,360),(36,165),(10,165),(29,52),(9,52),(24,0)):
            seconds *= 1.30
            next_radius *= 1650./900.
            if remaining < seconds:
                expected_radius = previous_radius + (next_radius-previous_radius)*(remaining/seconds)
                break
            remaining -= seconds
            previous_radius = next_radius
        else:
            expected_radius = 0.
        assert math.isclose(report["endZoneRadiusM"], expected_radius, abs_tol=.03)
    assert report["endZoneRadiusM"] < report["openingZoneRadiusM"] and report["keyboardTransitions"] > 4
    assert cars[0]["shots"] > 0 and sum(c["hits"] for c in cars[1:]) > 0
    assert any(c["boxesBroken"] for c in cars[1:]) and any(c["boxesBroken"] for c in cars)
    assert max(c["peakSlots"] for c in cars)<=3
    for car in cars:
        assert car["peakSlots"]<=min(3,car["boxesBroken"]-car["fullRackBreaks"])
        assert not car["fullRackBreaks"] or car["peakSlots"]==3
        for item in car["inventory"]:
            assert item["granted"]==sum(item[k] for k in ("used","held","dropped","discarded"))
    assert sum(sum(i["used"] for i in c["inventory"][:3]) for c in cars[1:])>0
    assert report["wreckCachesDropped"]<=sum(c["boxesBroken"] for c in cars)
    if verify_player_loadout:
        assert cars[0]["gunRoundsFired"] > 0 and cars[0]["missilesFired"] > 0
        assert all((output / (name+".png")).stat().st_size > 10000 for name in ("loadout","launch"))
    if verify_combat:
        for name in ("emptyRightClickSilent","primaryPreservedPack","wheelNext","wheelPrevious"):
            assert report[name], name
        for name in ("visibleEnemySamples","occludedEnemySamples","offscreenEnemySamples",
                     "nearbyDischarges","metalImpactEffects"):
            assert report[name] > 0, name
        assert cars[0]["standardShots"] > 0
        assert sum(i["used"] for i in cars[0]["inventory"][:3]) > 0
        assert (output/"contact.png").stat().st_size > 10000
    if verify_damage:
        assert report["damageHudEvents"] > 0 and report["damageHudKinds"] & 6, "Driver never saw incoming weapons fire"
        names = {1: "gun", 2: "missile", 3: "ram", 4: "wall"}
        for kind, name in names.items():
            if report["damageHudKinds"] & (1 << kind):
                assert (output / f"hit-{name}.png").stat().st_size > 10000
    if verify_surface:
        assert report["packedWheelSamples"] > 0 and report["looseWheelSamples"] > 0
        assert 0 < report["minTireGripScale"] < report["maxTireGripScale"]
        assert report["localTireClouds"] > 0 and report["localCrateEffects"] > 0
        assert (output / "tire-wake.png").stat().st_size > 10000
    assert report["frameTiming"]["frames"] > 100 and report["openingGridFrameTiming"]["frames"] > 10
    assert all((output / (name+".png")).stat().st_size > 10000 for name in ("menu","atlas","horizon","drive","contracting","result"))
    if graphics:
        expected = "balanced" if graphics == "default" else graphics
        percent = 85 if expected == "performance" else 100
        assert report["graphicsPreset"].lower() == expected, report["graphicsPreset"]
        assert math.isclose(report["screenPercentageCvar"], percent, abs_tol=.1), report["screenPercentageCvar"]
        assert report["secondaryScreenPercent"] == 100 and report["anisotropy"] >= 8
        assert report["motionBlurQuality"] == report["depthOfFieldQuality"] == 0
    if verify_minimap:
        briefing = json.loads((output / "briefing.json").read_text(encoding="utf-8"))
        action = json.loads((output / "result-action.json").read_text(encoding="utf-8"))
        assert report["resultsPointer"] and report["resultButtons"] and action["destination"], action
        assert action["button"] == ("ResultReplay" if mode == "5v5" else "ResultDistricts")
        assert briefing["districtAndPinClicks"] and briefing["deployClick"], briefing
        assert briefing["waypoint"] and briefing["waypoint"] == report["deployedWaypoint"]
        assert report["chartWaypointEdit"] and report["briefingMatchesLevel"]
        assert report["turnCuesCorrect"]
        assert report["correctMidRoadApproaches"] == 4, "AI took a longer route to a mid-road target"
        assert report["gridChassisDrawn"] and report["gridGroundDrawn"] and not report["gridVisibilityFallback"], "A required starting-grid component was not shown before the countdown"
        assert (output / "grid-reveal.png").stat().st_size > 10000
        assert report["verifiedRoadRoutes"] == report["landmarks"]**2, report["verifiedRoadRoutes"]
        for name in ("minimap-wide", "minimap-local"):
            assert (output / (name + ".png")).stat().st_size > 10000, name
    print(output, flush=True)
    print(json.dumps({k:report[k] for k in ["winner","playerPlace","matchSeconds","viewport","frameTiming","openingGridFrameTiming"]},indent=2))

    return output

if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--seed",type=int,default=41821)
    parser.add_argument("--width",type=int,default=1920)
    parser.add_argument("--height",type=int,default=1080)
    parser.add_argument("--exe",type=Path,help="Test another extracted copy of the packaged executable")
    parser.add_argument("--verify-player-loadout",action="store_true",help="Require the test driver to acquire and fire both weapons before elimination")
    parser.add_argument("--mode",choices=["solo","duos","5v5"],default="solo")
    parser.add_argument("--bot-difficulty", choices=("Easy", "Medium", "Hard"), help="Set the Solo bot level at the briefing")
    parser.add_argument("--arena",choices=["CinderBasin","WhiteoutRelay","TidebreakPort","EmberCaldera","Terrain001","Terrain002","OsmicRally","SmallCircuit"],default="CinderBasin")
    parser.add_argument("--offscreen",action="store_true",help="Render the match with the hardware RHI without opening a desktop window")
    parser.add_argument("--verify-minimap",action="store_true",help="Require captures after pressing Z to zoom out and back in")
    parser.add_argument("--verify-surface",action="store_true",help="Check wheel grip, tire spray and crate effects in the packaged race")
    parser.add_argument("--graphics",choices=["default","low","medium","high","ultra","cinematic","performance","balanced","epic"],help="Measure the preset at its actual scene resolution. Default uses fresh install settings.")
    parser.add_argument("--renderer",choices=["d3d11","d3d12"],help="Select a Windows graphics API explicitly")
    parser.add_argument("--simulation-rate",type=int,choices=[1,2,3],default=1,help="Speed up a regression match; use 1 for a performance benchmark")
    parser.add_argument("--verify-combat",action="store_true",help="Check both mouse triggers, wheel selection, shot effects and camera-visible contacts")
    parser.add_argument("--verify-damage", action="store_true", help="Require an incoming weapons hit on the driver HUD and verify captures")
    parser.add_argument("--verify-squad",action="store_true",help="Exercise rally, cancellation and renewal with keyboard input")
    args = parser.parse_args()
    run(args.seed,args.width,args.height,args.exe,args.verify_player_loadout,args.arena,args.offscreen,args.renderer,args.simulation_rate,args.verify_minimap,args.graphics,args.mode,args.verify_surface,args.verify_combat,args.verify_damage,args.verify_squad,args.bot_difficulty)
