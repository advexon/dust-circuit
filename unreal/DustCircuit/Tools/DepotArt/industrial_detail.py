"""Bake nonblocking depot trim and ground detail with UE 5.5 Geometry Script.

Run in the editor after install_depot.py. Units are centimetres. Rebuilds reuse
asset paths and replace only actors tagged DepotIndustrialTrim. All hardware
on an assembly shares one section and the existing scanned paint material.
"""
from collections import Counter
import json
import os
import re
from math import cos, sin, tau, atan2, degrees, hypot
from pathlib import Path
import random
import sys
import unreal as u

PROJECT = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())).resolve()
sys.path.insert(0, str(PROJECT / "Tools/DepotArt"))
from apron_ground import read_surfaces, surface_z

LIB = u.EditorAssetLibrary
ACTORS = u.get_editor_subsystem(u.EditorActorSubsystem)
LEVELS = u.get_editor_subsystem(u.LevelEditorSubsystem)
ROOT = "/Game/DustCircuit/Depot/Detail"
MAPS = "/Game/DustCircuit/Districts/Royale/"
TAG = "DepotIndustrialTrim"
REUSE = os.environ.get("DUST_TRIM_REUSE") == "1"
PAINT = LIB.load_asset("/Game/DustCircuit/Districts/Art/M_Field_WeatheredPaint")
assert PAINT
LIB.make_directory(ROOT)
INK = (.024, .031, .033)
RUBBER = (.013, .016, .018)
METAL = (.19, .224, .214)
ZINC = (.44, .465, .42)
IVORY = (.79, .70, .50)
SAFETY = (.91, .405, .037)
RUST = (.33, .086, .033)
DISTRICTS = {
    "CinderBasin": ((.81, .204, .024), (.29, .177, .10)),
    "WhiteoutRelay": ((.038, .214, .348), (.46, .51, .53)),
    "TidebreakPort": ((.019, .30, .265), (.138, .143, .126)),
    "EmberCaldera": ((.51, .05, .031), (.087, .078, .078)),
}


class Batch:
    def __init__(self):
        self.points, self.colors, self.triangles, self.uv = [], [], [], []

    def quad(self, a, b, c, d, color):
        # Counterclockwise model faces, clockwise Unreal front faces.
        i = len(self.points)
        self.points.extend((a, b, c, d))
        self.colors.extend([(*color, 1.)] * 4)
        self.uv.extend(((0, 0), (1, 0), (1, 1), (0, 1)))
        self.triangles.extend(((i, i + 2, i + 1), (i, i + 3, i + 2)))

    def box(self, center, size, color, yaw=0.):
        x, y, z = center
        a, b, h = (v * .5 for v in size)
        c, s = cos(yaw), sin(yaw)
        p = [(x + c*i - s*j, y + s*i + c*j, z + k)
             for k in (-h, h) for i, j in ((-a, -b), (a, -b), (a, b), (-a, b))]
        self.quad(*p[3::-1], color)
        self.quad(*p[4:], color)
        for i in range(4):
            j = (i + 1) % 4
            self.quad(p[i], p[j], p[j+4], p[i+4], color)

    def tube(self, x, y, base, height, radius, color, segments=10, inner=0.):
        # Rings with an open centre also form wheels, roof curbs and fan shrouds.
        def section(angle):
            return [(x + r*cos(angle), y + r*sin(angle), z) for r, z in (
                (radius, base), (radius, base + height), (inner, base + height), (inner, base))]
        a = section(0.)
        for i in range(1, segments+1):
            b = section(i*tau/segments)
            self.quad(a[0], b[0], b[1], a[1], color)
            if inner:
                self.quad(a[1], b[1], b[2], a[2], color)
                self.quad(a[2], b[2], b[3], a[3], color)
                self.quad(a[3], b[3], b[0], a[0], color)
            else:
                for aa, bb, mid in ((a[1], b[1], a[2]), (b[0], a[0], a[3])):
                    j = len(self.points)
                    self.points.extend((aa, bb, mid))
                    self.uv.extend(((0, 0), (1, 0), (.5, 1)))
                    self.colors.extend([(*color, 1.)] * 3)
                    self.triangles.append((j, j+2, j+1))
            a = b

    def bake(self, name):
        path = ROOT + "/SM_" + name
        if REUSE and LIB.does_asset_exist(path):
            cached = LIB.load_asset(path)
            assert cached and cached.get_num_triangles(0)==len(self.triangles), path
            return cached
        buf = u.GeometryScriptSimpleMeshBuffers()
        buf.vertices, buf.vertex_colors = self.points, self.colors
        buf.triangles, buf.uv0 = self.triangles, self.uv
        mesh = u.DynamicMesh()
        mesh.append_buffers_to_mesh(buf)
        if LIB.does_asset_exist(path):
            asset = LIB.load_asset(path)
            _, status = u.GeometryScript_AssetUtils.copy_mesh_to_static_mesh(
                mesh, asset, u.GeometryScriptCopyMeshToAssetOptions(), u.GeometryScriptMeshWriteLOD())
        else:
            opt = u.GeometryScriptCreateNewStaticMeshAssetOptions()
            opt.enable_recompute_normals = opt.enable_recompute_tangents = True
            opt.enable_collision = False
            asset, status = u.GeometryScript_NewAssetUtils.create_new_static_mesh_asset_from_mesh(mesh, path, opt)
        assert status == u.GeometryScriptOutcomePins.SUCCESS, path
        asset.set_material(0, PAINT)
        assert LIB.save_loaded_asset(asset, False)
        assert asset.get_num_triangles(0) > 0, name
        return asset


