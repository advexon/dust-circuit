"""Build playable copies from the imported creator levels. Run bake_routes.py first."""
from array import array
import json
import math
import sys
from pathlib import Path
import unreal as u

project = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())).resolve()
scratch = project / "Saved/DistrictExpansion"
sys.path.insert(0,str(project/"Tools"))
layouts = json.loads((scratch / "layouts.json").read_text())
lib = u.EditorAssetLibrary
levels = u.get_editor_subsystem(u.LevelEditorSubsystem)
actors = u.get_editor_subsystem(u.EditorActorSubsystem)
editor = u.get_editor_subsystem(u.UnrealEditorSubsystem)
assets = u.AssetToolsHelpers.get_asset_tools()
folder = "/Game/DustCircuit/Districts/Royale/"
art = "/Game/DustCircuit/Districts/Art/"
tag = "RoyaleCourse"


def spawn(cls, label, x, y, z, yaw=0, tags=()):
    a = actors.spawn_actor_from_class(cls, u.Vector(x, y, z), u.Rotator(roll=0, pitch=0, yaw=yaw))
    a.set_actor_label(label)
    a.tags = [tag, *tags]
    return a


def prop(asset, label, xyz, yaw=0, scale=(1,1,1), tags=("DistrictProp",)):
    a = spawn(u.StaticMeshActor, label, *xyz, yaw, tags)
    a.static_mesh_component.set_static_mesh(asset)
    a.set_actor_scale3d(u.Vector(*scale))
    return a


def index_surface(actor):
    # Sample the imported triangles directly. Editor collision can lag level duplication
    # or a non-uniform scale change until the next physics tick.
    mesh=actor.static_mesh_component.static_mesh
    verts,indices,*_=u.ProceduralMeshLibrary.get_section_from_static_mesh(mesh,0,0)
    vertices=[((v.x-d["center"][0])*d["scale"],(v.y-d["center"][1])*d["scale"],v.z*d["zscale"]) for v in verts]
    for i in range(0,len(indices),3):
        a,b,c=[vertices[indices[i+j]] for j in range(3)]
        denom=(b[0]-a[0])*(c[1]-a[1])-(c[0]-a[0])*(b[1]-a[1])
        if abs(denom)<.001: continue
        tri=(a,b,c,denom)
        for ix in range(math.floor(min(a[0],b[0],c[0])/2000),math.floor(max(a[0],b[0],c[0])/2000)+1):
            for iy in range(math.floor(min(a[1],b[1],c[1])/2000),math.floor(max(a[1],b[1],c[1])/2000)+1):
                road_cells.setdefault((ix,iy),[]).append(tri)


def ground(x, y):
    if mountain:
        # Same diagonal split as the downloaded 253 x 253 static terrain.
        gx=(x/500000+.5)*252; gy=(y/500000+.5)*252
        i,j=math.floor(gx),math.floor(gy)
        tx,ty=gx-i,gy-j; k=j*253+i
        a,b,c,e=(samples[k+n] for n in (0,1,253,254))
        value=a+(b-a)*tx+(e-b)*ty if tx>=ty else a+(e-c)*tx+(c-a)*ty
        return value*(200000/65535)*d["zscale"]
    hits=[]
    for a,b,c,denom in road_cells.get((math.floor(x/2000),math.floor(y/2000)),()):
        dx=x-a[0];dy=y-a[1]
        t=(dx*(c[1]-a[1])-dy*(c[0]-a[0]))/denom
        v=((b[0]-a[0])*dy-(b[1]-a[1])*dx)/denom
        if t>=-.00001 and v>=-.00001 and t+v<=1.00001:
            hits.append(a[2]+t*(b[2]-a[2])+v*(c[2]-a[2]))
    if hits: return max(hits)
    if shoulder:
        gx=(x/90000+.5)*110; gy=(y/90000+.5)*110
        i=math.floor(gx);j=math.floor(gy);tx=gx-i;ty=gy-j
        if 0<=i<110 and 0<=j<110:
            k=j*111+i; a,b,c,e=(shoulder[k+n] for n in (0,1,111,112))
            return a+(b-a)*tx+(e-b)*ty if tx>=ty else a+(e-c)*tx+(c-a)*ty
    return -1750.


