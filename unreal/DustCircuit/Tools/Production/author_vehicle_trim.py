"""Bake a single collision-free rally assembly in off-road chassis coordinates (cm).

The live showroom and rolling chassis share this mesh. RGB is linear albedo,
alpha identifies the lamp circuit and UV0 carries metallic and roughness.
Weathering uses two existing packed textures. No per-lamp material instances
or dynamic lights are needed.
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
# A loaded vehicle class pins the previous material graph. Deleting its
# expressions from an editor commandlet would invalidate rooted UObjects.
# Reconnect the paint outputs once and leave the live lamp circuit in place.
prior = edit.get_material_property_input_node(mat, P.MP_BASE_COLOR)
if not isinstance(prior, u.MaterialExpressionCustom):
    colors = node(u.MaterialExpressionVertexColor, -940, -290)
    uv = node(u.MaterialExpressionTextureCoordinate, -940, -530)
    pos = node(u.MaterialExpressionWorldPosition, -2020, -600)
    local = node(u.MaterialExpressionTransformPosition, -1800, -600)
    local.set_editor_property("transform_source_type", u.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_WORLD)
    local.set_editor_property("transform_type", u.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_LOCAL)
    assert edit.connect_material_expressions(pos, "", local, "")


    def scan(path, formula, sampler, height):
        projection = node(u.MaterialExpressionCustom, -1510, height)
        pin = u.CustomInput()
        pin.set_editor_property("input_name", "Loc")
        projection.set_editor_property("inputs", [pin])
        projection.set_editor_property("code", "return " + formula + ";")
        projection.set_editor_property("output_type", u.CustomMaterialOutputType.CMOT_FLOAT2)
        assert edit.connect_material_expressions(local, "", projection, "Loc")
        tex = node(u.MaterialExpressionTextureSample, -1210, height)
        tex.texture = assets.load_asset("/Game/DustCircuit/" + path)
        tex.sampler_type = sampler
        assert edit.connect_material_expressions(projection, "", tex, "UVs")
        return tex


    grain = scan("Armory/T_WorkedMetal", "float2(Loc.y+.67*Loc.x,Loc.z-.43*Loc.x)/84.",
                 u.MaterialSamplerType.SAMPLERTYPE_MASKS, -1070)
    dust = scan("Districts/Art/T_MountainGrain", "float2(.7*Loc.y-.82*Loc.x,Loc.z+.31*Loc.x)/67.",
                u.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR, -730)
    parts = [("Loc", local, ""), ("Grain", grain, "RGB"), ("Soil", dust, "RGB"),
             ("Circuit", colors, "A"), ("Finish", uv, "")]
    weather = """
    float coating=saturate(1.34-1.55*Finish.x);
    float low=1.-smoothstep(17.,112.,Loc.z+(Soil.g-.5)*32.);
    float dry=smoothstep(.38,.82,Soil.r*.78+Soil.g*.22+low*.17);
    float mud=step(.94,Circuit)*coating*(.03+.48*low)*dry;
    """
    shader("Abraded enamel and road grit", weather+"""
    float3 body=Tint*(1.+(Grain.r-.50)*1.29+(Soil.g-.5)*.25);
    body=lerp(body,float3(.45,.41,.34),Grain.b*.56*step(.94,Circuit));
    return lerp(body,float3(.155,.099,.057)*(.38+1.22*Grain.r),mud);
    """, parts+[("Tint", colors, "")], -1050, P.MP_BASE_COLOR)
    shader("Worn metal", weather+"return saturate(Finish.x*(1.-mud)).xxx;",
           parts, -740, P.MP_METALLIC)
    shader("Paint, alloy and rubber microsurface", weather+"""
    return saturate(Finish.y+(Grain.g-.5)*.53+(Soil.g-.5)*.18+.31*mud).xxx;
    """, parts, -410, P.MP_ROUGHNESS)
if not edit.get_material_property_input_node(mat, P.MP_EMISSIVE_COLOR):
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
    for index, p in enumerate(vertices):
        points.append(p)
        rgba.append((*finish[:3], finish[5]))
        # A small gradient keeps a defined tangent basis in this packed UV set.
        angle = math.tau*index/len(vertices)
        packed.append((finish[3]+.003*math.cos(angle), finish[4]+.003*math.sin(angle)))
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


# Chassis hardware uses the same metric frame as the vehicle skeleton.
# A rail may change tube section or material at each station. Transporting
# the same ring basis along it avoids twisted joins at tight bends.
charcoal = (.027, .033, .037, .24, .40, 1.)
titanium = (.286, .257, .208, .82, .36, 1.)
steel = (.126, .149, .172, .67, .34, 1.)
carbon = (.040, .043, .047, .27, .35, 1.)
heat = (.139, .112, .137, .77, .31, 1.)
bronze = (.46, .207, .049, .69, .32, 1.)
chrome = (.67, .71, .72, .88, .23, 1.)
soot = (.004, .004, .005, .09, .87, 1.)
webbing = (.016, .015, .014, .02, .83, 1.)
enamel = (.33, .032, .012, .21, .31, 1.)
cool = (.046, .102, .153, .55, .19, 1.)
ice = (.284, .361, .402, .23, .16, .02)
signal = (.57, .006, .003, .08, .19, .60)
lens = (.131, .005, .002, .11, .20, 1.)


def add(a, b):
    return tuple(x+y for x, y in zip(a, b))


def sub(a, b):
    return tuple(x-y for x, y in zip(a, b))


def scale(a, s):
    return tuple(x*s for x in a)


def unit(a):
    return scale(a, 1/math.sqrt(sum(x*x for x in a)))


def cross(a, b):
    x, y, z = a
    u, v, w = b
    return (y*w-z*v, z*u-x*w, x*v-y*u)


def ring(p, axis, tangent, radius, n):
    bitangent = cross(axis, tangent)
    return [add(p, add(scale(tangent, radius*math.cos(i*math.tau/n)),
                       scale(bitangent, radius*math.sin(i*math.tau/n)))) for i in range(n)]


def band(a, b, surface):
    for i in range(len(a)):
        face((a[i-1], a[i], b[i], b[i-1]), surface)


def rail(path, radius, finish, n=8, sealed=True):
    stations = []
    ref = (0, 0, 1)
    for j, pt in enumerate(path):
        t = unit(sub(path[min(j+1, len(path)-1)], path[max(0, j-1)]))
        if j == 0 and abs(t[2]) > .85:
            ref = (0, 1, 0)
        ref = unit(cross(cross(t, ref), t))
        stations.append(ring(pt, t, ref, radius, n))
        if j:
            band(stations[-2], stations[-1], finish)
    if sealed:
        face(stations[0][::-1], finish)
        face(stations[-1], finish)


def sleeve(a, b, low, high, r, finish, n=8):
    vec = sub(b, a)
    rail([add(a, scale(vec, low)), add(a, scale(vec, high))], r, finish, n)


def lathe(x, y, z, direction, profile, n=18, rake=0.):
    """Closed radial parts with beveled rims. The last material caps the end."""
    previous = None
    for length, radius, finish in profile:
        station = ring((x+direction*length, y, z), (direction, 0, 0), (0, 1, 0), radius, n)
        if rake:
            station = [(a+(c-z)*rake, b, c) for a, b, c in station]
        if previous:
            band(previous, station, finish)
        else:
            face(station[::-1], finish)
        previous = station
    face(previous, profile[-1][2])


def arch(x, y, z, radius, width, finish, n=16, rake=0.):
    # Rolled edging on the intake screen.
    def pt(a):
        return (x+rake*radius*math.sin(a), y+radius*math.cos(a), z+radius*math.sin(a))
    rail([pt(math.tau*i/n) for i in range(n+1)], width, finish, 5, False)


def side_panel(sign, contour, thickness, finish, edge):
    inside = [(x, sign*y, z) for x, y, z in contour]
    outside = [(x, sign*(y+thickness), z) for x, y, z in contour]
    normal = cross(sub(inside[1], inside[0]), sub(inside[2], inside[0]))
    if sign*normal[1] < 0:
        inside.reverse()
        outside.reverse()
    face(inside[::-1], finish)
    face(outside, finish)
    band(inside, outside, edge)


def fan(sign):
    y = sign*23.5
    # Two visible oil cooler rotors behind sloping mesh screens and a pressed lip.
    lathe(-136, y, 122.5, -1, [
        (-7, 14.8, graphite), (2.4, 16.3, steel), (3.6, 15.8, brushed),
        (3.6, 14.4, graphite), (3.1, 13.8, alloy), (.35, 13.8, soot)
    ], 24, .29)
    for blade in range(8):
        a = math.tau*blade/8
        def corner(u, r, d):
            z = math.sin(a+u)*r
            return (-136-d+.29*z, y+math.cos(a+u)*r, 122.5+z)
        face([corner(0, 2.7, 1.), corner(.42, 3., 1.82), corner(.72, 11.7, 1.8),
              corner(.65, 13.2, 1.5), corner(.29, 13.2, .9)], steel)
    lathe(-136, y, 122.5, -1, [(.4, 4.3, black), (2.7, 4.3, carbon),
        (3.5, 3.9, brushed), (3.8, 1.9, graphite)], 12, .29)
    for r in (6.6, 10.8):
        arch(-140.3, y, 122.5, r, .30, graphite, 20, .29)
    for i in range(3):
        a = math.tau*(i+.25)/3
        v, w = math.cos(a), math.sin(a)
        rail([(-140.9+.29*w*d, y+v*d, 122.5+w*d) for d in (1, 15.1)], .57, brushed, 6)
    lathe(-140.6, y, 122.5, -1, [(0, 1.8, graphite), (1.4, 1.8, titanium)], 6)


def rear_assembly():
    # Wide intake with a sloping upper seal and an independent centre brake strip.
    billet(-126, 0, 123, 10, 97, 35, black, 5, .29)
    billet(-132, 0, 123, 3, 96, 34, graphite, 5, .29)
    billet(-134, 0, 123, 2.3, 92, 32, soot, 4, .29)
    for z in (109, 113, 117, 121, 125, 129, 133, 137):
        billet(-135.5+(z-123)*.29, 0, z, 1., 87, 1., steel, .22)
    billet(-137, 0, 123, 2.8, 3.4, 33.8, brushed, .8, .29)
    billet(-126, 0, 141.5, 8, 77, 6.7, charcoal, 1.8)
    billet(-130, 0, 141.5, 1.1, 72, 4.3, lens, 1.2)
    for i in range(-5, 6):
        billet(-130.65, 6.32*i, 141.5, 1.1, 5.55, 2.3, stop, .47)
    for sign in (-1, 1):
        fan(sign)
        # Wrapped pipes and anodized couplers on the cooler corners.
        path = [(-127, 46*sign, 132), (-128, 51*sign, 132), (-132, 54*sign, 129),
                (-144, 55*sign, 111), (-149, 54*sign, 107), (-153, 47*sign, 105),
                (-153, 35*sign, 104)]
        rail(path, 2.65, enamel, 10)
        for offset in (.04, .83):
            sleeve(path[2], path[3], offset, offset+.096, 3.2, brushed, 10)
        sleeve(path[5], path[6], .17, .53, 3.1, titanium, 8)
        for z in (111, 134):
            stud(-135.8+.29*(z-123), sign*43, z, .83)
    # The numbered race plate occupies x=-144, z=68 to 96.
    billet(-162, 0, 50, 9., 105, 14, graphite, 4., -.52)
    billet(-168, 0, 51, 4., 88, 12, brushed, 3., -.52)
    for y in (-33, -25, -17, -9, 9, 17, 25, 33):
        billet(-170.2, y, 51, 1.4, 4.4, 7.7, black, 1.9, -.52)
    rail([(-169, -4, 54), (-176, -4, 54), (-181, -4, 51), (-182, -2, 46),
          (-182, 2, 46), (-181, 4, 51), (-176, 4, 54), (-169, 4, 54)], 1.5, oxide, 8)
    for sign in (-1, 1):
        # Exhaust sleeves in a heat-shielded lower crossmember.
        y = sign*43
        billet(-165, y, 67, 9, 31, 19.5, charcoal, 4.1)
        billet(-170, y, 67, 1.5, 28, 17, brushed, 4)
        billet(-171, y, 67, 1.7, 24, 14.7, soot, 3.5)
        for pair in (-1, 1):
            lathe(-170, y+sign*pair*5.7, 67, -1, [(0, 5.45, graphite), (3, 5.45, heat),
                (3.5, 5.3, titanium), (6.8, 5.2, steel), (7.6, 5.36, titanium),
                (8.2, 4.81, alloy), (8.3, 4.33, brushed), (6.7, 4.33, graphite),
                (1.4, 3.9, soot)], 16, -.23)
        for dy in (-11.5, 11.5):
            stud(-171.15, y+dy, 72.5, .73)
        # Side running lights, with a recessed smoked surround, red U strip
        # and secondary reversing insert. Keep the LEDs on their original CPD.
        y = 48*sign
        billet(-168.7, y, 91, 14.5, 38, 20.4, graphite, 5.6)
        billet(-175.5, y, 91, 2.1, 36, 19.4, steel, 5.4)
        billet(-176.8, y, 91, 1.7, 34.2, 17.8, rubber, 4.5)
        billet(-177.6, y, 91, 1.3, 31.5, 15.4, lens, 4.2)
        billet(-178.1, y, 91, 1.2, 26, 9, soot, 2.6)
        for row in (-1, 1):
            billet(-178.8, y, 91+row*5.4, 1.3, 24., 1.75, signal, .8)
            for i in range(3):
                billet(-178.8, y+sign*(12.8+i*.84), 91+row*(4.8-i*1.2), 1.1, 1.93, 1.88, signal, .6)
        billet(-178.9, y+sign*14.6, 91, 1.3, 1.95, 4.2, signal, .67)
        for i in range(6):
            surface = reverse if i<2 else red
            billet(-178.92, y+sign*(i-2.5)*3.65, 91, 1.2, 2.83, 4.3, surface, .83)
        for dy in (-14, 14):
            for dz in (-6, 6):
                stud(-178.1, y+dy, 91+dz, .63)
        # A stamped shoulder shroud keeps debris away from the lights.
        rail([(-143, 61*sign, 102), (-168, 66*sign, 101), (-176, 62*sign, 101),
              (-178, 56*sign, 102), (-178, 34*sign, 102), (-174, 28*sign, 98)],
             1.5, carbon, 8)
        # Rear wheel centre sits at x=-149. The hanging rubber runs behind
        # the swept tire rather than through its inner tread.
        rail([(-164, 54*sign, 57), (-172, 66*sign, 62), (-199, 79*sign, 62),
              (-206, 92*sign, 62), (-206, 130*sign, 62)], 2.45, steel, 8)
        yc = 111*sign
        billet(-206, yc, 60, 5, 47, 8, graphite, 2.2)
        billet(-210, yc, 40, 1.4, 44, 44, rubber, 3.9, .13)
        billet(-208.5, yc, 58, 2, 42, 3.5, titanium, .9)
        for dy in (-17, -6, 6, 17):
            stud(-209.7, yc+dy, 58, .95)
        for i in (-2, -1, 0, 1, 2):
            billet(-211.1, yc+i*7.3, 40, 1.04, 1.8, 25.5, charcoal, .8, .13)
        billet(-213.4, yc, 23, 1.2, 34, 2.6, oxide, .85)
        for i in (-1, 1):
            billet(-214.1, yc+i*15, 23, .42, 2, 1.8, amber, .4)


def cabin(sign):
    # A woven window net slopes inward with the cage and leaves the front open.
    def window(t, w):
        left = (-48+w*5, 80-w*14, 99+w*47)
        right = (47-w*9, 74-w*12, 97+w*50)
        x, y, z = add(scale(left, 1-t), scale(right, t))
        return (x, y*sign, z)
    for i in range(8):
        a, b = window(i/7, 0), window(i/7, 1)
        rail([a, b], 1.2 if i in (0, 7) else .78, webbing, 4)
        if i in (0, 3, 6, 7):
            sleeve(a, b, .86, .95, 1.65, titanium, 4)
    for j in range(5):
        a, b = window(0, j/4), window(1, j/4)
        rail([a, b], 1.13 if j in (0, 4) else .82, webbing, 4)
    a, b = window(0, 1), window(1, 1)
    for t in (0, .4, .88):
        p = add(scale(a, 1-t), scale(b, t))
        rail([p, add(p, (0, sign*1., 5.8))], 1.67, enamel, 5)

    # Pressed side cowling covers the empty footwell ahead of the door.
    def pod(x, z, edge=0.):
        return (x, 71.-(x-50)*.46+(z-56)*.073+edge, z)
    side_panel(sign, [pod(49, 55), pod(87, 55), pod(107, 72), pod(107, 101),
                      pod(51, 94)], 1.8, carbon, graphite)
    side_panel(sign, [pod(56, 66, 2), pod(83, 66, 2), pod(100, 80, 2),
                      pod(100, 94, 2), pod(59, 90, 2)], .5, steel, black)
    for i in range(4):
        x = 60+8.1*i
        side_panel(sign, [pod(x, 71, 2.7), pod(x+4.8, 71, 2.7),
                          pod(x+9.5, 88, 2.7), pod(x+4.7, 88, 2.7)],
                   1.5, soot, alloy)
    # Door sill protection and a lightweight perforated side step.
    rail([(-86, 69*sign, 54), (-61, 83*sign, 48), (-50, 86*sign, 46),
          (36, 81*sign, 46), (54, 77*sign, 49), (82, 57*sign, 54)], 2.79, graphite, 10)
    rail([(-62, 73*sign, 53), (-49, 91*sign, 54), (-40, 95*sign, 54),
          (31, 91*sign, 54), (48, 84*sign, 53), (64, 60*sign, 52)], 1.84, titanium, 8)
    for x in range(-40, 36, 11):
        y = 92.6-.057*x
        rail([(x, (y-24)*sign, 53), (x, y*sign, 53)], 1.41, steel, 6)
    # Exterior cage mirror, curved metal stem, inset tinted glass, indicator.
    rail([(47, 75*sign, 100), (46, 82*sign, 105), (43, 88*sign, 116),
          (40, 92*sign, 118)], 1.42, steel, 8)
    billet(41, 97*sign, 118, 9, 20, 13, graphite, 4)
    billet(36, 97*sign, 118, 1.8, 19, 12.5, rubber, 3.5)
    billet(34.9, 97*sign, 118, 1, 16.7, 10.6, cool, 2.7)
    billet(45.65, 101*sign, 117, .82, 10.2, 1.5, amber, .52)
    # Quarter intake slots and a spiral-shielded remote reservoir aft of
    # the cockpit. Leave the number patch and the wheel travel unobstructed.
    rail([(-90, 77*sign, 94), (-101, 78*sign, 86),
          (-114, 74*sign, 68), (-119, 62*sign, 58)], 2.7, steel, 8)
    a, b = (-110, 75*sign, 79), (-127, 76*sign, 117)
    sleeve(a, b, 0., 1., 4.7, brushed, 12)
    for lo, hi, r, finish in [(0, .07, 5.01, bronze), (.12, .20, 5.2, carbon),
                               (.31, .72, 4.86, graphite), (.40, .43, 5., oxide),
                               (.79, .86, 5.2, black), (.93, 1., 5.1, bronze)]:
        sleeve(a, b, lo, hi, r, finish, 12)
    rail([b, (-129, 73*sign, 121), (-128, 68*sign, 123), (-123, 65*sign, 121)],
         1.2, rubber, 7)


def nose():
    # Split grille recessed into a rounded surround with a dark mesh behind.
    billet(192, 0, 75, 8, 62, 34, charcoal, 6, -.12)
    billet(196, 0, 75, 3, 57, 30.5, steel, 5, -.12)
    billet(198, 0, 75, 2, 54, 28, soot, 4, -.12)
    for i in range(8):
        z = 63.7+i*3.16
        billet(199.5-(z-75)*.12, 0, z, 1.56, 49, .84, graphite, .28)
    for i in range(-5, 6):
        billet(200.3, i*4.52, 75, 1.55, .83, 25, graphite, .26, -.12)
    billet(200.75, 0, 75, 2.6, 9.5, 8, black, 1.8, -.12)
    for x in range(-1, 2):
        rail([(202.4, x*2.16-1, 72.8), (202., x*2.16+1, 77.2)], .6, oxide, 5)
    # Narrow tubular front guard and a swept lower skid.
    for sign in (-1, 1):
        rail([(173, 43*sign, 59), (198, 50*sign, 58), (206, 49*sign, 61),
              (211, 42*sign, 63), (211, 0, 63)], 2.74, steel, 10)
        rail([(182, 25*sign, 53), (200, 32*sign, 57), (207, 34*sign, 69),
              (205, 33*sign, 84), (198, 32*sign, 87)], 1.78, graphite, 8)
        # Recovery eyes have a real aperture through the loop.
        rail([(186, 24*sign, 55), (195, 24*sign, 57), (202, 24*sign, 54),
              (204, 24*sign, 51), (201, 24*sign, 47), (194, 24*sign, 46),
              (187, 24*sign, 48)], 2., oxide, 9)
        rail([(185, 18*sign, 51), (185, 29*sign, 51)], 2.15, titanium, 8)
        # Twin recessed projector lamps with outer metallic ring, black
        # weather seal and a subdued running light behind the front lip.
        y = 41*sign
        billet(190, y, 93, 15.8, 29, 17, carbon, 5.2)
        billet(197, y, 93, 3, 28, 15.5, steel, 5)
        billet(198.5, y, 93, 1.5, 26.8, 14.7, black, 4.6)
        for dy in (-6.3, 6.3):
            lathe(198.7, y+dy, 93, 1, [(0, 6.18, black), (2.5, 6.18, graphite),
                (3.3, 5.72, brushed), (3.3, 5.18, ice), (2.3, 4.95, carbon),
                (1., 4.28, black), (.82, 3.73, titanium), (1.4, 3.14, chrome),
                (2.3, 2.77, white), (2.9, 1.62, white)], 16)
        billet(197, 55*sign, 93.3, 3.6, 2.3, 8.7, amber, .95)
        for i in range(4):
            billet(184.6+2.85*i, y, 101.6, 1.18, 17, 1.1, graphite, .48)
        # Cable guards hug the shock tower, away from the steerable wheels.
        rail([(115, 39*sign, 98), (125, 43*sign, 97),
              (149, 42*sign, 94), (162, 44*sign, 90)], 1.7, enamel, 8)
        for x in (128, 143):
            rail([(x, 43*sign, 94), (x, 43*sign, 98)], 2.0, graphite, 6)
    billet(191, 0, 49, 8, 33, 17, brushed, 3., .74)
    for y in (-11, -6, -1, 4, 9):
        billet(195, y, 49, 1.84, 2.7, 10, graphite, 1.12, .74)


rear_assembly()
for side in (-1, 1):
    cabin(side)
nose()


# Bake the four matching damage states so the normal driving shader is cheap.
def warp(point, shape):
    x, y, z = point
    front = x > 0
    if not shape & (1 if front else 2):
        return point
    w = min(1, max(0, (abs(x)-(62 if front else 57))/100))
    w = w*w*(3-2*w)
    # The rubber hangers ride behind the rear wheels. Keep them clear of
    # the rolling tread when the rest of the rear cage crumples forward.
    if not front:
        w *= min(1., max(0., (86-abs(y))/25.))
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
    assert result.get_num_sections(0) == 1


assert len(triangles) < 14000
for index, variant in enumerate(("", "Front", "Rear", "Both")):
    bake(index, variant)
u.log(f"RALLY_TRIM_READY {len(triangles)} triangles, four states, one material section each")
