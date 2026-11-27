"""Validate and package the Steam store materials accompanying a specific Windows build."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess
from tempfile import NamedTemporaryFile
import zipfile

from imageio_ffmpeg import get_ffmpeg_exe
from PIL import Image
import cv2

ROOT = Path(__file__).resolve().parents[3]
ART = {
    "store-header": (920, 430), "store-small": (462, 174), "store-main": (1232, 706),
    "store-vertical": (748, 896), "library-capsule": (600, 900), "library-header": (920, 430),
    "library-hero": (3840, 1240), "library-logo": (1280, 720),
}
LEVELS = ("CinderBasin", "WhiteoutRelay", "TidebreakPort", "EmberCaldera")


def digest(path):
    with path.open("rb") as source:
        return hashlib.file_digest(source, "sha256").hexdigest()


def check_image(path, size):
    with Image.open(path) as im:
        if im.size != size:
            raise ValueError(f"{path} has size {im.size}, expected {size}")
        im.verify()


def seal(source, windows_zip, output):
    receipt = json.loads((source / "release.json").read_text(encoding="utf8"))
    if digest(windows_zip) != receipt["windowsZipSha256"]:
        raise ValueError("Windows archive differs from the validated release")
    check_image(source / "artwork/client-icon.ico", (256, 256))
    check_image(source / "artwork/app-icon.jpg", (184, 184))
    check_image(source / "districts.jpg", (1280, 720))
    files = ["STORE-DRAFT.md", "PLAYTEST.md", "release.json", "prepare-steam-depot.ps1",
             "Dust-Circuit-Gameplay.mp4", "districts.jpg", "artwork/client-icon.ico", "artwork/app-icon.jpg",
             "Credits/Environment.txt", "Credits/CREDITS.txt", "Credits/Kenney-LICENSE.md"]
    for name, size in ART.items():
        member = f"artwork/{name}.png"
        check_image(source / member, size)
        files.append(member)
    for name in LEVELS:
        match_file = f"reports/{name}.json"
        record = json.loads((source / match_file).read_text(encoding="utf-8-sig"))
        if record["map"] != name or record["entrants"] != 10 or record["teamsAlive"] != 1:
            raise ValueError(f"Incorrect match report {match_file}")
        files.append(match_file)
        for mode_id, mode in enumerate(("solo", "duos", "5v5")):
            archived_match = f"reports/matrix/{name}-{mode}.json"
            past = json.loads((source / archived_match).read_text(encoding="utf-8-sig"))
            if (past["map"], past["format"], past["entrants"], past["teamsAlive"]) != (name, mode_id, 10, 1):
                raise ValueError(f"Incorrect map or format coverage in {archived_match}")
            files.append(archived_match)
    for key, member in (("performanceReport", "reports/Performance-1080p.json"),
                        ("offscreenPerformanceReport", "reports/Performance-offscreen.json")):
        performance = json.loads((source / member).read_text(encoding="utf-8-sig"))
        if (receipt[key] != member or performance["simulationRate"] != 1
                or performance["graphicsPreset"] != "Performance" or performance["viewport"] != "X=1920 Y=1080"
                or performance["entrants"] != 10 or performance["teamsAlive"] != 1):
            raise ValueError(f"Expected a real-time 1080p Performance match in {member}")
        files.append(member)
    observation = "reports/Performance-window.json"
    window = json.loads((source / observation).read_text(encoding="utf8"))
    if (window["visible"], window["minimized"], window["clientWidth"], window["clientHeight"]) != (True, False, 1920, 1080):
        raise ValueError("Window observation does not match the benchmark viewport")
    files.append(observation)
    for online in receipt.get("onlineMatches", []):
        folder = f"reports/network/{online}"
        server_member = f"{folder}/host.json"
        server = json.loads((source / server_member).read_text(encoding="utf-8-sig"))
        files.append(server_member)
        guests = sorted((source / folder).glob("guest*.json"))
        if not guests or len(guests) >= server["entrants"] or server["teamsAlive"] != 1:
            raise ValueError(f"Invalid online match {online}")
        seats = set()
        for path in guests:
            guest = json.loads(path.read_text(encoding="utf-8-sig"))
            seat = guest["seat"]
            if not 0 < seat < 10 or seat in seats or guest["humans"] != len(guests) + 1:
                raise ValueError(f"Invalid guest seats in {online}")
            if server["standings"][guest["winner"]]["name"] != server["winner"] or guest["teams"] != 1:
                raise ValueError(f"Guest and host outcomes differ in {online}")
            rig = server["standings"][seat]
            if (guest["shots"], guest["boxes"]) != (rig["shots"], rig["boxesBroken"]):
                raise ValueError(f"Guest and host item or shot counts differ in {online}")
            seats.add(seat)
            files.append(path.relative_to(source).as_posix())
    if receipt.get("onlineMatches"):
        files.extend(["reports/network/offline.json", "reports/network/ember-capture.json", "reports/Offline-build-checks.md"])
    if receipt.get("surfaceReports"):
        for name in LEVELS:
            member = receipt["surfaceReports"][name]
            run = json.loads((source / member).read_text(encoding="utf-8-sig"))
            if (run["map"] != name or run["teamsAlive"] != 1 or min(run["packedWheelSamples"],
                    run["looseWheelSamples"], run["localTireClouds"], run["localCrateEffects"]) <= 0
                    or not 0 < run["minTireGripScale"] < run["maxTireGripScale"]):
                raise ValueError(f"Missing surface handling coverage for {name}")
            if member not in files:
                files.append(member)
    if member := receipt.get("surfaceBrakingReport"):
        braking = json.loads((source / member).read_text(encoding="utf8"))
        if braking["error"] or len(braking["trials"]) != 4 or not braking["landing"]["particle_section_visible"]:
            raise ValueError("Incomplete Whiteout braking or landing check")
        files.append(member)
    if member := receipt.get("collisionReport"):
        collision = json.loads((source / member).read_text(encoding="utf8"))
        if (len(collision["trials"]) != 8 or any(row["contacts"] != 1 for row in collision["trials"])
                or collision["wreckBlasts"] != 1 or collision["ramKills"] != 1):
            raise ValueError("Incomplete Whiteout collision checks")
        files.append(member)
        for name in ("body-wear", "body-repaired", "ram_wreck"):
            shot = f"reports/collisions/{name}.png"
            check_image(source / shot, (1280, 720))
            files.append(shot)
        member = receipt["collisionSoloMatch"]
        solo = json.loads((source / member).read_text(encoding="utf-8-sig"))
        if (solo["map"], solo["format"], solo["entrants"], solo["teamsAlive"]) != ("EmberCaldera", 0, 10, 1):
            raise ValueError("Incomplete Ember Caldera collision-build match")
        files.append(member)
        member = receipt["collisionTeamMatch"]
        teams = json.loads((source / member).read_text(encoding="utf-8-sig"))
        if (teams["map"], teams["format"], teams["simulationRate"], teams["entrants"], teams["teamsAlive"]) != (
                "TidebreakPort", 2, 1, 10, 1):
            raise ValueError("Incomplete real-time Tidebreak Port team match")
        files.append(member)
    if clarity := receipt.get("clarityReport"):
        summary = json.loads((source / clarity).read_text(encoding="utf8"))
        if summary["windowsZipSha256"] != receipt.get("clarityBuildSha256", receipt["windowsZipSha256"]):
            raise ValueError("Visual checks refer to a different Windows build")
        files.append(clarity)
        for name, expected in (("Performance", 85), ("Balanced", 100)):
            member = f"reports/clarity/{name}.json"
            match = json.loads((source / member).read_text(encoding="utf-8-sig"))
            if (match["screenPercentageCvar"], match["secondaryScreenPercent"], match["teamsAlive"]) != (expected, 100, 1):
                raise ValueError(f"Incorrect resolution or incomplete {name} match")
            files.append(member)
        for name in ("comparison.png", "turn.png", "presets.json"):
            files.append("reports/clarity/" + name)
        check_image(source / "reports/clarity/turn.png", (1920, 1080))
    if member := receipt.get("performancePresetReport"):
        summary = json.loads((source / member).read_text(encoding="utf8"))
        if summary["windowsZipSha256"] != receipt.get("performancePresetBuildSha256", receipt["windowsZipSha256"]):
            raise ValueError("Performance measurements refer to a different Windows build")
        files.append(member)
        for arena in LEVELS:
            for build in ("before", "after"):
                member = f"reports/performance-preset/{build}/{arena}.json"
                match = json.loads((source / member).read_text(encoding="utf-8-sig"))
                if (match["map"], match["viewport"], match["renderer"], match["graphicsPreset"],
                        match["simulationRate"], match["entrants"], match["teamsAlive"]) != (
                        arena, "X=1920 Y=1080", "D3D12", "Performance", 1, 10, 1):
                    raise ValueError(f"Unexpected benchmark configuration in {member}")
                if (match["screenPercentageCvar"], match["secondaryScreenPercent"], match["anisotropy"],
                        match["motionBlurQuality"], match["depthOfFieldQuality"]) != (85, 100, 8, 0, 0):
                    raise ValueError(f"Incorrect image settings in {member}")
                if build == "after" and (match["virtualShadows"], match["shadowCascades"],
                        match["translucentLightingVolume"], match["bloomQuality"]) != (0, 1, 0, 2):
                    raise ValueError(f"Performance lighting settings did not apply in {member}")
                if match["frameTiming"] != summary["maps"][arena][build]:
                    raise ValueError(f"Frame times differ from the benchmark summary in {member}")
                files.append(member)
            shot = f"reports/performance-preset/turns/{arena}.png"
            check_image(source / shot, (1920, 1080))
            files.append(shot)
        files.append("reports/performance-preset/comparison.png")
    if member := receipt.get("combatControlsReport"):
        summary = json.loads((source / member).read_text(encoding="utf8"))
        if summary["windowsZipSha256"] != receipt.get("combatControlsBuildSha256", receipt["windowsZipSha256"]):
            raise ValueError("Combat input checks refer to another build")
        files.append(member)
        directory = "reports/combat-controls/"
        solo = json.loads((source / directory / "match.json").read_text(encoding="utf-8-sig"))
        if not all(solo[k] for k in ("emptyRightClickSilent","primaryPreservedPack","wheelNext","wheelPrevious",
                                     "visibleEnemySamples","offscreenEnemySamples","occludedEnemySamples","metalImpactEffects")):
            raise ValueError("Missing combat input or visibility coverage")
        for name in ("match.json","host.json","guest.json","contact.png","muzzle.png","engagement.png"):
            if name.endswith(".png"):
                check_image(source / directory / name,(1920,1080))
            files.append(directory + name)
    if member := receipt.get("interfaceReport"):
        summary = json.loads((source / member).read_text(encoding="utf8"))
        if summary["windowsZipSha256"] != receipt.get("interfaceBuildSha256", receipt["windowsZipSha256"]):
            raise ValueError("Interface checks refer to another build")
        directory = "reports/interface/"
        files.append(member)
        for district in LEVELS:
            match = summary["matches"][district]
            if match["teamsAlive"] != 1 or not all(match[key] for key in
                    ("districtAndPinClicks", "deployClick", "resultsPointer", "resultButtons", "destination")):
                raise ValueError(f"Incomplete menu or result interaction for {district}")
        for shot in ("menu", "dashboard", "standings", "options"):
            path = directory + shot + ".png"
            check_image(source / path, (1920, 1080))
            files.append(path)
    if member := receipt.get("currentReleaseReport"):
        current = source / member
        checks = json.loads(current.read_text(encoding="utf8"))
        if checks["windowsZipSha256"] != receipt["windowsZipSha256"] or checks["windowsFilesVerified"] != receipt["windowsFileCount"]:
            raise ValueError("Current release evidence and Windows ZIP differ")
        current_levels = set(LEVELS) | {"Terrain001", "Terrain002", "OsmicRally", "SmallCircuit"}
        expected = {(level, mode) for level in current_levels for mode in ("solo", "duos", "5v5")}
        observed = set()
        def report(name):
            return json.loads((current.parent / name).read_text(encoding="utf-8-sig"))
        for run, row in checks["matches"].items():
            actual = report(f"matches/{run}/match.json")
            if not row["passed"] or actual["map"] != row["arena"] or actual["entrants"] != 10 or actual["teamsAlive"] != 1:
                raise ValueError(f"Incomplete release match: {run}")
            observed.add((row["arena"],row["mode"]))
        if expected != observed:
            raise ValueError("Each district needs all three formats in the release matrix")
        practice = report("practice/check.json")
        if not all(practice[k] for k in ("courseCompleted", "returnedToBriefing", "earlyExitReturned", "selectedMissiles")):
            raise ValueError("Driving school progression or return failed")
        for label in ("apply", "reload"):
            settings = report(f"preferences/{label}.json")
            if not (settings["resumed"] and settings["contrast"] and settings["impactScale"]==.5 and settings["volume"]=="90%"):
                raise ValueError("Controller options did not persist")
        drive = report("preferences/drive.json")
        if not (drive["metres"]>10 and drive["turned"] and drive["boxes"] and drive["mapOpened"] and drive["mapClosed"]):
            raise ValueError("Missing driving controller verification")
        for method in ("nearby","direct"):
            host = report(f"network/{method}/host.json")
            guest = report(f"network/{method}/guest.json")
            if (host["teamsAlive"]!=1 or guest["humans"]!=2 or host["standings"][guest["winner"]]["name"]!=host["winner"]
                    or (method=="nearby" and not guest.get("discoveredGamePort"))):
                raise ValueError(f"Host and guest failed to finish via {method}")
        files.extend(p.relative_to(source).as_posix() for p in current.parent.rglob("*") if p.is_file())
    screenshots = sorted((source / "screenshots").glob("*.jpg"))
    if len(screenshots) < 5:
        raise ValueError("Missing gameplay screenshots")
    for shot in screenshots:
        check_image(shot, (1920, 1080))
        files.append("screenshots/" + shot.name)
    movie = source / "Dust-Circuit-Gameplay.mp4"
    video = cv2.VideoCapture(str(movie))
    try:
        metadata = tuple(round(video.get(p)) for p in (cv2.CAP_PROP_FRAME_WIDTH,
                         cv2.CAP_PROP_FRAME_HEIGHT, cv2.CAP_PROP_FPS, cv2.CAP_PROP_FRAME_COUNT))
    finally:
        video.release()
    if metadata != (1920, 1080, 30, 900):
        raise ValueError(f"Unexpected trailer format {metadata}")
    # Decode both streams to completion, detecting truncated frames and invalid media.
    ffmpeg = get_ffmpeg_exe()
    result = subprocess.run([ffmpeg, "-hide_banner", "-xerror", "-i", str(movie),
                             "-map", "0:v:0", "-map", "0:a:0", "-f", "null", "-"],
                            check=True, capture_output=True, text=True)
    if "Video: h264" not in result.stderr or "Audio: aac" not in result.stderr or "stereo" not in result.stderr:
        raise ValueError("Expected H.264 video and stereo AAC audio")
    output.parent.mkdir(parents=True, exist_ok=True)
    with NamedTemporaryFile(dir=output.parent, suffix=".tmp", delete=False) as tmp:
        archive = Path(tmp.name)
    try:
        with zipfile.ZipFile(archive, "w", zipfile.ZIP_DEFLATED, compresslevel=5) as z:
            for member in sorted(files):
                z.write(source / member, member)
        with zipfile.ZipFile(archive) as z:
            if set(z.namelist()) != set(files) or z.testzip() is not None:
                raise ValueError("Archive index or CRC mismatch")
            for member in files:
                with z.open(member) as f:
                    if hashlib.file_digest(f, "sha256").hexdigest() != digest(source / member):
                        raise ValueError(f"Archive mismatch for {member}")
        archive.replace(output)
    finally:
        archive.unlink(missing_ok=True)
    print(f"{output} ({len(files)} verified files)")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source", type=Path, default=ROOT / "output/steam-candidate")
    parser.add_argument("--windows-zip", type=Path, help="Override the playable ZIP named in release.json")
    parser.add_argument("--output", type=Path, default=ROOT / "release/Dust-Circuit-Steam-Kit.zip")
    args = parser.parse_args()
    archive_name = json.loads((args.source / "release.json").read_text(encoding="utf8"))["windowsZip"]
    if Path(archive_name).name != archive_name:
        parser.error("The release receipt must name a Windows ZIP file")
    seal(args.source, args.windows_zip or ROOT / "release" / archive_name, args.output)

