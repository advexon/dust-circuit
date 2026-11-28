"""Import the original engine loops and gearbox one-shot."""
from pathlib import Path
import unreal

project = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
folder = project.parents[1] / "assets/driving-audio/Waves"
destination = "/Game/DustCircuit/DrivingAudio"

for name, seconds, loop in (("S_EngineIdle", 4, True), ("S_EngineLoad", 4, True), ("S_EngineShift", .205, False)):
    task = unreal.AssetImportTask()
    task.filename = str((folder / (name + ".wav")).resolve(strict=True))
    task.destination_path = destination
    task.automated = task.save = task.replace_existing = True
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    sound = unreal.EditorAssetLibrary.load_asset(destination + "/" + name)
    assert task.imported_object_paths and isinstance(sound, unreal.SoundWave), name
    assert abs(sound.get_editor_property("duration") - seconds) < .001, name
    sound.set_editor_property("looping", loop)
    assert unreal.EditorAssetLibrary.save_loaded_asset(sound, only_if_is_dirty=False), name
    unreal.log(f"BUGGY_POWERTRAIN {name} {seconds:.3f}s loop={loop}")
