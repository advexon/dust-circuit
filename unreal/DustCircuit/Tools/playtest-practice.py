"""Exercise the shipping briefing, real vehicle controls and both ways out of driving school."""
import argparse
import json
from pathlib import Path
import subprocess
from uuid import uuid4


def main():
    project = Path(__file__).resolve().parents[1]
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--exe", type=Path, default=project.parents[1] / "release/Dust-Circuit-Online/Windows/DustCircuit.exe")
    parser.add_argument("--renderer", choices=("d3d11", "d3d12"), default="d3d12")
    parser.add_argument("--visible", action="store_true")
    parser.add_argument("--height", type=int, choices=(720, 1080), default=1080)
    parser.add_argument("--click-return", action="store_true", help="use the completion button hitbox instead of Enter")
    parser.add_argument("--livery", type=int, choices=range(5), help="Test the selected player paint on the school buggy")
    args = parser.parse_args()
    executable = args.exe.resolve(strict=True)
    profile = project / "Saved/QAProfiles" / ("DrivingSchool-" + uuid4().hex[:8])
    profile.mkdir(parents=True)
    if args.livery is not None:
        settings = profile / "Saved/Config/Windows/GameUserSettings.ini"
        settings.parent.mkdir(parents=True)
        settings.write_text(f"[DustCircuit.Player]\nBuggyLivery={args.livery}\n", encoding="utf-8")
    command = [str(executable), "-CircuitPracticeCheck", "-" + args.renderer, "-unattended",
               "-windowed", "-ForceRes", f"-ResX={args.height * 16 // 9}", f"-ResY={args.height}", "-NoSplash",
               "-UserDir=" + profile.as_posix() + "/"]
    if args.click_return:
        command.append("-CircuitPracticeClickReturn")
    if not args.visible:
        command.append("-RenderOffScreen")
    with subprocess.Popen(command, cwd=executable.parent) as game:
        try:
            code = game.wait(timeout=110)
        except subprocess.TimeoutExpired as exc:
            subprocess.run(["taskkill", "/pid", str(game.pid), "/t", "/f"], capture_output=True)
            raise RuntimeError(f"Driving school did not return within 110 s. Test profile: {profile}") from exc
        if code:
            raise subprocess.CalledProcessError(code, command)
    folder = profile / "Saved/Playtests/Practice"
    result = json.loads((folder / "check.json").read_text(encoding="utf-8-sig"))
    if args.livery is not None:
        assert result["livery"] == args.livery and result["liveryVisible"], result
    assert all(result.get(field) for field in ("menuClick", "selectedMissiles", "recoveredPackSelection", "courseCompleted",
                                               "returnInput", "returnedToBriefing", "earlyExitDuringCourse",
                                               "earlyExitReturned")), result
    if args.click_return:
        assert result["clickedReturn"], result
    assert result["metresDriven"] >= 8 and result["cratesBroken"] == 2, result
    assert result["standardShots"] >= 1 and result["missilesLaunched"] >= 1, result
    assert result["inputTransitions"] >= 6, result
    assert (folder / "complete.png").stat().st_size > 10000, folder
    print(folder)
    print(json.dumps(result, indent=2))


if __name__ == "__main__":
    main()

