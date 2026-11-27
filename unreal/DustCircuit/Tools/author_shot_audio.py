"""Generate original mono game gun reports with a short outdoor reflection tail."""
import array
import math
import random
import wave
from pathlib import Path

import unreal as u

out = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_saved_dir())) / "Authoring" / "Shots"
out.mkdir(parents=True, exist_ok=True)
rate = 44100
for seed, (name, mass, decay) in enumerate((
        ("S_BuggyGun", 115, .095), ("S_RackGun", 150, .065), ("S_ScatterGun", 86, .14))):
    rng = random.Random(5140 + seed)
    signal = []
    body = air = previous = phase = 0.
    for i in range(int(rate * .48)):
        t = i / rate
        noise = rng.uniform(-1, 1)
        air += .35 * (noise - air)
        body += .045 * (noise - body)
        phase += math.tau * mass * (.60 + .78 * math.exp(-t * 40)) / rate
        snap = (noise - previous) * math.exp(-t * 440)
        pressure = (.60 * math.sin(phase) + 3.2 * body) * math.exp(-t * 2.8 / decay)
        signal.append((.65 * snap + pressure + .50 * air * math.exp(-t * 27)) * min(1, t * 4200))
        previous = noise
    pcm = array.array("h")
    for i, direct in enumerate(signal):
        tail = sum(gain * signal[i - delay] for delay, gain in ((1923, .17), (3357, .10), (5789, .045)) if i >= delay)
        pcm.append(round(29500 * math.tanh(1.45 * (direct + tail))))
    path = out / (name + ".wav")
    with wave.open(str(path), "wb") as wav:
        wav.setparams((1, 2, rate, 0, "NONE", "not compressed"))
        wav.writeframes(pcm.tobytes())
    task = u.AssetImportTask()
    task.filename = str(path)
    task.destination_path = "/Game/DustCircuit/Art"
    task.automated = task.save = task.replace_existing = True
    u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    assert u.EditorAssetLibrary.does_asset_exist(task.destination_path + "/" + name)

