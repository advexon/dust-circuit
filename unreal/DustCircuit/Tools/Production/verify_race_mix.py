"""Check the actual Unreal master captured by record-windows-take.py."""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import wave

import imageio_ffmpeg
import numpy as np
from scipy import signal

ROOT = Path(__file__).resolve().parents[4]
RATE = 8000


def decode(path, seconds=36):
    cmd = [
        imageio_ffmpeg.get_ffmpeg_exe(), "-v", "error", "-i", str(path), "-t", str(seconds),
        "-ar", str(RATE), "-ac", "2", "-f", "f32le", "-",
    ]
    pcm = subprocess.run(cmd, stdout=subprocess.PIPE, check=True).stdout
    stereo = np.frombuffer(pcm, "<f4").reshape(-1, 2).astype(np.float64)
    # Wind and vehicle rumble contain little information for identifying specific clips.
    sos = signal.butter(3, 140, btype="highpass", fs=RATE, output="sos")
    return signal.sosfilt(sos, stereo, axis=0)


def match(target, template):
    length = len(template)
    template = template - template.mean()
    corr = signal.correlate(target, template, mode="valid", method="fft")
    squared = np.r_[0, np.cumsum(target * target)]
    energy = squared[length:] - squared[:-length]
    gains = corr / np.maximum(np.sqrt(np.maximum(0, energy) * np.dot(template, template)), 1e-12)
    idx = int(np.argmax(gains))
    return idx / RATE, float(gains[idx])


def music_matches(stereo, source):
    # Match separate windows, looking both at the centered and stereo-difference channels.
    # Only a consistent source-to-capture offset counts toward a pass.
    windows = []
    for sec in range(int(len(stereo) / RATE)):
        start = int(sec * RATE)
        window = stereo[start:start + RATE]
        candidates = []
        for name, weights in (("mid", [.5, .5]), ("side", [.5, -.5])):
            at, score = match(source @ weights, window @ weights)
            candidates.append((score, at, name))
        score, at, channel = max(candidates)
        windows.append({"captureSeconds": sec, "referenceOffset": round(at - sec, 4),
                        "correlation": round(score, 4), "channel": channel})
    good = [w for w in windows if w["correlation"] >= .22]
    # Independent high-scoring phrases should agree on the original timeline to within 35 ms.
    consistent = max((sum(abs(v["referenceOffset"] - w["referenceOffset"]) < .035 for v in good)
                      for w in good), default=0)
    return {"matchingWindows": consistent, "windows": windows, "referenceSecondsChecked": len(source) / RATE}


def cue_match(stereo, source, low, high):
    mid = stereo.mean(axis=1)
    clip = source.mean(axis=1)
    # A metal tap has a long, nearly silent file tail. Compare the interval containing
    # 99% of the source energy so unrelated music in the tail does not bury a real tap.
    energy = np.cumsum(clip * clip)
    active_end = max(round(.075 * RATE), int(np.searchsorted(energy, .99 * energy[-1])) + 1)
    clip = clip[:active_end]
    best = (-1, 0, 1)
    # Unreal varies pitch with gear or event. Resample the reference, never the captured gameplay.
    for pitch in np.arange(low, high + .001, .002):
        pitched = np.interp(np.arange(0, len(clip) - 1, pitch), np.arange(len(clip)), clip)
        sec, score = match(mid, pitched)
        if score > best[0]:
            best = (score, sec, pitch)
    pitched = np.interp(np.arange(0, len(clip) - 1, best[2]), np.arange(len(clip)), clip)
    start = round(best[1] * RATE)
    # Divide by reference energy: each independent section must contain enough
    # of the cue to compare, including for transient-heavy physical impacts.
    section_energy = np.cumsum(pitched * pitched)
    edges = np.searchsorted(section_energy, section_energy[-1] * np.array([1 / 3, 2 / 3]))
    edges[0] = max(12, min(edges[0], len(pitched) - 24))
    edges[1] = max(edges[0] + 12, min(edges[1], len(pitched) - 12))
    sections = np.split(np.arange(len(pitched)), edges)
    section_scores = [round(float(np.corrcoef(pitched[section], mid[start + section])[0, 1]), 4)
                      for section in sections]
    # A shared sharp attack by itself can look similar across unrelated impact sounds.
    detected = best[0] >= .50 and sum(score > .25 for score in section_scores) >= 2
    return {"detected": detected, "referenceSeconds": round(len(clip) / RATE, 4),
            "correlation": round(best[0], 4), "captureSeconds": round(best[1], 4),
            "pitchRatio": round(best[2], 4), "energyThirdsCorrelation": section_scores}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("take", type=Path, help="Directory containing take.json from the capture tool")
    args = parser.parse_args()
    take = json.loads((args.take / "take.json").read_text())
    assert not take["editor"], "Replay must come from the packaged game"
    capture = Path(take["folder"]) / "master-encoder.wav"
    # This WAV is the original interleaved Unreal samples with the RIFF alignment field corrected.
    archived = args.take / "master.wav"
    shutil.copyfile(capture, archived)
    with wave.open(str(archived), "rb") as stream:
        channels, width, samplerate, frames, _, _ = stream.getparams()
        assert (channels, width) == (2, 2)
        pcm = np.frombuffer(stream.readframes(frames), "<i2").reshape(-1, channels)
    full_scale = np.count_nonzero((pcm == 32767) | (pcm == -32768), axis=0)
    samples = pcm.astype(float) / 32768
    peaks = 20 * np.log10(np.maximum(np.max(abs(samples), axis=0), 1e-12))
    mix = decode(archived)
    track = ROOT / "assets/soundscape/Music/darkness_road_bpm165.flac"
    music = music_matches(mix, decode(track))
    fx = {}
    for cue, low, high in (("S_CrateBreak", .93, 1.06), ("S_MissileLaunch", .88, 1.14),
                           ("S_LootEquip", .75, 1.3)):
        fx[cue] = cue_match(mix, decode(ROOT / "assets/race-audio/Waves" / (cue + ".wav")), low, high)
    data = {
        "testedExecutableSha256": take["binarySha256"], "masterSha256": hashlib.sha256(archived.read_bytes()).hexdigest(),
        "trackSha256": hashlib.sha256(track.read_bytes()).hexdigest(), "sampleRate": samplerate, "framesPerChannel": frames,
        "clippedSamplesPerChannel": full_scale.tolist(), "peakDbfsPerChannel": peaks.round(2).tolist(),
        "music": music, "oneShotMatches": fx,
    }
    (args.take / "mix-verification.json").write_text(json.dumps(data, indent=2) + "\n")
    print(json.dumps(data, indent=2))
    assert not full_scale.any(), "Captured master reached a full-scale PCM rail"
    assert music["matchingWindows"] >= 3, "Downloaded track was not confirmed in three independent windows at the same offset"


if __name__ == "__main__":
    main()
