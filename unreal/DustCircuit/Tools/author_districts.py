"""Bake the shared district layouts, roads, meshes and loot anchors for the Windows edition."""
from pathlib import Path
import json
import math
import sys
import unreal as u

project=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())).resolve()
sys.path.insert(0,str(project/'Tools'))
import field_dressing
src=project/'Saved/Authoring/districts'
root='/Game/DustCircuit/Districts'
art=root+'/Art'
lib=u.EditorAssetLibrary
level=u.get_editor_subsystem(u.LevelEditorSubsystem)
actors=u.get_editor_subsystem(u.EditorActorSubsystem)
assets=u.AssetToolsHelpers.get_asset_tools()
edit=u.MaterialEditingLibrary
lib.make_directory(art)

def imported(name,source,normal=False):
    path=art+'/'+name
    if not lib.does_asset_exist(path):
        task=u.AssetImportTask()
        task.filename=str(source)
        task.destination_name=name
        task.destination_path=art
        task.automated=task.save=True
        assets.import_asset_tasks([task])
    asset=lib.load_asset(path)
    assert asset,path
    if normal:
        asset.set_editor_property('compression_settings',u.TextureCompressionSettings.TC_NORMALMAP)
        asset.set_editor_property('srgb',False)
        asset.set_editor_property('flip_green_channel',True)
        lib.save_loaded_asset(asset,False)
    return asset

def material(key,sky=False):
    name=('M_Sky_' if sky else 'M_Terrain_')+key
    if lib.does_asset_exist(art+'/'+name): return lib.load_asset(art+'/'+name)
    mat=assets.create_asset(name,art,u.Material,u.MaterialFactoryNew())
    def sample(kind,x,y):
        normal=kind=='normal'
        tex=imported('T_'+key+'_'+kind,src/(key+'_'+kind+'.png'),normal)
        node=edit.create_material_expression(mat,u.MaterialExpressionTextureSample,x,y)
        node.texture=tex
        if normal:node.sampler_type=u.MaterialSamplerType.SAMPLERTYPE_NORMAL
        return node
    if sky:
        mat.set_editor_property('shading_model',u.MaterialShadingModel.MSM_UNLIT)
        mat.set_editor_property('two_sided',True)
        mat.set_editor_property('is_sky',True)
        assert edit.connect_material_property(sample('sky',-200,0),'RGB',u.MaterialProperty.MP_EMISSIVE_COLOR)
    else:
        base=sample('color',-620,0)
        paved=edit.create_material_expression(mat,u.MaterialExpressionTextureSample,-620,180)
        paved.texture=lib.load_asset('/Game/DustCircuit/Art/riverbed')
        tint=edit.create_material_expression(mat,u.MaterialExpressionConstant3Vector,-610,340)
        tint.constant=u.LinearColor(*{'relay':(.63,.79,.87),'port':(.50,.59,.58),'cinder':(.83,.64,.43),'caldera':(.37,.30,.32)}[key],1)
        mult=edit.create_material_expression(mat,u.MaterialExpressionMultiply,-360,210)
        edit.connect_material_expressions(paved,'RGB',mult,'A')
        edit.connect_material_expressions(tint,'',mult,'B')
        weight=edit.create_material_expression(mat,u.MaterialExpressionVertexColor,-450,-170)
        mix=edit.create_material_expression(mat,u.MaterialExpressionLinearInterpolate,-120,50)
        edit.connect_material_expressions(weight,'R',mix,'Alpha')
        edit.connect_material_expressions(base,'RGB',mix,'A')
        edit.connect_material_expressions(mult,'',mix,'B')
        assert edit.connect_material_property(mix,'',u.MaterialProperty.MP_BASE_COLOR)
        assert edit.connect_material_property(sample('normal',-220,430),'RGB',u.MaterialProperty.MP_NORMAL)
    edit.recompile_material(mat)
    lib.save_loaded_asset(mat,False)
    return mat

