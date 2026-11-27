"""Install the mountain-only HDR-derived panoramas prepared by bake_mountain_skies.py."""
from pathlib import Path

import unreal as u


project = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())).resolve()
folder = "/Game/DustCircuit/Districts/Art"
districts = ("Terrain001", "Terrain002")
lib = u.EditorAssetLibrary
edit = u.MaterialEditingLibrary
assets = u.AssetToolsHelpers.get_asset_tools()
levels = u.get_editor_subsystem(u.LevelEditorSubsystem)
actors = u.get_editor_subsystem(u.EditorActorSubsystem)


def panorama_texture(district):
    name = "T_MountainSky_" + district
    task = u.AssetImportTask()
    task.filename = str(project / "Saved/DistrictExpansion" / (name + ".png"))
    task.destination_path = folder
    task.destination_name = name
    task.replace_existing = True
    task.automated = True
    assets.import_asset_tasks([task])
    tex = lib.load_asset(folder + "/" + name)
    assert tex, name
    tex.set_editor_property("srgb", True)
    tex.set_editor_property("address_y", u.TextureAddress.TA_CLAMP)
    tex.set_editor_property("lod_group", u.TextureGroup.TEXTUREGROUP_SKYBOX)
    assert lib.save_loaded_asset(tex, False)
    return tex


def panorama_material(district, tex):
    name = "M_MountainSky_" + district
    path = folder + "/" + name
    mat = (lib.load_asset(path) if lib.does_asset_exist(path)
           else assets.create_asset(name, folder, u.Material, u.MaterialFactoryNew()))
    edit.delete_all_material_expressions(mat)
    mat.set_editor_property("shading_model", u.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property("two_sided", True)
    mat.set_editor_property("is_sky", True)
    sample = edit.create_material_expression(mat, u.MaterialExpressionTextureSample, -240, 0)
    sample.texture = tex
    assert edit.connect_material_property(sample, "RGB", u.MaterialProperty.MP_EMISSIVE_COLOR)
    edit.recompile_material(mat)
    assert lib.save_loaded_asset(mat, False)
    return mat


def sky_component():
    return next(a.static_mesh_component for a in actors.get_all_level_actors()
                if a.get_actor_label() == "Distant landscape")


for key in districts:
    material = panorama_material(key, panorama_texture(key))
    assert levels.load_level("/Game/DustCircuit/Districts/Royale/" + key)
    dome = sky_component()
    dome.modify()
    dome.set_material(0, material)
    assert levels.save_current_level()

for key in districts:
    assert levels.load_level("/Game/DustCircuit/Districts/Royale/" + key)
    assert sky_component().get_material(0).get_name() == "M_MountainSky_" + key
    u.log("MOUNTAIN_SKY_RELOADED " + key)
