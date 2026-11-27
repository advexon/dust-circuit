"""Bake distance LODs for repeated district props using Unreal's static mesh reducer."""
import unreal as u


def prepare(path):
    mesh = u.EditorAssetLibrary.load_asset(path)
    if not mesh:
        raise RuntimeError(f"Missing scenery mesh {path}")
    if mesh.get_num_lods() > 1 or mesh.get_editor_property("nanite_settings").get_editor_property("enabled"):
        return
    original = mesh.get_num_triangles(0)
    assert mesh.get_editor_property("lod_for_collision") == 0, path
    # The original mesh is used at vehicle range. Simplify only once the projected
    # bounding sphere is small. Keep more triangles around silhouettes on light props.
    fractions = (1., .50, .22, .10) if original >= 3500 else (1., .72, .45, .30)
    stages = [u.StaticMeshReductionSettings(percent_triangles=fraction, screen_size=size)
              for fraction, size in zip(fractions, (1., .13, .045, .014))]
    options = u.StaticMeshReductionOptions(auto_compute_lod_screen_size=False, reduction_settings=stages)
    editor = u.get_editor_subsystem(u.StaticMeshEditorSubsystem) or u.get_default_object(u.StaticMeshEditorSubsystem)
    assert editor.set_lods(mesh, options) == len(stages), path
    counts = [mesh.get_num_triangles(i) for i in range(mesh.get_num_lods())]
    if counts[0] != original or min(counts) < 12 or counts[-1] >= original:
        raise RuntimeError(f"Unexpected reduction for {path}: {original} -> {counts}")
    assert u.EditorAssetLibrary.save_loaded_asset(mesh, False), path
    u.log(f"SCENERY_LOD {path} {counts}")


district_art = "/Game/DustCircuit/Districts/Art/"
for name in ("Field_GraniteOutcrop", "Field_Scree", "Field_Snag", "Field_Jersey", "Field_FuelCan",
             "Field_FreightBox", "Field_Genset", "Field_Drum", "Field_GasBottle", "Tank", "Container", "Forklift"):
    prepare(district_art + "SM_" + name)
for name in ("Sandstone", "Boulder"):
    prepare("/Game/DustCircuit/Art/SM_" + name)