def workshop(accent):
    m = Batch()
    # Galvanised drip edges, service-door lintels, caged lamps and corner protection.
    for side in (-1, 1):
        m.box((0, side * 447, 408), (1477, 10, 20), accent)
        m.box((0, side * 447, 420), (1479, 13, 5), ZINC)
        m.box((side*735, 0, 407), (12, 895, 21), INK)
        m.box((side*740, 0, 416), (12, 896, 9), accent)
        m.box((side*752, 132, 360), (90, 594, 11), METAL)
        m.box((side*796, 132, 360), (6, 594, 16), accent)
        for y in (-84, 128, 334):
            m.box((side*742, y, 349), (33, 100, 13), INK)
            m.box((side*755, y, 346), (12, 87, 9), IVORY)
        for y in (-169, 399):
            x = side*768
            m.tube(x, y, -50, 157, 12, SAFETY)
            m.tube(x, y, -40, 70, 17, METAL)
            for z in (57, 84):
                m.tube(x, y, z, 13, 12.8, INK)
        m.tube(side*671, side*442, -38, 442, 7, METAL)
        for z in (52, 214, 338):
            m.tube(side*671, side*442, z, 9, 9, INK)
    # Air-handling unit with projecting duct, twin fan grilles and a pair of stacks.
    m.box((176, -26, 420), (372, 213, 42), INK)
    m.box((176, -26, 484), (360, 193, 103), ZINC)
    m.box((-100, -26, 451), (207, 110, 92), METAL)
    for x in (-183, -103, -25):
        m.box((x, -26, 451), (8, 117, 99), ZINC)
    for y in (-124, 72):
        m.box((176, y, 484), (321, 7, 61), INK)
        for k in range(6):
            m.box((176, y, 459+k*10), (324, 12, 4), METAL)
    for x in (98, 254):
        m.tube(x, -26, 532, 10, 64, INK, 16)
        m.tube(x, -26, 538, 18, 67, METAL, 16, 60)
        for i in range(5):
            m.box((x, -26, 553), (126, 4, 4), ZINC, i*tau/10)
    for x, top in ((-507, 628), (-404, 579)):
        m.tube(x, 167, 400, top-400, 29, METAL)
        m.tube(x, 167, 411, 34, 45, INK)
        m.tube(x, 167, top-62, 33, 30, accent)
        m.tube(x, 167, top-8, 16, 38, INK)
        m.tube(x, 167, top+8, 8, 42, ZINC)
    # Tire stacks against the blank wall, kept within the original corner envelope.
    for n, count in enumerate((4, 3, 2)):
        x, y = -752, -349 + n*75
        for i in range(count):
            z = 22*i - 6
            m.tube(x, y, z, 20, 36, RUBBER, 14, 18)
            m.tube(x, y, z+17, 5, 34, INK, 14, 19)
    return m


