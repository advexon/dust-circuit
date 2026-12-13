"""Bake a single collision-free rally assembly in off-road chassis coordinates (cm).

The live showroom and rolling chassis share this mesh. RGB is linear albedo,
alpha identifies the lamp circuit and UV0 carries metallic and roughness.
No texture streaming, per-lamp material instances or dynamic lights are needed.
"""
import math
import unreal as u

folder = "/Game/DustCircuit/Grid"
assets = u.EditorAssetLibrary
assets.make_directory(folder)
edit = u.MaterialEditingLibrary
tools = u.AssetToolsHelpers.get_asset_tools()
name = "M_RallyTrim"
mat = (assets.load_asset(folder+"/"+name) if assets.does_asset_exist(folder+"/"+name)
       else tools.create_asset(name, folder, u.Material, u.MaterialFactoryNew()))
edit.delete_all_material_expressions(mat)


def node(kind, x, y):
    return edit.create_material_expression(mat, kind, x, y)


def channel(index, name):
    data = node(u.MaterialExpressionScalarParameter, -910, 50+130*index)
    data.set_editor_property("parameter_name", name)
    data.set_editor_property("use_custom_primitive_data", True)
    data.set_editor_property("primitive_data_index", index)
    return data


def shader(label, code, inputs, y, slot):
    expr = node(u.MaterialExpressionCustom, -360, y)
    expr.set_editor_property("description", label)
    expr.set_editor_property("output_type", u.CustomMaterialOutputType.CMOT_FLOAT3)
    pins = []
    for key, _, _ in inputs:
        pin = u.CustomInput()
        pin.set_editor_property("input_name", key)
        pins.append(pin)
    expr.set_editor_property("inputs", pins)
    expr.set_editor_property("code", code)
    for key, source, output in inputs:
        assert edit.connect_material_expressions(source, output, expr, key)
    assert edit.connect_material_property(expr, "", slot)


P = u.MaterialProperty
colors = node(u.MaterialExpressionVertexColor, -940, -290)
uv = node(u.MaterialExpressionTextureCoordinate, -940, -530)
assert edit.connect_material_property(colors, "", P.MP_BASE_COLOR)
for i, prop in enumerate((P.MP_METALLIC, P.MP_ROUGHNESS)):
    mask = node(u.MaterialExpressionComponentMask, -500, -520+i*140)
    for k, ch in enumerate("rgba"):
        mask.set_editor_property(ch, k == i)
    assert edit.connect_material_expressions(uv, "", mask, "")
    assert edit.connect_material_property(mask, "", prop)
shader("Tail, stop, reverse, clearance and running LEDs", """
float drive = (Circuit < 0.1) ? 1.8 : (Circuit < 0.3) ? 0.9 :
              (Circuit < 0.5) ? Reverse * 4.2 :
              (Circuit < 0.7) ? 0.85 + Brake * 6.2 :
              (Circuit < 0.9) ? Brake * 6.2 : 0.0;
return Tint * drive * (1.0 - Off);
""", [("Tint", colors, ""), ("Circuit", colors, "A"), ("Brake", channel(0, "Brake"), ""),
      ("Reverse", channel(1, "Reverse"), ""), ("Off", channel(2, "Off"), "")],
       -80, P.MP_EMISSIVE_COLOR)
edit.recompile_material(mat)
assert assets.save_loaded_asset(mat, False)

# Physical finishes. The last three entries are metallic, roughness and circuit.
black = (.017, .022, .024, .18, .61, 1.)
graphite = (.070, .082, .087, .50, .45, 1.)
alloy = (.41, .43, .42, .78, .36, 1.)
brushed = (.22, .239, .25, .66, .50, 1.)
rubber = (.036, .032, .028, .01, .84, 1.)
oxide = (.66, .106, .021, .24, .47, 1.)
amber = (1., .265, .018, .04, .25, .20)
red = (.93, .010, .004, .04, .21, .60)
stop = (.37, .009, .003, .07, .24, .80)
reverse = (.53, .54, .49, .18, .23, .40)
white = (.88, .84, .74, .09, .23, .02)
points, rgba, packed, triangles = [], [], [], []


def face(vertices, finish):
    first = len(points)
    for p in vertices:
        points.append(p)
        rgba.append((*finish[:3], finish[5]))
        packed.append(finish[3:5])
    for i in range(1, len(vertices)-1):
        triangles.append((first, first+i+1, first+i))


def billet(x, y, z, depth, width, height, finish, bevel=0., rake=0.):
    """Extruded panel with optional clipped corners and rearward rake."""
    a, b, r = width/2, height/2, bevel
    assert min(a, b) > r
    edge = [(-a, -b), (a, -b), (a, b), (-a, b)]
    if r:
        edge = [(-a+r, -b), (a-r, -b), (a, -b+r), (a, b-r),
                (a-r, b), (-a+r, b), (-a, b-r), (-a, -b+r)]
    rear, front = [[(x+side*depth/2+k*rake, y+j, z+k) for j, k in edge] for side in (-1, 1)]
    face(rear[::-1], finish)
    face(front, finish)
    for i in range(len(edge)):
        face((rear[i-1], rear[i], front[i], front[i-1]), finish)


def stud(x, y, z, size=.86):
    pts = [(x, y+size*math.cos(i*math.tau/6), z+size*math.sin(i*math.tau/6)) for i in range(6)]
    face(pts[::-1], alloy)


