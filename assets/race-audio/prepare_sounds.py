"""Render mono 44.1 kHz PCM masters. Requires numpy and imageio-ffmpeg."""
import hashlib
import json
import subprocess
import wave
from pathlib import Path

import imageio_ffmpeg
import numpy as np

ROOT = Path(__file__).resolve().parent
RATE = 44100


def decode(file, expected_hash):
    if hashlib.sha256(file.read_bytes()).hexdigest() != expected_hash:
        raise ValueError(f"Source differs from the credited download: {file}")
    command = [
        imageio_ffmpeg.get_ffmpeg_exe(), "-v", "error", "-i", str(file),
        "-f", "f32le", "-ac", "1", "-ar", str(RATE), "pipe:1",
    ]
    raw = subprocess.run(command, check=True, stdout=subprocess.PIPE).stdout
    return np.frombuffer(raw, dtype="<f4").astype(np.float64)


def write_master(name, signal, peak):
    # Keep each cue below full scale, including when it overlaps other effects.
    signal = signal.copy()
    signal -= signal.mean()
    signal[:32] *= np.linspace(0, 1, 32)
    signal[-220:] *= np.linspace(1, 0, 220)
    signal *= peak / np.max(np.abs(signal))
    pcm = np.rint(signal * 32767).astype("<i2")
    file = ROOT / "Waves" / f"{name}.wav"
    file.parent.mkdir(exist_ok=True)
    with wave.open(str(file), "wb") as out:
        out.setparams((1, 2, RATE, len(pcm), "NONE", ""))
        out.writeframes(pcm.tobytes())
    print(f"{name} {len(pcm) / RATE:.3f}s peak {20 * np.log10(peak):.1f} dBFS")


def main():
    manifest = json.loads((ROOT / "sources.json").read_text(encoding="utf-8"))
    clips = {}
    for source in manifest["sources"].values():
        for name, file in source["files"].items():
            clips[name] = decode(ROOT / "Original" / f"{name}.ogg", file["sha256"])

    write_master("S_MetalTap", clips["impactMetal_004"], .60)
    write_master("S_CrateBreak", clips["woodBreak"], .76)
    write_master("S_LootEquip", clips["confirmation_003"], .45)

    # A resonant body-panel strike sits ahead of a lower crunch and debris tail.
    metal = clips["impactMetal_001"]
    crunch = clips["explosionCrunch_000"]
    offset = int(.022 * RATE)
    crash = np.zeros(max(len(metal), offset + len(crunch)))
    crash[:len(metal)] += metal
    crash[offset:offset + len(crunch)] += .50 * crunch
    write_master("S_MetalCrash", crash, .84)

    # A brief ignition kicks into the clipped and tapered motor recording.
    motor = clips["thrusterFire_001"][:int(.79 * RATE)].copy()
    t = np.arange(len(motor)) / RATE
    motor *= np.interp(t, [0, .026, .13, .27, .55, .79], [0, .85, 1, .73, .23, 0])
    ignition = crunch[:int(.145 * RATE)]
    motor[:len(ignition)] += .43 * ignition * np.exp(-np.arange(len(ignition)) / (.027 * RATE))
    write_master("S_MissileLaunch", motor, .80)


if __name__ == "__main__":
    main()
