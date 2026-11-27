"""Verify display options on a real Windows desktop using an isolated game profile."""
import argparse
import json
import subprocess
import time
import uuid
from pathlib import Path

project = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--exe", type=Path, default=project.parents[1] / "release/Dust-Circuit-Online/Windows/DustCircuit.exe")
args = parser.parse_args()
exe = args.exe.resolve(strict=True)
profile = project / "Saved/QAProfiles" / ("display-" + uuid.uuid4().hex[:10])
profile.mkdir(parents=True)
reports = profile / "Saved/Playtests/Display"
common = [str(exe), "-unattended", "-nosplash", "-NoSound", "-d3d11", "-CircuitDisplayCheck", f"-UserDir={profile.as_posix()}/"]
print(f"Evidence {reports}", flush=True)


def kill_test_process(process):
    if process.poll() is None:
        subprocess.run(["taskkill", "/PID", str(process.pid), "/T", "/F"], capture_output=True, check=True)
        process.wait(timeout=10)


def run(name, *flags, interrupt=False):
    output = reports / (name + ".json")
    process = subprocess.Popen([*common, *flags], cwd=exe.parent)
    try:
        deadline = time.monotonic() + 120
        while not output.is_file() or not output.stat().st_size:
            if process.poll() is not None:
                raise RuntimeError(f"Game exited with {process.returncode} before writing {output}")
            if time.monotonic() >= deadline:
                raise TimeoutError(f"Timed out waiting for {output}")
            time.sleep(0.2)
        if interrupt:
            kill_test_process(process)
        elif process.wait(timeout=20) != 0:
            raise RuntimeError(f"Game exited with {process.returncode}")
    finally:
        kill_test_process(process)
    result = json.loads(output.read_text(encoding="utf8"))
    print(name, result, flush=True)
    return result


def confirmed_state(row):
    return row["width"], row["height"], row["windowed"], row["vsync"]


apply = run("apply", "-windowed", "-ForceRes", "-ResX=1280", "-ResY=720")
for key in ("staged", "applyButton", "previewSize", "manualRevert", "borderlessPreview",
            "timeoutRevert", "keptBorderless", "keepButton", "keptWindow", "windowed", "vsync", "paused"):
    assert apply[key], (key, apply)
for frame in ["confirm.png", "options.png"]:
    assert (reports / frame).stat().st_size > 10_000, frame
assert confirmed_state(run("reload", "-CircuitDisplayReload")) == confirmed_state(apply)

# Stop only our test process after it switches modes, before its timeout or a graceful save.
interrupted = run("interrupt", "-CircuitDisplayInterrupt", interrupt=True)
assert interrupted["previewActive"] and not interrupted["windowed"], interrupted
assert confirmed_state(run("recovery", "-CircuitDisplayRecovery")) == confirmed_state(apply)
settings = next((profile / "Saved/Config").rglob("GameUserSettings.ini"))
assert "RollbackMode=" not in settings.read_text(encoding="utf-8-sig"), settings
print("Verified staged changes, both revert paths, confirmation, persistence and crash recovery.", flush=True)
