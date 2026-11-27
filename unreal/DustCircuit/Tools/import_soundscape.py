"""Import the original authored WAV files through Unreal's editor asset tools."""
from pathlib import Path
import os
import unreal

project = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
source = project.parents[1] / "assets/soundscape/Waves"
destination = "/Game/DustCircuit/Soundscape"
names = ("S_CinderAir","S_RelayWind","S_PortAir","S_DoorOpen","S_DoorClose","S_Select","S_Confirm","S_CoachEngine", "S_DispatchTheme", "S_BootLeft", "S_BootRight")
requested = os.environ.get("DUST_SOUND_ASSETS", "").split()
if requested:
    assert set(requested) <= set(names), requested
    names = requested
for name in names:
    task = unreal.AssetImportTask()
    task.filename = str((source / (name + ".wav")).resolve(strict=True))
    task.destination_path = destination
    task.automated = task.save = task.replace_existing = True
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    sound = unreal.EditorAssetLibrary.load_asset(destination + "/" + name)
    assert sound and sound.get_editor_property("duration") > .05, name
    looping = name in ("S_CinderAir","S_RelayWind","S_PortAir","S_CoachEngine", "S_DispatchTheme")
    sound.set_editor_property("looping", looping)
    assert unreal.EditorAssetLibrary.save_loaded_asset(sound, only_if_is_dirty=False), name
    unreal.log(f"DUST_AUDIO {name} {sound.get_editor_property('duration'):.3f}s loop={looping}")
