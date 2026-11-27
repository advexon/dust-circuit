"""Build the Unreal map and materials from the exported Cinder Basin layout using UE 5.5."""
import json
import math
import random
import struct
from pathlib import Path
import unreal as u

PROJECT = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())).resolve()
SOURCE = PROJECT.parents[1] / "assets/rally"
STAGE = PROJECT / "Saved/Authoring"
ROOT = "/Game/DustCircuit"
art = ROOT + "/Art"
layout = json.loads((STAGE / "layout.json").read_text())
library = u.EditorAssetLibrary
materials = u.MaterialEditingLibrary
assets = u.AssetToolsHelpers.get_asset_tools()
actors = u.get_editor_subsystem(u.EditorActorSubsystem)
levels = u.get_editor_subsystem(u.LevelEditorSubsystem)
rng = random.Random(1994)
library.make_directory(art)

def texture(name, normal=False, linear=False):
    path = art + "/" + name
    value = library.load_asset(path) if library.does_asset_exist(path) else None
    if not value:
        task = u.AssetImportTask()
        task.filename = str(STAGE / (name + ".png"))
        task.destination_path = art
        task.automated = True
        task.save = True
        assets.import_asset_tasks([task])
        value = library.load_asset(path)
    if not value:
        raise RuntimeError("Texture import failed: " + name)
    if normal:
        value.set_editor_property("compression_settings", u.TextureCompressionSettings.TC_NORMALMAP)
        value.set_editor_property("flip_green_channel", True)
    if normal or linear:
        value.set_editor_property("srgb", False)
    library.save_loaded_asset(value)
    return value

def sampler(mat, tex, kind, x, y):
    node = materials.create_material_expression(mat,u.MaterialExpressionTextureSample,x,y)
    node.texture = tex
    node.sampler_type = kind
    return node

def colored_surface(name, rgb):
    mat = assets.create_asset(name,art,u.Material,u.MaterialFactoryNew())
    color = materials.create_material_expression(mat,u.MaterialExpressionConstant3Vector,-200,0)
    color.constant = u.LinearColor(*rgb,1)
    materials.connect_material_property(color,"",u.MaterialProperty.MP_BASE_COLOR)
    materials.recompile_material(mat)
    library.save_loaded_asset(mat)
    return mat

def scan_surface(name, base, terrain=False):
    path = art + "/" + name
    if library.does_asset_exist(path):
        return library.load_asset(path)
    mat = assets.create_asset(name,art,u.Material,u.MaterialFactoryNew())
    color = sampler(mat,texture(base+"_color"),u.MaterialSamplerType.SAMPLERTYPE_COLOR,-740,0)
    normal = sampler(mat,texture(base+"_normal",normal=True),u.MaterialSamplerType.SAMPLERTYPE_NORMAL,-320,390)
    materials.connect_material_property(normal,"RGB",u.MaterialProperty.MP_NORMAL)
    if terrain:
        vertex = materials.create_material_expression(mat,u.MaterialExpressionVertexColor,-710,210)
        for i, (layer, channel) in enumerate([("riverbed","R"),("ridge","G")]):
            sample = sampler(mat,texture(layer),u.MaterialSamplerType.SAMPLERTYPE_COLOR,-710,510+i*230)
            blend = materials.create_material_expression(mat,u.MaterialExpressionLinearInterpolate,-390+i*175,i*65)
            materials.connect_material_expressions(color,"RGB" if i==0 else "",blend,"A")
            materials.connect_material_expressions(sample,"RGB",blend,"B")
            materials.connect_material_expressions(vertex,channel,blend,"Alpha")
            color = blend
        rough = sampler(mat,texture("cinder_rough",linear=True),u.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR,-300,590)
        materials.connect_material_property(rough,"R",u.MaterialProperty.MP_ROUGHNESS)
    materials.connect_material_property(color,"" if terrain else "RGB",u.MaterialProperty.MP_BASE_COLOR)
    materials.recompile_material(mat)
    library.save_loaded_asset(mat)
    return mat