def ground_material(name, tint, color_map=None):
    path=art+"M_Course_"+name
    if lib.does_asset_exist(path):
        return lib.load_asset(path)
    mat=assets.create_asset("M_Course_"+name,art.rstrip("/"),u.Material,u.MaterialFactoryNew())
    ml=u.MaterialEditingLibrary
    def node(cls,x,y): return ml.create_material_expression(mat,cls,x,y)
    pos=node(u.MaterialExpressionWorldPosition,-980,220)
    detail=node(u.MaterialExpressionTextureObject,-620,130)
    detail.texture=lib.load_asset("/Game/DustCircuit/Art/riverbed")
    base=node(u.MaterialExpressionTextureSample,-430,-80) if color_map else node(u.MaterialExpressionConstant3Vector,-430,-80)
    if color_map:
        base.texture=lib.load_asset(color_map)
    else:
        base.constant=u.LinearColor(*tint,1)
    from field_dressing import custom
    result=custom(mat,"return Base*(.45+1.9*Texture2DSample(Detail,DetailSampler,P.xy/550.).rgb);",
                  [("P",pos,""),("Base",base,"RGB" if color_map else ""),("Detail",detail,"")],0,0)
    assert ml.connect_material_property(result,"",u.MaterialProperty.MP_BASE_COLOR)
    mat.set_editor_property("two_sided",True)
    ml.recompile_material(mat);lib.save_loaded_asset(mat,False)
    return mat


def surface_mesh(key, data):
    vertices, faces, uv = [], [], []
    for a,b in data["edges"]:
        x,y = data["nodes"][a]
        dx,dy = (data["nodes"][b][0]-x, data["nodes"][b][1]-y)
        length = math.hypot(dx,dy)
        steps = math.ceil(length/5)
        start = len(vertices)
        for n in range(steps+1):
            for side in (-1,0,1):
                px = (x+dx*n/steps-side*dy/length*5)*100
                py = (y+dy*n/steps+side*dx/length*5)*100
                vertices.append((px,py,ground(px,py)+11))
                uv.append((length*n/steps/7,(side+1)*.5))
            if n:
                j=start+3*(n-1)
                for k in (j,j+1):
                    faces.extend([(k,k+1,k+4),(k,k+4,k+3)])
    path = art+"Trail_"+key
    if not lib.does_asset_exist(path):
        buf=u.GeometryScriptSimpleMeshBuffers()
        buf.vertices=vertices; buf.triangles=faces; buf.uv0=uv
        dyn=u.DynamicMesh(); dyn.append_buffers_to_mesh(buf)
        opt=u.GeometryScriptCreateNewStaticMeshAssetOptions()
        opt.enable_collision=False
        mesh,status=u.GeometryScript_NewAssetUtils.create_new_static_mesh_asset_from_mesh(dyn,path,opt)
        assert mesh,status
        mesh.set_material(0,lib.load_asset("/Game/DownloadedMaps/OsmicRally/M_track"))
        lib.save_loaded_asset(mesh,False)
    road=prop(lib.load_asset(path),"Gravel trails",(0,0,0),tags=())
    road.static_mesh_component.set_material(0,ground_material("Gravel",(.17,.14,.095)))
    road.static_mesh_component.set_collision_enabled(u.CollisionEnabled.NO_COLLISION)
    road.static_mesh_component.set_cast_shadow(False)
    if lib.does_asset_exist(art+"MI_MountainSurface_"+key):
        road.set_actor_hidden_in_game(True)
        road.static_mesh_component.set_visibility(False)


