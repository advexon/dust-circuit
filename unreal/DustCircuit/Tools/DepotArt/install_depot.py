"""Install authored service workshops, documented tank coatings, aprons and district daylight in UE 5.5."""
import json
import math
import os
import sys
from pathlib import Path
import unreal as u

project=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())).resolve()
sys.path.insert(0,str(project/'Tools/DepotArt'))
from apron_ground import place_apron, read_surfaces
game=project.parents[1]
src=Path(os.environ.get("DUST_DEPOT_SOURCE",str(game/"assets/depot")))
folder="/Game/DustCircuit/Depot"
lib=u.EditorAssetLibrary
edit=u.MaterialEditingLibrary
tools=u.AssetToolsHelpers.get_asset_tools()
sm=u.get_editor_subsystem(u.StaticMeshEditorSubsystem) or u.get_default_object(u.StaticMeshEditorSubsystem)
levels=u.get_editor_subsystem(u.LevelEditorSubsystem)
actors=u.get_editor_subsystem(u.EditorActorSubsystem)
lib.make_directory(folder)
mats=u.MaterialProperty
texture_cache={}
def texture(path,mode):
    if not path:return None
    file=src/path
    name='T_'+file.stem
    # Scanned individual channels share file names across source materials.
    if file.stem in ('Diffuse','nor_dx','arm'):name='T_'+file.parent.name+'_'+file.stem
    if file.stem=='TankStencil':name='T_TankStencil'
    target=folder+'/'+name
    if target in texture_cache:return texture_cache[target]
    if lib.does_asset_exist(target):asset=lib.load_asset(target)
    else:
        task=u.AssetImportTask();task.filename=str(file);task.destination_name=name;task.destination_path=folder
        task.automated=task.save=True;tools.import_asset_tasks([task]);asset=lib.load_asset(target)
    assert isinstance(asset,u.Texture2D),(target,file,asset)
    asset.set_editor_property('srgb',mode=='color')
    asset.set_editor_property('never_stream',False)
    asset.set_editor_property('compression_settings',{'color':u.TextureCompressionSettings.TC_DEFAULT,'normal':u.TextureCompressionSettings.TC_NORMALMAP,'mask':u.TextureCompressionSettings.TC_MASKS}[mode])
    if mode=='normal':asset.set_editor_property('flip_green_channel','nor_gl' in file.stem)
    lib.save_loaded_asset(asset,False);texture_cache[target]=asset
    return asset
def mat_new(name):
    path=folder+'/'+name
    m=lib.load_asset(path) if lib.does_asset_exist(path) else tools.create_asset(name,folder,u.Material,u.MaterialFactoryNew())
    edit.delete_all_material_expressions(m)
    return m
def node(m,c,x=0,y=0):return edit.create_material_expression(m,c,x,y)
def sample(m,tex,mode,x,y,uv=None):
    n=node(m,u.MaterialExpressionTextureSample,x,y);n.texture=tex
    n.sampler_type={'color':u.MaterialSamplerType.SAMPLERTYPE_COLOR,'normal':u.MaterialSamplerType.SAMPLERTYPE_NORMAL,'mask':u.MaterialSamplerType.SAMPLERTYPE_MASKS}[mode]
    if uv:wire(uv,'',n,'UVs')
    return n
def prop(n,s,p):assert edit.connect_material_property(n,s,p),(n,s,p)
def wire(a,o,b,i):assert edit.connect_material_expressions(a,o,b,i),(a,o,b,i)
def finish(m):
    edit.recompile_material(m)
    assert lib.save_loaded_asset(m,False)
    return m
def constant(m,v,x,y):
    if isinstance(v,tuple):
        p=node(m,u.MaterialExpressionConstant3Vector,x,y);p.constant=u.LinearColor(*v,1)
    else:
        p=node(m,u.MaterialExpressionConstant,x,y);p.r=v
    return p