# Rear heat exchanger, upper intake slats and a recessed full-width brake bar.
billet(-126, 0, 123, 9, 101, 31, black, 4, .32)
for i in range(7):
    billet(-134.3+i*1.24, 0, 111.5+i*3.9, 1.7, 93, 1.27, brushed, .48)
for y in (-46, 0, 46):
    billet(-132.3, y, 123, 1.5, 2.7, 29, graphite, .75, .32)
billet(-123, 0, 141, 7, 70, 6.4, graphite, 1.4)
for i in range(-4, 5):
    billet(-127, i*7, 141, 1.6, 6.4, 2.7, stop, .52)
# Central skid plate/backing, kept clear of the race number at (-144, 0, 82).
billet(-167, 0, 51, 6, 91, 13, brushed, 3.5, -.62)
for y in (-30, -20, -10, 0, 10, 20, 30):
    billet(-170.6, y, 51, 1.5, 5.5, 6.5, black, 1.7, -.62)
for sign in (-1, 1):
    # Side-by-side segmented LEDs inside rubber-sealed, bevelled castings.
    y = 48*sign
    billet(-170, y, 91, 13, 37, 20, graphite, 4.7)
    billet(-176.5, y, 91, 2.3, 35, 17.5, black, 4)
    billet(-177.9, y, 91, 1.5, 31, 13.8, (.21, .011, .005, .04, .27, 1.), 3.5)
    for row in (-1, 1):
        for col in (-2, -1, 0, 1, 2):
            lamp = red if row > 0 or col >= 0 else reverse
            billet(-178.8, y+sign*col*5.47, 91+row*3.24, 1.3, 4.74, 3.92, lamp, .95)
    for dy in (-13, 13):
        for dz in (-6, 6):
            stud(-178.8, y+dy, 91+dz, .67)
    # External remounts keep the hanging rubber outside the suspension sweep.
    billet(-164, 67*sign, 59, 10, 24, 9, graphite, 2)
    billet(-179, 80*sign, 59, 26, 7, 6, brushed, 1)
    billet(-190, 92*sign, 58, 4.5, 44, 7, graphite, 1.7)
    billet(-192, 92*sign, 38, 1.4, 42, 40, rubber, 3.2, .08)
    billet(-193, 92*sign, 56, 2, 39, 3.3, brushed, .9)
    for dy in (-15, 0, 15):
        stud(-194.2, 92*sign+dy, 56)
    billet(-194.6, 92*sign, 23, .95, 34, 2.4, oxide, .7)
    # Front outriggers, cooling fins, segmented running lamps and tow clevis.
    billet(191, 41*sign, 92, 12, 25, 15, graphite, 3.5)
    billet(197, 41*sign, 92, 2.5, 23, 13, black, 3)
    for d in (-1, 0, 1):
        billet(198.5, (40+5*d)*sign, 92, 1.5, 4.4, 7.4, white, 1.65)
    billet(198.5, 50*sign, 92, 1.5, 2.1, 7.4, amber, .75)
    billet(191.3, 24*sign, 52, 14, 9, 13, oxide, 2.3)
    billet(198, 24*sign, 51, 1.2, 4, 6, black, 1.7)
billet(191.8, 0, 73, 5, 57, 29, black, 3)
for i in range(6):
    billet(195.2, 0, 63+i*4.15, 2.4, 51, 1.5, brushed, .46)

# Bake the four matching damage states so the normal driving shader is cheap.
def warp(point, shape):
    x, y, z = point
    front = x > 0
    if not shape & (1 if front else 2):
        return point
    w = min(1, max(0, (abs(x)-(62 if front else 57))/100))
    w = w*w*(3-2*w)
    return (x-(1 if front else -1)*w*(25+8*math.cos(y*.055)),
            y+w*6*math.sin(x*.082), z+w*(8+9*math.sin(x*.084+y*.045)))


def bake(shape, suffix):
    buf = u.GeometryScriptSimpleMeshBuffers()
    buf.vertices, buf.vertex_colors = [warp(p, shape) for p in points], rgba
    buf.triangles, buf.uv0 = triangles, packed
    mesh = u.DynamicMesh()
    mesh.append_buffers_to_mesh(buf)
    path = folder+"/SM_RallyTrim"+suffix
    if assets.does_asset_exist(path):
        result = assets.load_asset(path)
        _, status = u.GeometryScript_AssetUtils.copy_mesh_to_static_mesh(
            mesh, result, u.GeometryScriptCopyMeshToAssetOptions(), u.GeometryScriptMeshWriteLOD())
    else:
        options = u.GeometryScriptCreateNewStaticMeshAssetOptions()
        options.enable_recompute_normals = options.enable_recompute_tangents = True
        options.enable_collision = False
        result, status = u.GeometryScript_NewAssetUtils.create_new_static_mesh_asset_from_mesh(mesh, path, options)
    assert status == u.GeometryScriptOutcomePins.SUCCESS
    result.set_material(0, mat)
    assert assets.save_loaded_asset(result, False)
    assert result.get_num_triangles(0) == len(triangles)


for index, variant in enumerate(("", "Front", "Rear", "Both")):
    bake(index, variant)
u.log(f"RALLY_TRIM_READY {len(triangles)} triangles, four states, one material section each")