def vessel(accent):
    m = Batch()
    # Spaced stanchions with elliptical safety rails and a ladder break on +X.
    span = tau - .27
    for i in range(24):
        angle = .135 + span * i/23
        m.box((435*cos(angle), 435*sin(angle), 926), (6, 7, 139), METAL, angle)
        if i:
            mid = angle - span/46
            for z, width, color in ((895, 18, accent), (936, 5, ZINC), (995, 7, SAFETY)):
                m.box((432*cos(mid), 432*sin(mid), z), (7, 119, width), color, mid)
    for y in (-31, 31):
        m.box((471, y, 506), (8, 7, 984), SAFETY)
        for z in (73, 238, 416, 590, 799, 884):
            m.box((451, y, z), (46, 7, 6), METAL)
    for i in range(30):
        m.box((469, 0, 35 + 29*i), (6, 64, 5), ZINC)
    # Inspection port, flanges, vent and paired vertical transfer lines.
    m.tube(255, 0, 872, 66, 53, METAL, 16)
    m.tube(255, 0, 932, 12, 60, INK, 16)
    m.tube(255, 0, 944, 7, 55, ZINC, 16)
    for j in range(10):
        m.tube(255+47*cos(j*tau/10), 47*sin(j*tau/10), 951, 4, 4, INK, 6)
    for x in (-54, 54):
        m.tube(x, -474, -30, 959, 17, METAL)
        for z in (145, 343, 520, 774, 892):
            m.tube(x, -474, z, 13, 22, accent)
            m.box((x, -453, z), (27, 65, 9), INK)
        m.box((x, -435, 921), (35, 93, 32), METAL)
        m.box((x, -393, 892), (35, 33, 64), METAL)
    return m


def freight(accent):
    m = Batch()
    for side in (-1, 1):
        # End-door locking rods and split handles, reflectors, corner castings.
        x = side*611
        for y in (-102, -26, 26, 102):
            m.box((x, y, 131), (6, 6, 241), ZINC)
            for z in (21, 135, 241):
                m.box((x, y, z), (8, 11, 12), INK)
        for sign in (-1, 1):
            m.box((x+side*3, sign*48,  90), (8, 51, 6), INK)
            m.box((x+side*7, sign*68, 90), (6, 16, 8), SAFETY)
            for z in (8, 258):
                m.box((x-side*6, sign*129, z), (22, 17, 18), METAL)
            for i in range(5):
                m.box((sign*(119+i*102), side*139, 19), (39, 4, 7), IVORY if i%2 else SAFETY)
        # Painted slashes on the long ribs, a stencilled cargo plate and ID bars.
        for i in range(3):
            t = 434 - i*69
            x, y = side*t, side*140
            dx = side*39
            m.quad((x, y,  50), (x+dx, y, 50), (x+dx*2.5, y, 204),
                   (x+dx*1.5, y, 204), accent if i==1 else IVORY)
        m.box((-side*477, side*140, 187), (133, 4, 65), INK)
        for i in range(4):
            m.box((-side*479, side*143, 211-i*16), (107-13*i, 3, 5), IVORY)
    return m


def shale(m, rng, x, y, z, r, color):
    """Build chipped, half-buried aggregate with a broken crown."""
    yaw = rng.uniform(0., tau)
    a = rng.uniform(.52, .95)
    c, s = cos(yaw), sin(yaw)
    h = rng.uniform(.35, .77)
    lows, highs = [], []
    for u0, v0 in ((-1,-1), (1,-1), (1,1), (-1,1)):
        dx, dy = u0*r*rng.uniform(.65, 1.), v0*r*a*rng.uniform(.52, 1.)
        tx, ty = c*dx-s*dy, s*dx+c*dy
        lows.append((x+tx, y+ty, z-r*.32))
        highs.append((x+tx*.6+r*.1, y+ty*.6, z+r*h*rng.uniform(.52, 1.)))
    shade = rng.uniform(.50, 1.35)
    stone = tuple(min(.8, val*shade) for val in color)
    m.quad(*highs, stone)
    for i in range(4):
        j = (i+1) % 4
        m.quad(lows[i], lows[j], highs[j], highs[i], stone)


def verge(grit, index, snow):
    rng = random.Random(984+index)
    m = Batch()
    # Place small tufts in the lee of each cluster. Bent strips are double-sided.
    for k in range(5):
        x, y = rng.uniform(-198, 198), rng.uniform(-84, 84)
        for n in range(9):
            shale(m, rng, x+rng.uniform(-60, 60), y+rng.uniform(-60, 60), -1.,
                  rng.uniform(6, 34) if n<3 else rng.uniform(3, 11), grit)
        for n in range(18):
            angle = rng.uniform(0., tau)
            c, s = cos(angle), sin(angle)
            h = rng.uniform(16, 58) * (.72 if snow else 1.)
            bend = rng.uniform(5, 32)
            xx = x + 15 + 11*c
            yy = y + 19 + 11*s
            color = rng.choice(((.24,.19,.075), (.36,.235,.096), (.14,.113,.043), (.54,.393,.155)))
            ends = [(xx-3*s, yy+3*c, -10.), (xx+3*s, yy-3*c, -10.),
                    (xx+bend*c+s+9, yy+bend*s-c, h), (xx+bend*c-s+9, yy+bend*s+c, h)]
            m.quad(*ends, color)
            m.quad(*ends[::-1], color)
    return m


