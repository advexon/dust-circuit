"""Import the credited race one-shots as non-looping, spatializable mono waves."""
import json
from pathlib import Path
import wave

import unreal

project = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
source = project.parents[1] / "assets/race-audio"
destination = "/Game/DustCircuit/RaceAudio"
manifest = json.loads((source / "sources.json").read_text(encoding="utf-8"))
tasks = []
durations = {}
for name in manifest["sounds"]:
    wav_file = source / "Waves" / f"{name}.wav"
    with wave.open(str(wav_file), "rb") as wav:
        assert (wav.getnchannels(), wav.getsampwidth(), wav.getframerate()) == (1, 2, 44100), name
        durations[name] = wav.getnframes() / wav.getframerate()
    task = unreal.AssetImportTask()
    task.filename = str(wav_file)
    task.destination_path = destination
    task.automated = task.save = task.replace_existing = True
    tasks.append(task)

unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
for name, task in zip(manifest["sounds"], tasks):
    assert task.imported_object_paths, name
    sound = unreal.EditorAssetLibrary.load_asset(f"{destination}/{name}")
    assert isinstance(sound, unreal.SoundWave), name
    duration = sound.get_editor_property("duration")
    assert abs(duration - durations[name]) < .01, (name, duration, durations[name])
    sound.set_editor_property("looping", False)
    assert unreal.EditorAssetLibrary.save_loaded_asset(sound, only_if_is_dirty=False), name
    unreal.log(f"DUST_RACE_AUDIO {name} duration={duration:.3f}s loop=false")
