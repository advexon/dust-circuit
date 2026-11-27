"""Import the original studio portrait baked by the editor with -CircuitBakePortrait."""
from pathlib import Path
import unreal as u

project=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
source=project.parents[1]/"assets/vehicle-art/GaragePortrait.png"
assert source.is_file(),source
task=u.AssetImportTask()
task.filename=str(source)
task.destination_path="/Game/DustCircuit/Art"
task.destination_name="T_GaragePortrait"
task.automated=True
task.replace_existing=True
task.save=True
u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
asset=u.EditorAssetLibrary.load_asset("/Game/DustCircuit/Art/T_GaragePortrait")
assert isinstance(asset,u.Texture2D)
asset.set_editor_property("lod_group",u.TextureGroup.TEXTUREGROUP_UI)
asset.set_editor_property("srgb",True)
asset.set_editor_property("compression_settings",u.TextureCompressionSettings.TC_EDITOR_ICON)
asset.set_editor_property("mip_gen_settings",u.TextureMipGenSettings.TMGS_NO_MIPMAPS)
assert u.EditorAssetLibrary.save_loaded_asset(asset,False)
u.log("STUDIO_PLATE_READY "+asset.get_path_name())
