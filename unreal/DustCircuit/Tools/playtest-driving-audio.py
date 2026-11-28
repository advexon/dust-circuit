"""Drive a packaged Chaos buggy through idle, throttle, lift-off and braking on three districts.

The private user profile mutes the score so the resulting recordings expose the wheels
and powertrain. All surface selection, wheel contact, gear shifts and playback use the
normal vehicle simulation. Use --existing to recheck archived CSV and WAV files.
"""
import argparse
import csv
import hashlib
import json
import shutil
import subprocess
import uuid
import wave
from pathlib import Path

import imageio_ffmpeg
import numpy as np

PROJECT = Path(__file__).resolve().parents[1]
CASES = {"sand": ("CinderBasin", 2), "snow": ("WhiteoutRelay", 3), "pavement": ("TidebreakPort", 4)}


def drive(exe, surface, folder, editor):
    map_name = CASES[surface][0]
    name = "DriveAudio-" + surface + "-" + uuid.uuid4().hex[:8]
    profile = PROJECT / "Saved/QAProfiles" / name
    prefs = profile / "Saved/Config" / ("WindowsEditor" if editor else "Windows")
    prefs.mkdir(parents=True)
    ini = (PROJECT / "Config/DefaultGameUserSettings.ini").read_text(encoding="utf-8-sig")
    ini += "\n[/Script/Engine.GameUserSettings]\nVersion=5\n\n[DustCircuit.Player]\nMusicVolume=0\nMasterVolume=10\n"
    (prefs / "GameUserSettings.ini").write_text(ini, encoding="utf8")
    engine_ini = "[Audio]\nUnfocusedVolumeMultiplier=1.0\n"
    (prefs / "Engine.ini").write_text(engine_ini, encoding="utf8")
    args = [str(exe)]
    if editor:
        args += [str(PROJECT / "DustCircuit.uproject"), "-game"]
    args += [f"-CircuitPlaytest={name}", f"-CircuitArena={map_name}", "-CircuitDriveAudioCheck",
             "-CircuitSeed=11841", "-CircuitQuality=1", "-AudioMixer", "-d3d11",
             "-ini:Engine:[Audio]:UnfocusedVolumeMultiplier=1.0", "-RenderOffScreen", "-unattended",
             "-windowed", "-ForceRes", "-ResX=960", "-ResY=540", "-NoSplash",
             f"-UserDir={profile.as_posix()}/", f"-abslog={profile/'game.log'}"]
    print(f"{surface}: {profile}", flush=True)
    with (profile / "stdout.log").open("w") as log:
        subprocess.run(args, check=True, cwd=exe.parent, stdout=log, stderr=subprocess.STDOUT, timeout=130)
    recording = profile / "Saved/Playtests" / name
    folder.mkdir(parents=True, exist_ok=True)
    shutil.copy2(recording / "drive.csv", folder / "drive.csv")
    # Normalize the UE 5.5 stereo WAV container's block alignment. Every sample is preserved.
    with wave.open(str(recording / "master.wav"), "rb") as infile:
        channels, width, rate, frames = infile.getparams()[:4]
        raw = infile.readframes(frames)
        assert len(raw) == channels * width * frames
    with wave.open(str(folder / "master.wav"), "wb") as out:
        out.setparams((channels, width, rate, 0, "NONE", "not compressed"))
        out.writeframes(raw)


