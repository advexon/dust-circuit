"""Import the weapon cutouts into the packaged HUD."""
from pathlib import Path
import unreal

project = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
directory = "/Game/DustCircuit/Armory"
name = "T_LoadoutAtlas"
task = unreal.AssetImportTask()
task.filename = str(project / "Saved/Authoring/armory" / (name + ".png"))
task.destination_path = directory
task.destination_name = name
task.automated = True
task.replace_existing = True
task.save = True
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
atlas = unreal.EditorAssetLibrary.load_asset(directory + "/" + name)
assert atlas and (atlas.blueprint_get_size_x(),atlas.blueprint_get_size_y()) == (512,64)
atlas.set_editor_property("lod_group",unreal.TextureGroup.TEXTUREGROUP_UI)
atlas.set_editor_property("compression_settings",unreal.TextureCompressionSettings.TC_EDITOR_ICON)
atlas.set_editor_property("mip_gen_settings",unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
atlas.set_editor_property("never_stream",True)
assert unreal.EditorAssetLibrary.save_loaded_asset(atlas,False)