def mesh(name,points,tri,uv,colors,mat,normals=None,collision=True):
    path=art+'/'+name
    if lib.does_asset_exist(path):return lib.load_asset(path)
    buf=u.GeometryScriptSimpleMeshBuffers()
    buf.vertices=points;buf.triangles=tri;buf.uv0=uv;buf.vertex_colors=colors
    if normals:buf.normals=normals
    d=u.DynamicMesh();d.append_buffers_to_mesh(buf)
    opt=u.GeometryScriptCreateNewStaticMeshAssetOptions()
    opt.enable_recompute_normals=not normals
    opt.enable_recompute_tangents=True;opt.enable_collision=collision
    opt.collision_mode=u.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE
    asset,status=u.GeometryScript_NewAssetUtils.create_new_static_mesh_asset_from_mesh(d,path,opt)
    assert asset,(path,status)
    asset.set_material(0,mat);lib.save_loaded_asset(asset,False)
    return asset

paint=lib.load_asset('/Game/DustCircuit/Loot/M_RaidPaint')
kit={}
for f in src.glob('SM_*.json'):
    rows=json.loads(f.read_text())
    kit[f.stem[3:]]=mesh(f.stem,[r[:3] for r in rows],[(i,i+1,i+2) for i in range(0,len(rows),3)],
        [r[6:8] for r in rows],[(*r[8:11],1) for r in rows],paint,[r[3:6] for r in rows],f.stem not in ('SM_Scrub','SM_Chevron'))

def actor(cls,label,x,y,z,yaw=0):
    a=actors.spawn_actor_from_class(cls,u.Vector(x,y,z),u.Rotator(roll=0,pitch=0,yaw=yaw))
    a.set_actor_label(label)
    return a
def place(asset,label,x,y,z,scale=(1,1,1),yaw=0,override=None):
    a=actor(u.StaticMeshActor,label,x,y,z,yaw)
    a.static_mesh_component.set_static_mesh(asset)
    if override:a.static_mesh_component.set_material(0,override)
    a.set_actor_scale3d(u.Vector(*scale))
    return a

