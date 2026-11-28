"""Import the studio photos after running the editor game with -CircuitBakeLiveries."""
from pathlib import Path
from shutil import copyfile
import unreal as u

project = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
art = project.parents[1] / "assets/vehicle-art"
renders = project / "Saved/LiveryPortraits"
if renders.is_dir():
    baked = [renders / f"GaragePortrait_{index}.png" for index in range(5)]
    missing = [str(path) for path in baked if not path.is_file()]
    if missing:
        raise RuntimeError("Missing studio renders: " + ", ".join(missing))
    for index, path in enumerate(baked):
        copyfile(path, art / (path.name if index else "GaragePortrait.png"))

photos = [art / "GaragePortrait.png", *sorted(art.glob("GaragePortrait_*.png"))]
tasks = []
for photo in photos:
    task = u.AssetImportTask()
    task.filename = str(photo)
    task.destination_path = "/Game/DustCircuit/Art"
    task.destination_name = "T_" + photo.stem
    task.automated = True
    task.replace_existing = True
    task.save = False
    tasks.append(task)

u.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
for task in tasks:
    path = task.destination_path + "/" + task.destination_name
    asset = u.EditorAssetLibrary.load_asset(path)
    if not isinstance(asset, u.Texture2D):
        raise RuntimeError("Could not import " + path)
    asset.set_editor_property("lod_group", u.TextureGroup.TEXTUREGROUP_UI)
    asset.set_editor_property("srgb", True)
    asset.set_editor_property("compression_settings", u.TextureCompressionSettings.TC_EDITOR_ICON)
    asset.set_editor_property("mip_gen_settings", u.TextureMipGenSettings.TMGS_NO_MIPMAPS)
    if not u.EditorAssetLibrary.save_loaded_asset(asset, False):
        raise RuntimeError("Could not save " + path)
    u.log("STUDIO_PLATE_READY " + asset.get_path_name())
