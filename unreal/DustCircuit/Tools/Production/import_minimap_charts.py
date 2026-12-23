"""Import the charts drawn by bake_minimap_charts.py. Run with the PythonScript commandlet."""
from pathlib import Path
import unreal as u

project = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())).resolve()
folder = "/Game/DustCircuit/Navigation"
for source in sorted((project/"Saved/Authoring/charts").glob("*_*.png")):
    task = u.AssetImportTask()
    task.filename, task.destination_name, task.destination_path = str(source), source.stem, folder
    task.automated = task.replace_existing = task.save = True
    u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    chart = u.EditorAssetLibrary.load_asset(folder+"/"+source.stem)
    assert chart, source
    chart.set_editor_property("lod_group", u.TextureGroup.TEXTUREGROUP_UI)
    chart.set_editor_property("compression_settings", u.TextureCompressionSettings.TC_BC7)
    # The same chart is drawn from 250 m across down to a thumbnail, so it needs mips.
    chart.set_editor_property("mip_gen_settings", u.TextureMipGenSettings.TMGS_SIMPLE_AVERAGE)
    chart.set_editor_property("filter", u.TextureFilter.TF_TRILINEAR)
    chart.set_editor_property("address_x", u.TextureAddress.TA_CLAMP)
    chart.set_editor_property("address_y", u.TextureAddress.TA_CLAMP)
    chart.set_editor_property("never_stream", True)
    assert u.EditorAssetLibrary.save_loaded_asset(chart, False), source
    u.log(f"SPECTACLE chart {source.stem} {chart.blueprint_get_size_x()}")