def shader(m,code,data,t,x,y):
    n=node(m,u.MaterialExpressionCustom,x,y);pins=[]
    for k,_,_ in data:
        pin=u.CustomInput();pin.set_editor_property('input_name',k);pins.append(pin)
    n.set_editor_property('inputs',pins);n.set_editor_property('code',code);n.set_editor_property('output_type',getattr(u.CustomMaterialOutputType,'CMOT_FLOAT'+str(t)))
    for k,a,ch in data:wire(a,ch,n,k)
    return n
def material(slot,files):
    m=mat_new('M_'+slot)
    a,n,r=[texture(f,t) for f,t in zip(files,('color','normal','mask'))]
    if a:prop(sample(m,a,'color',-520,0),'RGB',mats.MP_BASE_COLOR)
    else:prop(constant(m,(.032,.041,.042),-500,0),'',mats.MP_BASE_COLOR)
    if n:prop(sample(m,n,'normal',-520,200),'RGB',mats.MP_NORMAL)
    if r:
        mask=sample(m,r,'mask',-550,400)
        prop(mask,'R',mats.MP_AMBIENT_OCCLUSION);prop(mask,'G',mats.MP_ROUGHNESS);prop(mask,'B',mats.MP_METALLIC)
    else:
        prop(constant(m,.42 if slot=='enamel_sign' else .69,-420,300),'',mats.MP_ROUGHNESS)
    # Glass reads as the dark interior beyond the physical window muntins. Opaque to avoid a nesting/sorting cost.
    if slot.endswith('windows_glass'):
        prop(constant(m,(.043,.073,.079),-315,-100),'',mats.MP_BASE_COLOR)
        prop(constant(m,.19,-315,80),'',mats.MP_ROUGHNESS)
    return finish(m)
def coating():
    m=mat_new('M_ProcessVessel')
    meshpos=node(m,u.MaterialExpressionWorldPosition,-1440,-210)
    local=node(m,u.MaterialExpressionTransformPosition,-1210,-210)
    local.set_editor_property('transform_source_type',u.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_WORLD)
    local.set_editor_property('transform_type',u.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_LOCAL)
    wire(meshpos,'',local,'')
    uv=shader(m,'return float2((atan2(P.y,P.x)/6.2831853+.5)*12., -P.z/185.);',[('P',local,'')],2,-1000,-250)
    paint=sample(m,texture('source/worn_corrugated_iron/Diffuse.jpg','color'),'color',-735,-210,uv)
    orm=sample(m,texture('source/worn_corrugated_iron/arm.jpg','mask'),'mask',-735,60,uv)
    vert=node(m,u.MaterialExpressionVertexColor,-735,220)
    markuv=shader(m,'return float2(1.48-frac(atan2(P.y,P.x)/6.2831853*3.+.35)*2., 1.-(P.z-390.)/205.);',[('P',local,'')],2,-1000,460)
    mark=sample(m,texture('art/TankStencil.png','color'),'color',-735,480,markuv)
    col=shader(m,"""
float shell=saturate((dot(Vertex.rgb,float3(.2126,.7152,.0722))-.045)*9.);
float wear=saturate(dot(Scan,float3(.2126,.7152,.0722))*1.4);
float3 alloy=lerp(float3(.29,.33,.31),float3(.53,.57,.51),wear);
float seam=1.-smoothstep(.55,1.25,abs(frac(P.z/173.+.5)-.5)*173.);
float damp=1.-smoothstep(10.,135.,P.z);
alloy*=1.-.24*seam-.22*damp;
float printed=step(0.,Coord.x)*step(Coord.x,1.)*step(0.,Coord.y)*step(Coord.y,1.)*Alpha*(.76+.21*wear);
return lerp(Vertex.rgb*(.58+.55*wear),lerp(alloy,Mark,printed),shell);""",
        [('P',local,''),('Scan',paint,'RGB'),('Vertex',vert,''),('Coord',markuv,''),('Alpha',mark,'A'),('Mark',mark,'RGB')],3,-280,-125)
    prop(col,'',mats.MP_BASE_COLOR)
    rough=shader(m,'return clamp(.34+.47*R,.42,.87);',[('R',orm,'G')],1,-260,175)
    prop(rough,'',mats.MP_ROUGHNESS);prop(constant(m,.13,-220,350),'',mats.MP_METALLIC)
    return finish(m)
