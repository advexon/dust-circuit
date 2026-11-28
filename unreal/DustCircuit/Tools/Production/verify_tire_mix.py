"""Identify the actual rolling tire loop in the Windows master for each surface.

For each active roll, search a short segment of the recorded mix against every
phase of the looping source. Correct for its speed-driven pitch first. Require
several adjacent matches to advance through the source by the right amount,
which distinguishes an actual loop from coincidental tread/engine harmonics.
"""
import argparse
import csv
import hashlib
import json
import math
from pathlib import Path
import wave

import numpy as np
from scipy import fft, signal

RATE = 6300
WINDOW = round(.110 * RATE)
STEP = .25
SURFACES = {"sand": 2, "snow": 3, "pavement": 4}
PROJECT = Path(__file__).resolve().parents[2]
SOURCES = PROJECT.parents[1] / "assets/driving-audio/Tires"
BANDPASS = signal.butter(3, [430, 2380], btype="bandpass", fs=RATE, output="sos")


def read_audio(path):
    with wave.open(str(path), "rb") as wav:
        assert wav.getsampwidth() == 2, (path, wav.getparams())
        rate, channels = wav.getframerate(), wav.getnchannels()
        values = np.frombuffer(wav.readframes(wav.getnframes()), dtype="<i2")
    mono = values.reshape(-1, channels).mean(axis=1) / 32768.
    divisor = math.gcd(rate, RATE)
    return signal.resample_poly(mono, RATE // divisor, rate // divisor)


def texture(waveform):
    filtered = signal.sosfiltfilt(BANDPASS, waveform)
    # Whiten narrow tones. Rubber block harmonics and axle/engine tones can
    # otherwise agree by accident; the non-periodic tread texture is stronger evidence.
    _, power = signal.welch(filtered, RATE, nperseg=256)
    axis = np.linspace(0, 1, len(power))
    inverse = (np.maximum(power, np.max(power) * .002)) ** -.26
    fir = signal.firwin2(129, axis, inverse / np.max(inverse))
    return signal.fftconvolve(filtered, fir, mode="same")


def reference(raw):
    size = len(raw)
    filtered = texture(np.tile(raw, 3))[size:2*size]
    prefix = np.r_[0., np.cumsum(np.tile(filtered, 2) ** 2)]
    norm = np.sqrt(np.maximum(prefix[WINDOW:WINDOW+size] - prefix[:size], 1.e-15))
    return fft.rfft(filtered), norm


def locate(segment, ref_fft, norm, pitches):
    size = len(norm)
    samples = np.arange(WINDOW)
    best = (0., 0, 0.)
    for pitch in pitches:
        take = np.interp(samples / pitch, np.arange(len(segment)), segment)
        length = np.linalg.norm(take)
        if length < 1.e-8:
            continue
        spectrum = fft.rfft(take, n=size)
        correlations = fft.irfft(ref_fft * spectrum.conj(), n=size) / (norm * length)
        at = int(np.argmax(correlations))
        score = float(correlations[at])
        if score > best[0]:
            best = (score, at, float(pitch))
    return best


def identify(surface, folder, contact="roll"):
    source = SOURCES / ("S_Tire" + surface.title() + contact.title() + ".wav")
    master = folder / "master.wav"
    mix = texture(read_audio(master))
    ref, norm = reference(read_audio(source))
    period = len(norm) / RATE
    with (folder / "drive.csv").open(encoding="utf-8-sig", newline="") as f:
        rows = list(csv.DictReader(f))
    step = STEP if contact == "roll" else .12
    index = SURFACES[surface] + (3 if contact == "slide" else 0)
    times = np.asarray([float(row["wallSeconds"]) for row in rows])
    gains = np.asarray([float(row[f"gain{index}"]) for row in rows])
    pitches = np.asarray([float(row[f"pitch{index}"]) for row in rows])
    active = gains > .012
    if not np.any(active):
        raise ValueError(f"{surface}: the reported tire voice never became active")
    checks = []
    duration = len(mix) / RATE
    for t in np.arange(.25, duration-.22, step):
        start = round(t * RATE)
        segment = mix[start:start + round(.24 * RATE)]
        # Recording start is asynchronous to the mixer thread. Check the game
        # telemetry on either side and allow some extra spread during an upshift.
        # The Windows master may flush fewer buffers than elapsed wall time when
        # other game processes share the GPU. Treat telemetry as a timing corridor.
        normalized = t * times[-1] / duration
        local = (times >= min(t, normalized) - .45) & (times <= max(t, normalized) + .65) & active
        if not np.any(local):
            continue
        center = float(np.interp(t + .055, times, pitches))
        low = max(.50, min(pitches[local].min(), center) - .025)
        high = min(2.0, max(pitches[local].max(), center) + .025)
        grid = np.arange(low, high+.001, .006)
        coarse = locate(segment, ref, norm, grid)
        if coarse[2] <= 0:
            continue
        fine = locate(segment, ref, norm, np.arange(coarse[2]-.007, coarse[2]+.0071, .001))
        score, at, chosen = max(coarse, fine)
        checks.append(dict(captureSeconds=round(float(t), 4), sourceSeconds=round(at / RATE, 4),
                           pitch=round(chosen, 4), correlation=round(score, 4)))
    minimum = .16
    best_chain, chain = [], []
    for current in checks:
        if current["correlation"] < minimum:
            chain = []
            continue
        if chain:
            previous = chain[-1]
            elapsed = current["captureSeconds"] - previous["captureSeconds"]
            advance = elapsed * (current["pitch"] + previous["pitch"]) / 2
            error = (current["sourceSeconds"] - previous["sourceSeconds"] - advance + period/2) % period - period/2
            if elapsed > step * 1.5 or abs(error) > .018:
                chain = []
        chain.append(current)
        if len(chain) > len(best_chain):
            best_chain = chain.copy()
    return {"surface": surface, "contact": contact, "file": source.name, "captureSeconds": round(duration, 3),
            "masterSha256": hashlib.sha256(master.read_bytes()).hexdigest(),
            "sourceSha256": hashlib.sha256(source.read_bytes()).hexdigest(),
            "windowsTested": len(checks), "coherentMatches": len(best_chain),
            "detected": len(best_chain) >= 3, "bestSequence": best_chain,
            "strongestMatches": sorted(checks, key=lambda row: -row["correlation"])[:3]}


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("captures", type=Path, help="Directory containing sand, snow and pavement captures")
    parser.add_argument("--surface", choices=SURFACES, action="append")
    parser.add_argument("--contact", choices=("roll", "slide"), default="roll")
    parser.add_argument("--output", type=Path)
    args = parser.parse_args()
    report = [identify(surface, args.captures / surface, args.contact) for surface in args.surface or SURFACES]
    text = json.dumps(report, indent=2)
    if args.output:
        args.output.write_text(text + "\n", encoding="utf-8")
    print(text)
    raise SystemExit(0 if all(row["detected"] for row in report) else 1)