def measure(surface, folder):
    with (folder / "drive.csv").open() as f:
        rows = list(csv.DictReader(f))
    assert len(rows) > 65, "Too few actual physics samples"
    data = {k: np.array([float(r[k]) for r in rows]) for k in rows[0]}
    t = data["seconds"]
    idle = (t > .65) & (t < 1.9)
    load = (t > 2.5) & (t < 8) & (data["pedal"] > .8)
    coast = (t > 8.4) & (t < 9.5)
    assert np.any(idle) and np.any(load) and np.any(coast)
    peak_speed = data["speedKmh"].max()
    assert np.median(data["speedKmh"][idle]) < 3 and peak_speed > 32, f"Buggy failed to accelerate: {peak_speed}"
    assert np.median(data["pedal"][coast]) == 0
    assert data["speedKmh"][-1] < peak_speed * .83, "Braking did not slow the vehicle"
    assert np.max(data["rpm"][load]) > np.median(data["rpm"][idle]) + 500
    shifts = int(np.max(data["shifts"]))
    assert np.max(data["gear"][load]) >= 2 and shifts >= 1, f"No automatic forward shift: {shifts}"
    assert np.max(data["pitch0"]) - np.min(data["pitch0"][idle]) > .08 or np.ptp(data["pitch1"][load]) > .12
    assert np.max(data["gain1"][load]) > .02 and np.mean(data["playing1"][load]) > .4
    assert np.mean(data["gain1"][load]) > np.mean(data["gain1"][coast]) + .015
    _, slot = CASES[surface]
    rolling = (data["speedKmh"] > 25) & (data["grounded"] >= 2) & (t < 9.5)
    assert np.count_nonzero(rolling) > 10
    road = float(np.median(data["roadCoverage"][rolling]))
    assert (road > .6 if surface == "pavement" else road < .35), f"Wrong physical test strip: {road}"
    gains = [float(np.median(data[f"gain{i}"][rolling])) for i in (2, 3, 4)]
    assert np.argmax(gains) == slot - 2 and max(gains) > .02, f"Wrong surface loop: {gains}"
    assert np.mean(data[f"playing{slot}"][rolling]) > .85
    assert np.mean(data[f"gain{slot}"][idle]) < max(gains) * .16
    with wave.open(str(folder / "master.wav"), "rb") as f:
        channels, width, rate, frames = f.getparams()[:4]
        assert channels == 2 and width == 2
        raw = np.frombuffer(f.readframes(frames), dtype="<i2")
    clipped = int(np.count_nonzero((raw == -32768) | (raw == 32767)))
    x = raw.astype(float) / 32768.
    peak = max(np.abs(x))
    assert frames / rate > 8 and peak > .025 and clipped == 0, (frames / rate, peak, clipped)
    return {
        "district": CASES[surface][0], "sampleCount": len(rows), "maxKmh": round(float(peak_speed), 1),
        "idleRpm": round(float(np.median(data["rpm"][idle]))), "maxRpm": round(float(np.max(data["rpm"]))),
        "maxForwardGear": int(data["gear"].max()), "audibleShiftEvents": shifts,
        "medianRollingGainsSandSnowPavement": [round(x, 4) for x in gains],
        "medianRoadCoverage": round(road, 3), "peakDbfs": round(float(20*np.log10(peak)), 2),
        "stereoMixerSeconds": round(frames/rate, 3), "clippedSamples": clipped,
    }


def excerpt(output):
    # Preserve original level. Short equal-power fades at the cut remove edit clicks.
    segments = []
    rate = 0
    for surface in CASES:
        path = output / surface / "master.wav"
        with wave.open(str(path), "rb") as clip:
            sr = clip.getframerate()
            assert sr == rate or rate == 0
            rate = sr
            audio = np.frombuffer(clip.readframes(clip.getnframes()), "<i2").reshape(-1, 2).astype(float)
        audio = audio[int(.55*rate):min(len(audio), int(9.3*rate))]
        fade = np.sin(np.linspace(0, np.pi/2, int(.04*rate)))[:, None]
        audio[:len(fade)] *= fade
        audio[-len(fade):] *= fade[::-1]
        segments.append(audio.astype("<i2"))
    pcm = np.concatenate(segments).tobytes()
    subprocess.run([imageio_ffmpeg.get_ffmpeg_exe(), "-hide_banner", "-loglevel", "error", "-y",
                    "-f", "s16le", "-ar", str(rate), "-ac", "2", "-i", "pipe:0", "-c:a", "libvorbis", "-q:a", "7",
                    str(output / "Sand-Snow-Pavement.ogg")], input=pcm, check=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--exe", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--editor", action="store_true")
    parser.add_argument("--existing", action="store_true")
    parser.add_argument("--surface", choices=CASES)
    args = parser.parse_args()
    exe = args.exe.resolve(strict=True)
    output = args.output.resolve()
    results = {}
    for surface in ([args.surface] if args.surface else CASES):
        folder = output / surface
        if not args.existing:
            drive(exe, surface, folder, args.editor)
        results[surface] = measure(surface, folder)
        print(json.dumps(results[surface], indent=2), flush=True)
    if not args.surface:
        excerpt(output)
        evidence = {"executable": str(exe), "executableSha256": hashlib.sha256(exe.read_bytes()).hexdigest(),
                    "editor": args.editor, "musicVolume": 0, "drives": results}
        if not args.editor:
            binary = exe.parent / "DustCircuit/Binaries/Win64/DustCircuit-Win64-Shipping.exe"
            if not binary.is_file() and exe.name == "DustCircuit-Win64-Shipping.exe":
                binary = exe
            evidence["shippingExecutableSha256"] = hashlib.sha256(binary.read_bytes()).hexdigest()
            manifest = output.parent / "package.json"
            if manifest.is_file():
                expected = json.loads(manifest.read_text(encoding="utf-8-sig"))["shipping"]
                assert evidence["shippingExecutableSha256"] == expected, "Recording used a different Shipping build"
        (output / "summary.json").write_text(json.dumps(evidence, indent=2)+"\n")


if __name__ == "__main__":
    main()