def apron():
    m=mat_new('M_MaintenanceApron')
    m.set_editor_property('material_domain',u.MaterialDomain.MD_SURFACE)
    m.set_editor_property('blend_mode',u.BlendMode.BLEND_MASKED)
    m.set_editor_property('opacity_mask_clip_value',.42)
    uv=node(m,u.MaterialExpressionTextureCoordinate,-1200,-330)
    ground=node(m,u.MaterialExpressionWorldPosition,-1200,90)
    repeat=shader(m,'return P.xy / 198.;',[('P',ground,'')],2,-970,100)
    mask=sample(m,texture('art/BayMask.png','mask'),'mask',-830,-330,uv)
    base=sample(m,texture('source/worn_asphalt/Diffuse.jpg','color'),'color',-720,80,repeat)
    rough=sample(m,texture('source/worn_asphalt/arm.jpg','mask'),'mask',-720,310,repeat)
    col=shader(m,"return lerp(Base*float3(1.03,.95,.87),float3(.61,.52,.32),Mark);",[('Base',base,'RGB'),('Mark',mask,'R')],3,-250,-155)
    prop(col,'',mats.MP_BASE_COLOR);prop(mask,'G',mats.MP_OPACITY_MASK);prop(rough,'G',mats.MP_ROUGHNESS)
    return finish(m)
if os.environ.get('DUST_DEPOT_REUSE_ASSETS')=='1':
    factory=lib.load_asset(folder+'/SM_ServiceWorkshop')
    tankmat=coating();asphalt=apron()
    assert factory and tankmat and asphalt and factory.get_num_lods()==4
else:
    slots=json.loads((src/'export/slots.json').read_text())
    surfaces={name:material(name,files) for name,files in slots.items()}
    tankmat=coating();asphalt=apron()
    workshop_path=folder+'/SM_ServiceWorkshop'
    task=u.AssetImportTask();task.filename=str(src/'export/SM_ServiceWorkshop.fbx');task.destination_path=folder
    task.destination_name='SM_ServiceWorkshop';task.replace_existing=task.automated=task.save=True
    options=u.FbxImportUI();options.import_materials=False;options.import_textures=False
    options.import_mesh=True;options.import_as_skeletal=False;options.automated_import_should_detect_type=False;options.mesh_type_to_import=u.FBXImportType.FBXIT_STATIC_MESH
    options.static_mesh_import_data.combine_meshes=True;options.static_mesh_import_data.auto_generate_collision=False
    task.options=options;tools.import_asset_tasks([task])
    factory=lib.load_asset(workshop_path);assert factory,task.imported_object_paths
    assigned=[]
    for i,slot in enumerate(factory.static_materials):
        key=str(slot.material_slot_name)
        key=key.removesuffix('_Material')
        assert key in surfaces,(i,key,[s.material_slot_name for s in factory.static_materials])
        factory.set_material(i,surfaces[key]);assigned.append(key)
    assert len(assigned)>=8,assigned
    reduction=[u.StaticMeshReductionSettings(percent_triangles=k,screen_size=s) for k,s in ((1.,1.),(.44,.24),(.15,.095),(.045,.032))]
    assert sm.set_lods(factory,u.StaticMeshReductionOptions(auto_compute_lod_screen_size=False,reduction_settings=reduction))==len(reduction)
    assert lib.save_loaded_asset(factory,False)
    bounds=factory.get_bounding_box();size=bounds.max-bounds.min
    assert 1200<size.x<1700 and 650<size.y<1160 and 520<size.z<800,(bounds.min,bounds.max)
