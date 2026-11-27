"""Build the soft particulate material used by tires, impacts and broken crates."""
import math
from pathlib import Path
import random
import struct
import zlib
import unreal as u

folder = "/Game/DustCircuit/Art"
project = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
source = project / "Saved/Authoring/T_SuspendedDust.png"
source.parent.mkdir(parents=True, exist_ok=True)
rng = random.Random(704)
noise = [[rng.random() for _ in range(33)] for _ in range(33)]


def sample(x, y):
    i, j = int(x), int(y)
    fx, fy = x - i, y - j
    fx, fy = fx*fx*(3-2*fx), fy*fy*(3-2*fy)
    return ((1-fx)*noise[j][i] + fx*noise[j][i+1])*(1-fy) + ((1-fx)*noise[j+1][i] + fx*noise[j+1][i+1])*fy


def chunk(tag, data):
    return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag + data))


size = 128
pixels = bytearray()
for row in range(size):
    pixels.append(0)
    for col in range(size):
        x, y = (col+.5)/size, (row+.5)/size
        cloud = .55*sample(5*x+1, 5*y+1) + .3*sample(12*x, 12*y) + .15*sample(30*x, 30*y)
        radius = math.hypot(2*x-1, 2*y-1)
        coverage = max(0, min(1, (1-radius)*1.75 + (cloud-.56)*1.55))
        pixels.append(round(255*coverage*coverage*(3-2*coverage)*(.45+.55*cloud)) if radius < .97 else 0)
source.write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", size, size, 8, 0, 0, 0, 0)) +
                   chunk(b"IDAT", zlib.compress(bytes(pixels))) + chunk(b"IEND", b""))
assets = u.AssetToolsHelpers.get_asset_tools()
lib = u.EditorAssetLibrary
task = u.AssetImportTask()
task.filename, task.destination_path = str(source), folder
task.automated = task.replace_existing = task.save = True
assets.import_asset_tasks([task])
texture = lib.load_asset(folder + "/T_SuspendedDust")
texture.set_editor_property("srgb", False)
lib.save_loaded_asset(texture, False)
path = folder + "/M_SuspendedDust"
material = lib.load_asset(path) if lib.does_asset_exist(path) else assets.create_asset("M_SuspendedDust", folder, u.Material, u.MaterialFactoryNew())
edit = u.MaterialEditingLibrary
edit.delete_all_material_expressions(material)
material.set_editor_property("blend_mode", u.BlendMode.BLEND_TRANSLUCENT)
material.set_editor_property("shading_model", u.MaterialShadingModel.MSM_UNLIT)
material.set_editor_property("two_sided", True)
shape = edit.create_material_expression(material, u.MaterialExpressionTextureSample, -520, 170)
shape.texture = texture
shape.set_editor_property("sampler_type", u.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
color = edit.create_material_expression(material, u.MaterialExpressionVertexColor, -520, 0)
opacity = edit.create_material_expression(material, u.MaterialExpressionMultiply, -290, 140)
fade = edit.create_material_expression(material, u.MaterialExpressionDepthFade, -70, 140)
fade.set_editor_property("fade_distance_default", 26.)
assert edit.connect_material_expressions(shape, "R", opacity, "A")
assert edit.connect_material_expressions(color, "A", opacity, "B")
assert edit.connect_material_expressions(opacity, "", fade, "Opacity")
assert edit.connect_material_property(fade, "", u.MaterialProperty.MP_OPACITY)
assert edit.connect_material_property(color, "", u.MaterialProperty.MP_EMISSIVE_COLOR)
edit.recompile_material(material)
assert lib.save_loaded_asset(material, False)
u.log("CIRCUIT_SURFACE_EFFECT_READY")