def mesh(name, vertices, triangles, uv, material, normals=None, colors=None, collision=True):
    path = art + "/" + name
    if library.does_asset_exist(path):
        return library.load_asset(path)
    buffers = u.GeometryScriptSimpleMeshBuffers()
    buffers.vertices, buffers.triangles, buffers.uv0 = vertices, triangles, uv
    if normals:
        buffers.normals = normals
    if colors:
        buffers.vertex_colors = colors
    dynamic = u.DynamicMesh()
    dynamic.append_buffers_to_mesh(buffers)
    options = u.GeometryScriptCreateNewStaticMeshAssetOptions()
    options.enable_recompute_normals = not normals
    options.enable_recompute_tangents = True
    options.enable_collision = collision
    options.collision_mode = u.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE
    static, result = u.GeometryScript_NewAssetUtils.create_new_static_mesh_asset_from_mesh(dynamic,path,options)
    if not static:
        raise RuntimeError(str(result))
    static.set_material(0,material)
    library.save_loaded_asset(static)
    return static

def horizon():
    mat = assets.create_asset("M_DesertSky",art,u.Material,u.MaterialFactoryNew())
    mat.set_editor_property("shading_model",u.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property("two_sided",True)
    mat.set_editor_property("is_sky",True)
    sky = sampler(mat,texture("cinder_sky"),u.MaterialSamplerType.SAMPLERTYPE_COLOR,-260,0)
    materials.connect_material_property(sky,"RGB",u.MaterialProperty.MP_EMISSIVE_COLOR)
    materials.recompile_material(mat)
    library.save_loaded_asset(mat)
    points,uv,tris = [],[],[]
    rings,segments = 22,96
    for j in range(rings+1):
        v = .001 + .59*j/rings
        latitude = (.5-v)*math.pi
        for i in range(segments+1):
            u_coord = i/segments
            a = u_coord*math.tau
            points.append((220000*math.cos(latitude)*math.cos(a),220000*math.cos(latitude)*math.sin(a),220000*math.sin(latitude)))
            uv.append((u_coord,v))
            k = j*(segments+1)+i
            if j<rings and i<segments:
                tris.extend(((k,k+1,k+segments+2),(k,k+segments+2,k+segments+1)))
    return mesh("SM_DesertSky",points,tris,uv,mat,collision=False)

def land():
    axis, heights = layout["axis"],layout["samples"]
    count = len(axis)
    points, uv, colors, tris = [],[],[],[]
    for j,y in enumerate(axis):
        for i,x in enumerate(axis):
            k = j*count+i
            height = heights[k]
            points.append((x*100,y*100,height))
            uv.append((x/5.7,y/5.7 + height/1150))
            # The ellipse passes the start and gives the driver an obvious return route.
            radius = math.hypot(x/98,y/80)
            width = abs(radius-1)*81
            route = max(0,min(1,(6.8-width)/3.2))
            far = min(1,max(0,(math.hypot(x,y)-146)/66))
            colors.append((0.78*route,far,0,1))
            if i+1<count and j+1<count:
                tris.extend(((k,k+count+1,k+1),(k,k+count,k+count+1)))
    return mesh("SM_Basin",points,tris,uv,scan_surface("M_Basin","cinder",True),colors=colors)

def boulder(base, asset):
    data = (SOURCE/(base+".mesh")).read_bytes()
    vc,ic = struct.unpack_from("<II",data)
    rows = list(struct.iter_unpack("<8f",data[8:8+vc*32]))
    ids = struct.unpack_from("<"+"H"*ic,data,8+vc*32)
    lo = [min(row[a] for row in rows) for a in range(3)]
    hi = [max(row[a] for row in rows) for a in range(3)]
    # A unit scan has a two-metre footprint and a one-metre height.
    xyz = [((v[0]-(hi[0]+lo[0])/2)*200/(hi[0]-lo[0]),(v[2]-(hi[2]+lo[2])/2)*200/(hi[2]-lo[2]),(v[1]-lo[1])*100/(hi[1]-lo[1])) for v in rows]
    n = [(v[3],v[5],v[4]) for v in rows]
    uv = [(v[6],1-v[7]) for v in rows]
    # The captured rocks contain overlapping shells. Keep independent scan corners
    # with their original smooth normals and UVs when converting to DynamicMesh.
    triangles = [(i,i+1,i+2) for i in range(0,ic,3)]
    return mesh("SM_"+asset,[xyz[i] for i in ids],triangles,[uv[i] for i in ids],
                scan_surface("M_"+asset,base),[n[i] for i in ids])

def actor(cls, label, xyz, pitch=0, yaw=0):
    obj = actors.spawn_actor_from_class(cls,u.Vector(*xyz),u.Rotator(roll=0,pitch=pitch,yaw=yaw))
    obj.set_actor_label(label)
    return obj

def instance(asset, label, xyz, scale=(1,1,1), yaw=0, material=None):
    obj = actor(u.StaticMeshActor,label,xyz,yaw=yaw)
    obj.static_mesh_component.set_static_mesh(asset)
    if material:
        obj.static_mesh_component.set_material(0,material)
    obj.set_actor_scale3d(u.Vector(*scale))
    return obj

def road(x,y):
    return 135*(1.12*math.sin(x*.052)*math.cos(y*.044)+.72*math.sin(y*.065+x*.031)+.12*math.cos(x*.23-y*.17))

def build():
    # Author only into a fresh level. Existing maps may contain hand edits.
    mappath = ROOT+"/CinderBasin"
    if library.does_asset_exist(mappath):
        raise RuntimeError("CinderBasin already exists; open the project to edit it.")
    ground = land()
    skyline = horizon()
    scans = [boulder("namaqualand_boulder_02","Sandstone"),boulder("boulder_01","Boulder")]
    marker = colored_surface("M_RallyOrange",(.82,.115,.021))
    white = colored_surface("M_RallyIvory",(.83,.76,.54))
    if not levels.new_level(mappath):
        raise RuntimeError("Cannot create the Cinder Basin map")
    instance(ground,"Cinder Basin | gravel road and canyon",(0,0,0))
    sky_mesh = instance(skyline,"Goegap | desert horizon",(0,0,-6500),yaw=54)
    sky_mesh.static_mesh_component.set_cast_shadow(False)
    sky_mesh.static_mesh_component.set_collision_enabled(u.CollisionEnabled.NO_COLLISION)
    for i,(x,y,r,h) in enumerate(layout["rocks"]):
        instance(scans[i%2],"Sandstone cover %02d"%(i+1),(100*x,100*y,100*h-35),(r,r*.93,r*1.3),rng.randrange(360))
    for i in range(46):
        a = rng.uniform(0,math.tau)
        r = rng.uniform(116,157)
        x,y = r*math.cos(a),r*math.sin(a)
        size = rng.uniform(3,10)
        instance(scans[i%2],"Canyon rim %02d"%(i+1),(100*x,100*y,road(x,y)-90),(size,size*.85,size*.85),rng.randrange(360))
    cube = library.load_asset("/Engine/BasicShapes/Cube")
    for i in range(12):
        # Pairs of slender stakes mark the road edges without obstructing the driving line.
        a = math.tau*(i+.45)/12
        for edge in [-1,1]:
            x,y = (98+edge*7)*math.cos(a),(80+edge*7)*math.sin(a)
            z = road(x,y)
            instance(cube,"Trail stake",(x*100,y*100,z+55),(.12,.12,1.2),material=white)
            instance(cube,"Orange stake cap",(x*100,y*100,z+116),(.135,.135,.32),material=marker)
    # The far rim is outside the course. Keep exploratory drives on solid ground.
    for x,y,sx,sy in [(51000,0,2,1022),(-51000,0,2,1022),(0,51000,1022,2),(0,-51000,1022,2)]:
        wall = instance(cube,"Far terrain limit",(x,y,11000),(sx,sy,300))
        wall.set_actor_hidden_in_game(True)
    sun = actor(u.DirectionalLight,"Desert sun",(0,0,5000),pitch=-38,yaw=83)
    sun.light_component.set_mobility(u.ComponentMobility.MOVABLE)
    sun.light_component.set_editor_property("intensity",5.2)
    sun.light_component.set_editor_property("light_color",u.Color(255,220,183,255))
    sun.light_component.set_editor_property("atmosphere_sun_light",False)
    fill = actor(u.SkyLight,"Open-sky fill",(0,0,700))
    fill.light_component.set_mobility(u.ComponentMobility.MOVABLE)
    fill.light_component.set_editor_property("real_time_capture",False)
    x,y,h = layout["spawn"]
    actor(u.PlayerStart,"Buggy start | basin trail",(100*x,100*y,100*h+180),yaw=-16)
    u.get_editor_subsystem(u.UnrealEditorSubsystem).set_level_viewport_camera_info(
        u.Vector(-4800,-7600,660),u.Rotator(roll=0,pitch=-8,yaw=4))
    if not levels.save_current_level():
        raise RuntimeError("Level save failed")
    u.log("DUST_CIRCUIT_BASIN_READY")

build()