for key in ('cinder','relay','port','caldera'):
    data=json.loads((src/(key+'.json')).read_text())
    template=root+'/'+data['level']
    path=root+'/Royale/'+data['level']
    lib.make_directory(root+'/Royale')
    if not lib.does_asset_exist(path) and lib.does_asset_exist(template):
        assert level.new_level_from_template(path,template),path
    yaw={'cinder':12,'relay':95,'port':0,'caldera':53}[key]
    _,sx,sy=data['sites'][0]
    spawn_x,spawn_y=sx-54*math.cos(math.radians(yaw)),sy-54*math.sin(math.radians(yaw))

    axis=data['axis'];n=len(axis);h=data['surface']
    def ground(x,y):
        gx=(x-axis[0])/10;gy=(y-axis[0])/10;i=int(gx);j=int(gy);tx=gx-i;ty=gy-j;k=j*n+i
        return (1-ty)*((1-tx)*h[k]+tx*h[k+1])+ty*((1-tx)*h[k+n]+tx*h[k+n+1])
    if lib.does_asset_exist(path):
        assert level.load_level(path)
        starts=[a for a in actors.get_all_level_actors() if isinstance(a,u.PlayerStart)]
        assert len(starts)==1,path
        starts[0].set_actor_location_and_rotation(u.Vector(spawn_x*100,spawn_y*100,ground(spawn_x,spawn_y)+140),u.Rotator(roll=0,pitch=0,yaw=yaw),False,False)
        field_dressing.install(key,data,ground,project,place,mesh,imported,kit)
        assert level.save_current_level()
        u.log('DISTRICT_UPDATED '+path)
        continue
    pts=[(x*100,y*100,h[j*n+i]) for j,y in enumerate(axis) for i,x in enumerate(axis)]
    tri=[]
    for j in range(n-1):
        for i in range(n-1):
            k=j*n+i;tri.extend(((k,k+n+1,k+1),(k,k+n,k+n+1)))
    terrain=mesh('Ground_'+data['level'],pts,tri,[(x/590,y/590) for x,y,z in pts],
         [(v/255,0,0,1) for v in data['roads']],material(key))
    sky=material(key,True)
    probe=imported('SkyLight_'+key,project.parents[1]/'assets/rally'/(key+'-light.hdr'))
    assert level.new_level(path)
    for a in actors.get_all_level_actors():
        if isinstance(a,(u.DirectionalLight,u.SkyLight,u.SkyAtmosphere,u.ExponentialHeightFog,u.PlayerStart,u.StaticMeshActor)):actors.destroy_actor(a)
    land=place(terrain,'Drivable terrain',0,0,0);land.tags=['DistrictGround']
    dome=place(lib.load_asset('/Game/DustCircuit/Art/SM_DesertSky'),'Photographic horizon',0,0,-32000,(6,6,6),54,sky)
    dome.static_mesh_component.set_cast_shadow(False);dome.static_mesh_component.set_collision_enabled(u.CollisionEnabled.NO_COLLISION)
    sun=actor(u.DirectionalLight,'Sun',0,0,4000)
    sun.set_actor_rotation(u.Rotator(roll=0,pitch=-38,yaw={'port':29,'cinder':78,'relay':-53,'caldera':123}[key]),False)
    sun.light_component.set_mobility(u.ComponentMobility.MOVABLE)
    sun.light_component.set_editor_property('intensity',4.0 if key=='relay' else 5.2)
    sun.light_component.set_editor_property('atmosphere_sun_light',False)
    fill=actor(u.SkyLight,'Photographic skylight',0,0,200)
    fill.light_component.set_mobility(u.ComponentMobility.MOVABLE)
    fill.light_component.set_editor_property('real_time_capture',False)
    fill.light_component.set_editor_property('source_type',u.SkyLightSourceType.SLS_SPECIFIED_CUBEMAP)
    fill.light_component.set_editor_property('cubemap',probe)
    fill.light_component.set_editor_property('source_cubemap_angle',54.0)
    for i,p in enumerate(data['props']):
        if p.get('detail'):continue
        x,y,t,s=p['x'],p['z'],p['type'],p['size']
        a=place(kit[t],t+' '+str(i+1),100*x,100*y,ground(x,y)-10,(s,s,s),math.degrees(p['yaw']))
        if t in ('Chevron','Scrub'):a.static_mesh_component.set_editor_property('ld_max_draw_distance',38000)
        a.tags=['DistrictProp']
    rock=lib.load_asset('/Game/DustCircuit/Art/SM_Sandstone' if key=='cinder' else '/Game/DustCircuit/Art/SM_Boulder')
    for i,o in enumerate(data['formations']):
        x,y,r=o['x'],o['z'],o['r']
        if key=='port':a=place(kit['Tank'],'Berth tank',x*100,y*100,ground(x,y)-35,(r/4.5,r/4.5,r/6))
        else:a=place(rock,'Rock formation',x*100,y*100,ground(x,y)-40,(r,r*.91,r*(1.45 if key=='caldera' else 1.05)),i*137)
        a.tags=['DistrictProp']
    for name,x,y in data['sites']:
        a=actor(u.TargetPoint,name,100*x,100*y,ground(x,y)+100)
        a.tags=['DistrictSite',name]
    for i,(x,y) in enumerate(data['depots']):
        a=actor(u.TargetPoint,'Supply stop '+str(i+1),100*x,100*y,ground(x,y)+80)
        a.tags=['DistrictDepot','Gun' if i%2==0 else 'Pod']
    _,sx,sy=data['sites'][0]
    actor(u.PlayerStart,'Arrival at '+data['sites'][0][0],spawn_x*100,spawn_y*100,ground(spawn_x,spawn_y)+140,yaw)
    cube=lib.load_asset('/Engine/BasicShapes/Cube')
    for x,y,w,d in [(1001,0,2,2004),(-1001,0,2,2004),(0,1001,2004,2),(0,-1001,2004,2)]:
        a=place(cube,'District perimeter',x*100,y*100,1000,(w,d,200))
        a.set_actor_hidden_in_game(True)
    u.get_editor_subsystem(u.UnrealEditorSubsystem).set_level_viewport_camera_info(u.Vector((sx-85)*100,(sy-85)*100,ground(sx,sy)+4500),u.Rotator(roll=0,pitch=-19,yaw=45))
    field_dressing.install(key,data,ground,project,place,mesh,imported,kit)
    assert level.save_current_level()
    u.log('DISTRICT_READY '+path+' props='+str(len(data['props'])+len(data['formations'])))