kits={
    'CinderBasin':(5050,-31,.0033,.19),
    'WhiteoutRelay':(6100,-30,.0029,.14),
    'TidebreakPort':(5620,-39,.0041,.17),
    'EmberCaldera':(4680,-28,.0046,.17),
    'Terrain001':(5260,-36,.0032,.11),
    'Terrain002':(5680,-39,.0038,.12),
    'OsmicRally':(5550,-40,.0035,.14),
    'SmallCircuit':(5350,-36,.0033,.13),
}
tag='DistrictDepotArchitecture'
scan={}
for district,(kelvin,pitch,density,opacity) in kits.items():
    assert levels.load_level('/Game/DustCircuit/Districts/Royale/'+district),district
    existing=actors.get_all_level_actors()
    previous=[actor for actor in existing if actor.actor_has_tag(tag)]
    for actor in previous:actors.destroy_actor(actor)
    workshops=[];tanks=[];sun=[];fog=[];sky=[]
    for a in existing:
        if a in previous:continue
        if isinstance(a,u.StaticMeshActor):
            comp=a.static_mesh_component;mesh=comp.static_mesh
            if mesh and mesh.get_name()=='SM_Workshop':workshops.append(a)
            if mesh and mesh.get_name()=='SM_Tank':tanks.append(a)
        elif isinstance(a,u.DirectionalLight):sun.append(a)
        elif isinstance(a,u.ExponentialHeightFog):fog.append(a)
        elif isinstance(a,u.SkyLight):sky.append(a)
    assert workshops,district
    surfaces=read_surfaces(existing)
    ordered=sorted(workshops,key=lambda a:(a.get_actor_location().x,a.get_actor_location().y))
    for i,original in enumerate(ordered):
        pos=original.get_actor_location();rot=original.get_actor_rotation();scale=original.get_actor_scale3d()
        new=actors.spawn_actor_from_class(u.StaticMeshActor,pos,rot)
        new.set_actor_label(original.get_actor_label()+' | district fleet works')
        mesh=new.static_mesh_component;mesh.set_static_mesh(factory)
        mesh.set_collision_profile_name('NoCollision')
        mesh.set_collision_enabled(u.CollisionEnabled.NO_COLLISION)
        if hasattr(mesh,'set_can_ever_affect_navigation'):
            mesh.set_can_ever_affect_navigation(False)
        new.set_actor_scale3d(scale);new.tags=[tag]
        # The original cooked collider retains the exact contact and sight traces used by AI and players.
        original.set_actor_hidden_in_game(True)
        place_apron(original,actors,surfaces,asphalt,f'{folder}/Ground/SM_{district}_Apron{i:02d}',tag)
    for a in tanks:a.static_mesh_component.set_material(0,tankmat)
    for a in sky:
        c=a.light_component
        if district in ('CinderBasin','EmberCaldera'):c.set_light_color(u.LinearColor(1.,.91,.77,1))
    for a in sun:
        c=a.light_component;c.set_editor_property('use_temperature',True);c.set_editor_property('temperature',kelvin)
        c.set_editor_property('light_source_angle',1.25)
        rot=a.get_actor_rotation();rot.pitch=pitch;a.set_actor_rotation(rot,False)
    if not fog:
        a=actors.spawn_actor_from_class(u.ExponentialHeightFog,u.Vector(0,0,-500),u.Rotator())
        a.tags=[tag];a.set_actor_label('Dust horizon | '+district);fog=[a]
    for a in fog:
        c=a.get_component_by_class(u.ExponentialHeightFogComponent);c.set_editor_property('fog_density',density)
        c.set_editor_property('start_distance',9500.);c.set_editor_property('fog_max_opacity',opacity)
        c.set_editor_property('enable_volumetric_fog',False)
    assert levels.save_current_level()
    scan[district]=dict(workshops=len(workshops),aprons=len(workshops),tanks=len(tanks),directional=len(sun),sky=len(sky),fog=len(fog),temperature=kelvin)
    u.log('DEPOT_DISTRICT '+district+' '+str(scan[district]))
# The crate's static and instanced components share one native shader permutation.
supply=lib.load_asset('/Game/DustCircuit/Loot/M_SupplyWood')
edit.set_material_usage(supply,u.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES)
edit.recompile_material(supply)
assert lib.save_loaded_asset(supply,False)
out=project/'Saved/DepotArt';out.mkdir(exist_ok=True)
(out/'districts.json').write_text(json.dumps(scan,indent=2))
u.log('DEPOT_COMPLETE '+str([factory.get_num_triangles(i) for i in range(factory.get_num_lods())]))