def groundwork(actor, surfaces, seed, grit):
    m = Batch()
    rng = random.Random(seed)
    center = actor.get_actor_location()
    f, side = actor.get_actor_forward_vector(), actor.get_actor_right_vector()

    def point(x, y, lift):
        p = center + f*x + side*y
        z = surface_z(p.x, p.y, surfaces)
        assert z is not None, (actor.get_actor_label(), x, y)
        return x, y, z-center.z+lift

    def flat(x, y, w, d, lift, color):
        m.quad(point(x,y,lift), point(x+w,y,lift), point(x+w,y+d,lift), point(x,y+d,lift), color)

    # Grates set flush in the outside edge of the loading slabs.
    for x in (-2740, -1750, -1040):
        y = 2114
        flat(x, y, 211, 45, 5., INK)
        for k in range(14):
            flat(x+4+k*14.5, y, 5, 46, 6.2, METAL)
        for dy in (0, 40):
            flat(x-2, y+dy, 215, 5, 6.7, ZINC)
    # Bay scuffs taper into broken patches of rubber at the garage entrance.
    for y in (20, 209, 1040, 1236, 1534, 1712):
        for j in range(28):
            x = -1170-j*52
            if rng.random() < .16:
                continue
            offset = y + 36*sin((x+1150)/424.)
            length = rng.uniform(28, 51)
            edge = rng.uniform(-3, 3)
            flat(x, offset+edge, length, rng.uniform(8, 17), 4.4, rng.choice((INK, (.046,.044,.039), (.065,.065,.063))))
    # Frayed gravel along both longitudinal margins of the depot and out in the entry lane.
    for k in range(33):
        x = rng.uniform(-3300, 3900)
        y = rng.choice((2550, 1370, -568, 3150)) + rng.uniform(-64, 64)
        if -3030 < x < 0 and -130 < y < 2310:
            continue
        for j in range(10):
            p = point(x+rng.uniform(-119,119), y+rng.uniform(-63,63), -.3)
            shale(m, rng, *p, rng.uniform(3, 20 if j<3 else 8), grit)
    return m


def routes(district_index):
    # The same source graph drives the road planner and compass. No intermediate bake files needed.
    src = (PROJECT / "Source/DustCircuit/DistrictRoads.inl").read_text(encoding="utf8")
    lines = [line for line in src.splitlines() if line.strip().startswith("{{")]
    def pairs(line):
        return [(int(i), int(j)) for i,j in re.findall(r"{(-?\d+),\s*(-?\d+)}", line)]
    points = pairs(lines[2*district_index])
    links = pairs(lines[2*district_index+1])
    assert len(points)==13 and len(links)>=15, (points,links)
    return [(points[a], points[b]) for a,b in links]


def place(asset, label, position, rotation, scale, limit, shadows=True):
    a = ACTORS.spawn_actor_from_class(u.StaticMeshActor, position, rotation)
    a.tags = [TAG]
    a.set_actor_label(label)
    c = a.static_mesh_component
    c.set_static_mesh(asset)
    c.set_collision_profile_name("NoCollision")
    c.set_collision_enabled(u.CollisionEnabled.NO_COLLISION)
    c.set_editor_property("ld_max_draw_distance", float(limit))
    c.set_cast_shadow(shadows)
    a.set_actor_scale3d(scale)


def dress_shoulders(index, surfaces, grit):
    snow = index == 1
    patches = [verge(grit, index*3+j, snow).bake(f"Shoulder_{index}_{j}") for j in range(3)]
    rng = random.Random(996+index)
    count = 0
    for (x0, y0), (x1, y1) in routes(index):
        dx, dy = x1-x0, y1-y0
        dist = hypot(dx, dy)
        c, s = dx/dist, dy/dist
        along = rng.uniform(4280, 5910)
        sign = rng.choice((-1,1))
        while along < dist-3900:
            lateral = rng.uniform(753, 962)*sign
            x, y = x0+c*along-s*lateral, y0+s*along+c*lateral
            along += rng.uniform(2390, 3880)
            sign *= -1
            z = surface_z(x, y, surfaces)
            fz = surface_z(x+c*210, y+s*210, surfaces)
            sz = surface_z(x-s*145, y+c*145, surfaces)
            if None in (z, fz, sz):
                continue
            pitch, roll = degrees(atan2(fz-z, 210)), -degrees(atan2(sz-z, 145))
            if max(abs(pitch),abs(roll))>14:
                continue
            angle = u.Rotator(roll=roll, pitch=pitch, yaw=degrees(atan2(s,c)))
            scale = rng.uniform(.72, 1.24)
            place(rng.choice(patches), "Shoulder rubble and tufts", u.Vector(x, y, z-1.5),
                  angle, u.Vector(scale, scale, scale), 11900, False)
            count += 1
    return count


