"""Compare the recorded master against the buggy engine's firing order and gearbox cue."""
import argparse
import csv
import json
from pathlib import Path
import wave

import numpy as np
from scipy import signal
from verify_race_mix import RATE, ROOT, cue_match, decode


def engine_order(segment):
    # Periodic exhaust pressure has strong integer orders. Penalize energy between
    # those orders to distinguish the firing frequency from its octave and from tire noise.
    spectrum = np.abs(np.fft.rfft(segment * np.hanning(len(segment)), n=8192))
    bins = np.fft.rfftfreq(8192, 1/RATE)
    candidates = np.arange(23, 188, .25)
    floor = max(np.max(spectrum)*.0001, 1.e-9)
    def amplitude(freq):
        return 20*np.log10(np.maximum(floor, np.interp(freq, bins, spectrum)))
    score = np.zeros_like(candidates)
    for order, weight in ((1,.47),(2,.28),(3,.15),(4,.10)):
        peak = amplitude(order*candidates)
        shoulder = (amplitude((order-.48)*candidates) + amplitude((order+.48)*candidates))*.5
        score += weight*(peak - shoulder)
    index = int(np.argmax(score))
    return float(candidates[index]), float(score[index])


def measure(folder):
    with (folder/"drive.csv").open() as f:
        rows = list(csv.DictReader(f))
    data = {key: np.array([float(row[key]) for row in rows]) for key in rows[0]}
    audio_path = folder/"master.wav"
    with wave.open(str(audio_path), "rb") as source:
        channels, width, rate, frames = source.getparams()[:4]
        assert channels == 2 and width == 2 and rate % RATE == 0
        samples = np.frombuffer(source.readframes(frames), dtype="<i2").reshape(-1, channels)
    mid = signal.resample_poly(samples.astype(float).mean(axis=1), 1, rate//RATE)
    seconds = frames/rate
    wall = data["wallSeconds"]
    # UE exports its own audio-clock samples. Align the end of the capture to the
    # last controller sample, preserving the recorded audio frequencies.
    master_time = wall * seconds/wall[-1]
    high = data["gain1"] > data["gain0"]
    expected = np.where(high, 120*data["pitch1"], 40*data["pitch0"])
    times = np.arange(.42, seconds-.24, .12)
    recorded = []
    for t in times:
        ix = round((t-.11)*RATE)
        frequency, confidence = engine_order(mid[ix:ix+round(.22*RATE)])
        recorded.append((t, frequency, confidence))
    _, frequency, confidence = np.array(recorded).T
    # Output-buffer latency moves the audio relative to the tick; one delay is
    # shared across every frame, gear and drive phase.
    def error(delay):
        target = np.interp(times-delay, master_time, expected)
        return np.abs(frequency-target) / np.maximum(target,1)
    latency = min(np.arange(-.10, .31, .01), key=lambda d:np.median(np.minimum(error(d), .25)))
    predicted = np.interp(times-latency, master_time, expected)
    ids = (confidence >= 5) & (error(latency) < .13)
    pedal = np.interp(times-latency, master_time, data["pedal"])
    idle = ids & (times < np.interp(1.8, data["seconds"], master_time))
    loaded = ids & (pedal>.65)
    assert idle.any() and loaded.any(), (folder, np.count_nonzero(ids), frequency[:15], expected[:20])
    records = {
        "captureSeconds":round(seconds,3), "analyzedWindows":len(times),
        "matchedWindows":int(ids.sum()), "fittedBufferDelaySeconds":round(float(latency),3),
        "medianRelativePitchErrorPercent":round(float(np.median(error(latency))*100),2),
        "idleMedianHz":round(float(np.median(frequency[idle])),2),
        "throttlePeakHz":round(float(np.percentile(frequency[loaded],95)),2),
        "throttlePeakExpectedHz":round(float(np.percentile(predicted[loaded],95)),2),
        "accelerationWindowsMatched":int(loaded.sum()),
    }
    # Compare at the actual recorded shift times so other chassis events cannot
    # masquerade as a player's upshift. Match uses the full transient waveform.
    source = decode(ROOT/"assets/driving-audio/Waves/S_EngineShift.wav")
    mix = decode(audio_path)
    shifts = np.flatnonzero(np.diff(data["shifts"])>0) + 1
    engagements = []
    for idx in shifts:
        when = master_time[idx]+latency
        start = max(0, float(when)-.10)
        stop = min(seconds, float(when)+.26)
        if stop-start < .16:
            continue
        new_gear = int(data["gear"][idx])
        previous = data["gear"][:idx]
        other_gears = previous[(previous>0) & (previous!=new_gear)]
        prev_gear = int(other_gears[-1]) if len(other_gears) else 0
        ratio = 1.0 if new_gear>prev_gear else .87
        clip = mix[int(start*RATE):int(stop*RATE)]
        # Low metallic resonances and the broadband clutch click must independently
        # locate the engagement at the same sample, even when the motor masks the click.
        bands = []
        for low, high in ((250,950), (1000,3300)):
            fir = signal.butter(3, (low, high), btype="bandpass", fs=RATE, output="sos")
            matched = cue_match(signal.sosfilt(fir, clip, axis=0), signal.sosfilt(fir, source, axis=0), ratio-.004, ratio+.004)
            matched["captureSeconds"] = round(matched["captureSeconds"] + start, 4)
            bands.append(matched)
        aligned = abs(bands[0]["captureSeconds"]-bands[1]["captureSeconds"]) < .003
        strong = all(b["correlation"] > .27 and sum(x > .23 for x in b["energyThirdsCorrelation"]) >= 2 for b in bands)
        one = dict(detected=aligned and strong, gear=new_gear, predictedAt=round(float(when),4),
                   resonance=bands[0], click=bands[1])
        before = ids & (times >= when-.39) & (times <= when-.1)
        after = ids & (times >= when+.22) & (times <= when+.53)
        if before.any() and after.any():
            one["beforeMedianHz"] = round(float(np.median(frequency[before])), 2)
            one["afterMedianHz"] = round(float(np.median(frequency[after])), 2)
        engagements.append(one)
    records["engagements"] = engagements
    return records


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory",type=Path)
    args = parser.parse_args()
    report = {name:measure(args.directory/name) for name in ("sand","snow","pavement")}
    (args.directory/"engine-mix.json").write_text(json.dumps(report,indent=2)+"\n")
    for name,row in report.items():
        print(name,row["matchedWindows"],"/",row["analyzedWindows"],row["idleMedianHz"],"to",row["throttlePeakHz"],"Hz; shift matches",sum(x["detected"] for x in row["engagements"]))
        assert row["matchedWindows"]/row["analyzedWindows"] >= .62 and row["accelerationWindowsMatched"] >= 8, row
        assert row["throttlePeakHz"] > 1.65*row["idleMedianHz"], row
    assert any(event["detected"] for row in report.values() for event in row["engagements"]), "No recorded gearbox cue matched its source"