def plant_rally_trees(cards, layout):
    # The source uses tall untextured cards for its tree lines. Use their lower
    # edges to place individual trees, leaving sight lines and gaps between trunks.
    mesh=cards.static_mesh_component.static_mesh
    verts,indices,*_=u.ProceduralMeshLibrary.get_section_from_static_mesh(mesh,0,0)
    trees=lib.load_asset("/Game/Namaqualand/Meshes/Foliage/NN/SM_quiver_tree_01_NN")
    bounds=trees.get_bounding_box()
    native_height=max(1,bounds.max.z-bounds.min.z)
    sites=set()
    for i in range(0,len(indices),3):
        low,mid,high=sorted((verts[indices[i+j]] for j in range(3)),key=lambda v:v.z)
        if high.z-mid.z<100 or mid.z-low.z>=high.z-mid.z: continue
        dx=(mid.x-low.x)*layout["scale"];dy=(mid.y-low.y)*layout["scale"]
        count=max(1,round(math.hypot(dx,dy)/1150))
        for n in range(count):
            t=(n+.45)/count
            x=(low.x-layout["center"][0])*layout["scale"]+dx*t
            y=(low.y-layout["center"][1])*layout["scale"]+dy*t
            location=(round(x/350),round(y/350))
            if location in sites: continue
            sites.add(location)
            seed=(location[0]*73856093 ^ location[1]*19349663)&65535
            size=(470+360*(seed/65535))/native_height
            z=ground(x,y)
            if z< -1600: z=(low.z+(mid.z-low.z)*t)*layout["zscale"]
            tree=prop(trees,"Rally tree",(x,y,z-bounds.min.z*size-10),seed%360,(size,size,size))
            tree.static_mesh_component.set_editor_property("ld_max_draw_distance",72000)
    assert len(sites)>70
    cards.set_actor_hidden_in_game(True)
    cards.static_mesh_component.set_visibility(False)
    cards.static_mesh_component.set_collision_enabled(u.CollisionEnabled.NO_COLLISION)


def build_runoff(d):
    # Fit a continuous, driveable shoulder below the walled road, following its banking.
    path=art+"PavelRunoff"
    nodes=[(x*100,y*100,ground(x*100,y*100)) for x,y in d["nodes"]]
    assert min(z for x,y,z in nodes)>-1500, "Race circuit requires ground collision"
    vertices=[]; uv=[]; tri=[]
    count=111; step=90000/(count-1)
    for row in range(count):
        for col in range(count):
            x=(col-(count-1)/2)*step; y=(row-(count-1)/2)*step
            heights=[]
            for a,b in d["edges"]:
                ax,ay,az=nodes[a]; bx,by,bz=nodes[b]
                dx=bx-ax; dy=by-ay
                t=max(0,min(1,((x-ax)*dx+(y-ay)*dy)/(dx*dx+dy*dy)))
                dist=math.hypot(x-ax-t*dx,y-ay-t*dy)
                heights.append((dist,az+t*(bz-az)))
            samples=sorted(heights)[:4]
            near=samples[0][0]
            weights=[1/(1+(dist-near)/max(150,near*.4))**4 for dist,z in samples]
            z=sum(w*pt[1] for w,pt in zip(weights,samples))/sum(weights)
            vertices.append((x,y,z-190-min(450,near*.04)))
            shoulder.append(vertices[-1][2])
            uv.append((x/1000,y/1000))
            if row and col:
                j=row*count+col
                tri.extend([(j-count-1,j-1,j),(j-count-1,j,j-count)])
    if not lib.does_asset_exist(path):
        buf=u.GeometryScriptSimpleMeshBuffers()
        buf.vertices=vertices;buf.triangles=tri;buf.uv0=uv
        dyn=u.DynamicMesh();dyn.append_buffers_to_mesh(buf)
        opt=u.GeometryScriptCreateNewStaticMeshAssetOptions()
        opt.enable_collision=True;opt.collision_mode=u.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE
        mesh,status=u.GeometryScript_NewAssetUtils.create_new_static_mesh_asset_from_mesh(dyn,path,opt)
        assert mesh,status
        mesh.set_material(0,lib.load_asset("/Game/DownloadedMaps/OsmicRally/M_terrain"))
        lib.save_loaded_asset(mesh,False)
    runoff=prop(lib.load_asset(path),"Graded circuit shoulder",(0,0,0),tags=("DistrictGround",))
    runoff.static_mesh_component.set_material(0,ground_material("Infield",(.08,.112,.062)))


