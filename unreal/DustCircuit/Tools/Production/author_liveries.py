"""Unreal Python commandlet for the UV-painted buggy fleet.

Runs the companion offline baker with a Python installation containing numpy,
scipy, Pillow and OpenCV. Set DUST_CIRCUIT_ART_PYTHON to select its interpreter.
The only packaged outputs are standard texture and material-instance assets.
"""
import json
import os
from pathlib import Path
import subprocess

import unreal as u

project = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())).resolve()
work = project/"Saved/LiveryAuthoring"
work.mkdir(parents=True, exist_ok=True)
folder = "/Game/DustCircuit/Liveries"
assets = u.EditorAssetLibrary
edit = u.MaterialEditingLibrary
tools = u.AssetToolsHelpers.get_asset_tools()
assets.make_directory(folder)
parents = (("", "Main", "T_OffroadCar_Body_D.tga"), ("_Side", "Seats", "Seats_D.tga"),
           ("_Hood", "Suspension", "Suspension_D.tga"))
styles = ("Foundry", "Breakwater", "Alpine", "NightSignal")


def stock_material(slug):
    return assets.load_asset("/Game/Vehicles/OffroadCar/Materials/MI_OffroadCar_"+slug)


def prepare_artwork():
    shell = assets.load_asset("/Game/Vehicles/OffroadCar/SM_Offroad_Body")
    mesh = u.DynamicMesh()
    _, result = u.GeometryScript_AssetUtils.copy_mesh_from_static_mesh(
        shell, mesh, u.GeometryScriptCopyMeshFromAssetOptions(), u.GeometryScriptMeshReadLOD())
    assert result == u.GeometryScriptOutcomePins.SUCCESS
    data = []
    for i in range(mesh.get_triangle_count()):
        slot, valid = mesh.get_triangle_material_id(i)
        if not valid or slot not in (0, 2, 3):
            continue
        _, *vertices = mesh.get_triangle_positions(i)
        *uvs, valid = mesh.get_triangle_u_vs(0, i)
        if valid:
            values = [[round(v.x, 3), round(v.y, 3), round(v.z, 3),
                       round(t.x, 7), round(t.y, 7)] for v, t in zip(vertices, uvs)]
            data.append((slot, values))
    (work/"SM_Offroad_Body.json").write_text(json.dumps(data, separators=(",", ":")))
    for _, parent, name in parents:
        export = u.AssetExportTask()
        export.object = edit.get_material_instance_texture_parameter_value(stock_material(parent), "Base_Tex")
        export.filename = str(work/name)
        export.automated = True
        export.prompt = False
        export.replace_identical = True
        assert u.Exporter.run_asset_export_task(export), name
    python = os.environ.get("DUST_CIRCUIT_ART_PYTHON")
    command = [python] if python else ["py", "-3"]
    command += [str(project/"Tools/Production/paint_livery_atlases.py"), str(work)]
    subprocess.run(command, check=True)


def import_artwork():
    jobs = []
    for style in styles:
        for suffix, _, _ in parents:
            name = "T_Livery_"+style+suffix
            job = u.AssetImportTask()
            job.filename = str(work/(name+".png"))
            job.destination_path = folder
            job.destination_name = name
            job.automated = True
            job.replace_existing = True
            job.save = False
            jobs.append(job)
    tools.import_asset_tasks(jobs)
    for style in styles:
        for suffix, parent, _ in parents:
            name = "MI_Livery_"+style+suffix
            texture = assets.load_asset(folder+"/T_Livery_"+style+suffix)
            assert texture
            texture.srgb = True
            texture.compression_settings = u.TextureCompressionSettings.TC_DEFAULT
            assert assets.save_loaded_asset(texture, False)
            instance = (assets.load_asset(folder+"/"+name) if assets.does_asset_exist(folder+"/"+name)
                        else tools.create_asset(name, folder, u.MaterialInstanceConstant,
                                                u.MaterialInstanceConstantFactoryNew()))
            edit.set_material_instance_parent(instance, stock_material(parent))
            edit.set_material_instance_texture_parameter_value(instance, "Base_Tex", texture)
            edit.update_material_instance(instance)
            assert assets.save_loaded_asset(instance, False)
            assert edit.get_material_instance_texture_parameter_value(instance, "Base_Tex") == texture
            u.log("LIVERY READY "+instance.get_path_name())


if not u.SystemLibrary.parse_param(u.SystemLibrary.get_command_line(), "CircuitImportBakedLiveries"):
    prepare_artwork()
import_artwork()
