"""Import six short, sample-seamless tire contact beds from author_tires.py."""
from pathlib import Path
import wave

import unreal

project = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
source = project.parents[1] / "assets/driving-audio/Tires"
destination = "/Game/DustCircuit/DrivingAudio"
tasks = []
for ground in ("Sand", "Snow", "Pavement"):
    for contact in ("Roll", "Slide"):
        name = f"S_Tire{ground}{contact}"
        path = source / (name + ".wav")
        with wave.open(str(path), "rb") as wav:
            assert wav.getparams()[:4] == (1, 2, 44100, 220500), name
        task = unreal.AssetImportTask()
        task.filename = str(path)
        task.destination_path = destination
        task.automated = task.save = task.replace_existing = True
        tasks.append(task)
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
for task in tasks:
    assert len(task.imported_object_paths) == 1, task.filename
    sound = unreal.EditorAssetLibrary.load_asset(task.imported_object_paths[0])
    assert isinstance(sound, unreal.SoundWave)
    assert abs(sound.get_editor_property("duration") - 5) < .001
    sound.set_editor_property("looping", True)
    # PCM preserves the circular sample boundary. All six waves occupy 2.52 MiB.
    sound.set_sound_asset_compression_type(unreal.SoundAssetCompressionType.PCM)
    sound.set_editor_property("loading_behavior", unreal.SoundWaveLoadingBehavior.FORCE_INLINE)
    assert unreal.EditorAssetLibrary.save_loaded_asset(sound, only_if_is_dirty=False)
    unreal.log(f"DUST_TIRE_AUDIO {sound.get_name()} 5s mono PCM loop=true")
