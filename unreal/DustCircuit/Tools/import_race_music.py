"""Import the credited lossless music source as a streaming, looping SoundWave."""
from pathlib import Path
import hashlib
import unreal

project = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
source = project.parents[1] / "assets/soundscape/Music/darkness_road_bpm165.flac"
assert hashlib.sha256(source.read_bytes()).hexdigest() == "a21aa50eb1c8c4a6ab8345b95151685d4071b5e1d133202bea473f2a8e5cac57"
task = unreal.AssetImportTask()
task.filename = str(source)
task.destination_name = "S_DarknessRoad"
task.destination_path = "/Game/DustCircuit/RaceAudio"
task.automated = task.save = task.replace_existing = True
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
sound = unreal.EditorAssetLibrary.load_asset(task.destination_path + "/" + task.destination_name)
assert sound and sound.get_editor_property("duration") > 60
sound.set_editor_property("looping", True)
sound.set_editor_property("loading_behavior", unreal.SoundWaveLoadingBehavior.LOAD_ON_DEMAND)
assert unreal.EditorAssetLibrary.save_loaded_asset(sound, only_if_is_dirty=False)
unreal.log(f"DUST_RACE_MUSIC {sound.get_path_name()} {sound.get_editor_property('duration'):.3f}s")
