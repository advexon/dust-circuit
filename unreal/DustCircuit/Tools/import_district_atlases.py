"""Refresh district maps and briefing illustrations without rebuilding level geometry."""
from pathlib import Path
import unreal

project = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
source = project / "Saved/Authoring/districts"
directory = "/Game/DustCircuit/Navigation"
tasks = []
art_only = unreal.SystemLibrary.parse_param(unreal.SystemLibrary.get_command_line(), "CircuitBriefingArtOnly")
expanded_art = unreal.SystemLibrary.parse_param(unreal.SystemLibrary.get_command_line(), "CircuitExpandedBriefings")
keys = ("Terrain001", "Terrain002", "OsmicRally", "SmallCircuit") if expanded_art else ("cinder", "relay", "port", "caldera")
for key in keys:
    for prefix in (("Briefing_",) if art_only or expanded_art else ("Atlas_", "Briefing_")):
        name = prefix + key
        task = unreal.AssetImportTask()
        folder = project.parents[1] / "assets/briefing" if prefix == "Briefing_" else source
        task.filename = str(folder / (name + ".png"))
        task.destination_path = directory
        task.destination_name = name
        task.automated = True
        task.replace_existing = True
        task.save = True
        tasks.append(task)

unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
for task in tasks:
    path = directory + "/" + task.destination_name
    texture = unreal.EditorAssetLibrary.load_asset(path)
    assert texture, path
    texture.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
    if task.destination_name.startswith("Briefing_"):
        texture.set_editor_property("power_of_two_mode", unreal.TexturePowerOfTwoSetting.STRETCH_TO_POWER_OF_TWO)
        texture.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_SIMPLE_AVERAGE)
        texture.set_editor_property("filter", unreal.TextureFilter.TF_TRILINEAR)
        texture.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_BC7)
        texture.set_editor_property("never_stream", True)
        assert texture.blueprint_get_size_x() >= 1500 and texture.blueprint_get_size_y() >= 840, path
    else:
        assert (texture.blueprint_get_size_x(), texture.blueprint_get_size_y()) == (2048, 2048), path
    assert unreal.EditorAssetLibrary.save_loaded_asset(texture, False), path
    unreal.log("Navigation texture refreshed " + path)