def navigation(key):
    for prefix in ("Atlas_","Briefing_"):
        name=prefix+key
        task=u.AssetImportTask()
        source=project.parents[1]/"assets/briefing" if prefix=="Briefing_" else scratch
        task.filename=str(source/(name+".png")); task.destination_name=name
        task.destination_path="/Game/DustCircuit/Navigation"
        task.automated=True; task.replace_existing=True; task.save=True
        assets.import_asset_tasks([task])
        tex=lib.load_asset(task.destination_path+"/"+name)
        assert tex,name
        tex.set_editor_property("lod_group",u.TextureGroup.TEXTUREGROUP_UI)
        tex.set_editor_property("never_stream",True)
        if prefix=="Briefing_":
            tex.set_editor_property("power_of_two_mode",u.TexturePowerOfTwoSetting.STRETCH_TO_POWER_OF_TWO)
        tex.set_editor_property("compression_settings",u.TextureCompressionSettings.TC_BC7)
        assert lib.save_loaded_asset(tex,False)

for key,d in layouts.items():
    selected=u.SystemLibrary.get_command_line()
    if "-SeasonArt" in selected and key not in ("Terrain001","Terrain002","OsmicRally"): continue
    if "-RallyCourseOnly" in selected and key!="OsmicRally": continue
    dest=folder+key
    if lib.does_asset_exist(dest):
        assert levels.load_level(dest)
    else:
        assert levels.new_level_from_template(dest,"/Game/DownloadedMaps/"+key+"/"+key)
    world=editor.get_editor_world()
    u.GameplayStatics.get_actor_of_class(world,u.WorldSettings).set_editor_property("default_game_mode",u.load_class(None,"/Script/DustCircuit.CircuitRoyale"))
    road_cells={};shoulder=[];tree_cards=None
    mountain=key.startswith("Terrain")
    if mountain:
        samples=array("H");samples.frombytes((scratch/(key+".r16")).read_bytes())
    primary=key if mountain else "track" if key=="OsmicRally" else "Road"
    for a in actors.get_all_level_actors():
        tags=[str(t) for t in a.tags]
        if tag in tags or isinstance(a,(u.CameraActor,u.PlayerStart)):
            actors.destroy_actor(a)
        elif "DownloadedMapSurface" in tags:
            name=a.get_actor_label()
            a.set_actor_scale3d(u.Vector(d["scale"],d["scale"],d["zscale"]))
            a.set_actor_location(u.Vector(-d["center"][0]*d["scale"],-d["center"][1]*d["scale"],0),False,True)
            if key=="OsmicRally" and name=="treelines": tree_cards=a
            if not mountain and name not in ("Walls","treelines"): index_surface(a)
            if mountain:
                terrain_material = lib.load_asset(art+"MI_MountainSurface_"+key)
                a.static_mesh_component.set_material(0,terrain_material or ground_material(key,None,"/Game/DownloadedMaps/"+key+"/T_"+key+"_2K_Color"))
            elif key=="OsmicRally" and name in ("terrain","track","terraintransition"):
                tints={"terrain":(.10,.13,.055),"track":(.16,.12,.075),"terraintransition":(.16,.14,.075)}
                a.static_mesh_component.set_material(0,ground_material(name,tints[name]))
            a.tags=["DownloadedMapSurface"]+(["DistrictGround"] if name not in ("Walls","treelines") else [])+(["PrimaryRoad"] if name==primary else [])
    sky_style={"Terrain001":"cinder","Terrain002":"relay","OsmicRally":"port","SmallCircuit":"port"}[key]
    dome=prop(lib.load_asset("/Game/DustCircuit/Art/SM_DesertSky"),"Distant landscape",(0,0,-64000),
              scale=(12,12,12),tags=())
    mountain_sky = art+"M_MountainSky_"+key
    sky_material = mountain_sky if mountain and lib.does_asset_exist(mountain_sky) else art+"M_Sky_"+sky_style
    dome.static_mesh_component.set_material(0,lib.load_asset(sky_material))
    dome.static_mesh_component.set_cast_shadow(False)
    dome.static_mesh_component.set_collision_enabled(u.CollisionEnabled.NO_COLLISION)
    for light in actors.get_all_level_actors():
        if isinstance(light,u.SkyLight):
            comp=light.light_component
            comp.set_editor_property("real_time_capture",False)
            comp.set_editor_property("source_type",u.SkyLightSourceType.SLS_SPECIFIED_CUBEMAP)
            comp.set_editor_property("cubemap",lib.load_asset(art+"SkyLight_"+sky_style))
        elif isinstance(light,u.DirectionalLight):
            light.light_component.set_editor_property("intensity",4.6)
    if not mountain:
        floor=prop(lib.load_asset("/Engine/BasicShapes/Cube"),"Circuit infield",(0,0,-1950),
                   scale=(d["span"]*1.5,d["span"]*1.5,4),tags=("DistrictGround",))
        floor.static_mesh_component.set_material(0,lib.load_asset("/Game/DownloadedMaps/OsmicRally/M_terrain"))
    else:
        surface_mesh(key,d)
    if tree_cards: plant_rally_trees(tree_cards,d)
    if key=="SmallCircuit":
        build_runoff(d)
    for i,(x,y,yaw) in enumerate(d["slots"]):
        px,py=x*100,y*100
        z=ground(px,py)+125
        if not i: spawn(u.PlayerStart,"Player grid",px,py,z,yaw)
        a=spawn(u.TargetPoint,"Grid "+str(i+1),px,py,z,yaw)
        a.tags=["DistrictGrid",str(i),tag]
    for i,(x,y) in enumerate(d["stops"]):
        spawn(u.TargetPoint,"Supply "+str(i+1),x*100,y*100,ground(x*100,y*100),tags=("DistrictDepot","SurveyedDepot"))
    for name,x,y in d["sites"]:
        a=spawn(u.TargetPoint,name,x,y,ground(x,y)+50)
        a.tags=["DistrictSite",name,tag]
    for i,(name,x,y) in enumerate(d["sites"]):
        idx=min(range(len(d["nodes"])), key=lambda j: math.hypot(d["nodes"][j][0]*100-x,d["nodes"][j][1]*100-y))
        nx,ny=d["nodes"][(idx+1)%len(d["nodes"])]
        angle=math.atan2(ny*100-y,nx*100-x)
        kit=["Chevron","Field_Drum","WeatherHut" if mountain else "Workshop","Field_Generator"]
        for model,along,across in zip(kit,[-9,8,17,28],[18,20,35,38]):
            px=x+100*(along*math.cos(angle)-across*math.sin(angle))
            py=y+100*(along*math.sin(angle)+across*math.cos(angle))
            prop(lib.load_asset(art+"SM_"+model),name+" "+model,(px,py,ground(px,py)-3),math.degrees(angle))
    if mountain:
        from DownloadedMaps.mountain_yards import dress
        dress(key,d,ground,prop)
    assert levels.save_current_level(),dest
    navigation(key)
    u.log("ROYALE_COURSE_SAVED "+key)