def signature(scene):
    return Counter(str(a.static_mesh_component.static_mesh.get_name()) for a in scene
                   if isinstance(a, u.StaticMeshActor) and a.static_mesh_component.static_mesh
                   and not a.actor_has_tag(TAG))


def check_district(district, reference, n):
    assert LEVELS.load_level(MAPS+district)
    rows = ACTORS.get_all_level_actors()
    assert signature(rows)==reference, district
    decor = [a.static_mesh_component for a in rows if a.actor_has_tag(TAG)]
    assert len(decor)==n
    assert all(c.get_material(0)==PAINT and c.static_mesh.get_path_name().startswith(ROOT + "/") and
               c.get_editor_property("body_instance").get_editor_property("collision_enabled")
               == u.CollisionEnabled.NO_COLLISION for c in decor), district


def install():
    districts = list(DISTRICTS)
    if os.environ.get("DUST_TRIM_ALL")=="1":
        districts.extend(("Terrain001", "Terrain002", "OsmicRally", "SmallCircuit"))
    palette = list(DISTRICTS.values())
    records, checks = {}, {}
    for i, district in enumerate(districts):
        assert LEVELS.load_level(MAPS+district), district
        scene = ACTORS.get_all_level_actors()
        original = signature(scene)
        for a in scene:
            if a.actor_has_tag(TAG):
                ACTORS.destroy_actor(a)
        scene = ACTORS.get_all_level_actors()
        color, grit = palette[i%4]
        counts = Counter()
        kit = {"SM_ServiceWorkshop": (workshop, "Ventilation", 30600),
               "SM_Tank": (vessel, "AccessRail", 28700),
               "SM_Container": (freight, "CargoFittings", 18200)}
        surfaces = read_surfaces(scene) if i<4 else []
        for source, (build, title, limit) in kit.items():
            targets = [a for a in scene if isinstance(a, u.StaticMeshActor) and a.static_mesh_component.static_mesh
                       and a.static_mesh_component.static_mesh.get_name()==source]
            if not targets:
                continue
            name = f"{title}_{i%4}"
            mesh = build(color).bake(name) if i<4 else LIB.load_asset(ROOT+"/SM_"+name)
            assert mesh, name
            targets.sort(key=lambda a:(a.get_actor_location().x, a.get_actor_location().y))
            for j, a in enumerate(targets):
                pos, rot = a.get_actor_location(), a.get_actor_rotation()
                place(mesh, title + " | " + a.get_actor_label(), pos, rot, a.get_actor_scale3d(), limit)
                counts[title] += 1
                if i<4 and source=="SM_ServiceWorkshop":
                    wear = groundwork(a, surfaces, 105+i*100+j, grit).bake(f"ServiceYard_{i}_{j}")
                    place(wear, "Gravel and service lane | "+a.get_actor_label(), pos, rot, u.Vector(1,1,1), 13900, False)
                    counts["Yards"] += 1
        if i<4:
            counts["Shoulders"] = dress_shoulders(i, surfaces, grit)
            assert counts["Shoulders"]>100 and counts["Yards"]==7, counts
        assert counts["Ventilation"]==original["SM_ServiceWorkshop"]>0
        assert LEVELS.save_current_level()
        records[district] = dict(counts)
        checks[district] = (original, sum(counts.values()))
        u.log(f"TRIM_BAKED {district} {dict(counts)}")
    for district, (reference, total) in checks.items():
        check_district(district, reference, total)
    path = PROJECT / "Saved/DepotArt/industrial-detail.json"
    path.parent.mkdir(exist_ok=True)
    path.write_text(json.dumps(records, indent=2), encoding="utf-8")
    u.log(f"TRIM_VERIFIED {sum(sum(r.values()) for r in records.values())} collision-free batches")


if __name__=="__main__":
    install()
