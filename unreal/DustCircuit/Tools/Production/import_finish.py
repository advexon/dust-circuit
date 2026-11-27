"""Import the three-channel casing detail map in UE 5.5 with texture streaming and mipmaps."""
from pathlib import Path
import unreal as u
project=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())).resolve()
job=u.AssetImportTask()
job.filename=str(project.parents[1]/"assets/weapon-art/worked-metal.png")
job.destination_path="/Game/DustCircuit/Armory"
job.destination_name="T_WorkedMetal"
job.automated=True
job.replace_existing=True
u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([job])
worked_metal=u.EditorAssetLibrary.load_asset(job.destination_path+"/"+job.destination_name)
assert worked_metal
worked_metal.srgb=False
worked_metal.compression_settings=u.TextureCompressionSettings.TC_MASKS
assert u.EditorAssetLibrary.save_loaded_asset(worked_metal,False)