"""Install the reproducible environmental art layer into an existing district level."""
import math
import struct
import unreal as u
from district_backdrops import place_showcase,place_relief

edit=u.MaterialEditingLibrary
lib=u.EditorAssetLibrary
art='/Game/DustCircuit/Districts/Art'
props=u.MaterialProperty
samplers=u.MaterialSamplerType
distances={'Brush':220,'Scree':270,'Snag':500,'Outcrop':1000,'Generator':210,'FreightBox':200,
           'Drum':175,'FuelCan':90,'GasBottle':145,'Jersey':260,'Forklift':300,'Conveyor':650,'WeatherHut':550,'PipeWorks':400,'Coaster':3000}
hardware={'Conveyor','WeatherHut','PipeWorks','Forklift','Gantry','Workshop','Tank','Headframe','Container','CoolingStack','Dish'}
def create(name):
    mat=u.AssetToolsHelpers.get_asset_tools().create_asset(name,art,u.Material,u.MaterialFactoryNew())
    assert mat,name
    return mat
def node(mat,kind,x,y):return edit.create_material_expression(mat,kind,x,y)
def wire(a,out,b,pin):assert edit.connect_material_expressions(a,out,b,pin),(str(a),str(b),pin)
def finish(mat):
    edit.recompile_material(mat)
    assert lib.save_loaded_asset(mat,False),mat.get_name()
    return mat
def assign(n,out,slot):assert edit.connect_material_property(n,out,slot),slot
def sample(mat,tex,sampler,x,y):
    n=node(mat,u.MaterialExpressionTextureSample,x,y)
    n.texture=tex;n.sampler_type=sampler
    return n
def mask_texture(imported,name,path):
    t=imported(name,path)
    t.set_editor_property('srgb',False)
    t.set_editor_property('compression_settings',u.TextureCompressionSettings.TC_MASKS)
    lib.save_loaded_asset(t,False)
    return t
def custom(mat,code,inputs,x,y):
    n=node(mat,u.MaterialExpressionCustom,x,y)
    pins=[]
    for name,_,_ in inputs:
        pin=u.CustomInput();pin.set_editor_property('input_name',name);pins.append(pin)
    n.set_editor_property('inputs',pins)
    n.set_editor_property('code',code)
    n.set_editor_property('output_type',u.CustomMaterialOutputType.CMOT_FLOAT3)
    for name,source,output in inputs:wire(source,output,n,name)
    return n
def scanned_material(name,project,imported):
    matname='M_Field_'+name
    if lib.does_asset_exist(art+'/'+matname):return lib.load_asset(art+'/'+matname)
    folder=project/'Saved/Authoring/field-scans'
    mat=create(matname)
    color=sample(mat,imported('T_Field_'+name+'_C',folder/(name+'-color.png')),samplers.SAMPLERTYPE_COLOR,-500,0)
    normal=sample(mat,imported('T_Field_'+name+'_N',folder/(name+'-normal.png'),True),samplers.SAMPLERTYPE_NORMAL,-500,220)
    packed=sample(mat,mask_texture(imported,'T_Field_'+name+'_ORM',folder/(name+'-orm.png')),samplers.SAMPLERTYPE_MASKS,-500,460)
    if name=='Brush':
        mat.set_editor_property('blend_mode',u.BlendMode.BLEND_MASKED)
        mat.set_editor_property('two_sided',True)
        mat.set_editor_property('opacity_mask_clip_value',.36)
        assign(color,'A',props.MP_OPACITY_MASK)
    assign(color,'RGB',props.MP_BASE_COLOR);assign(normal,'RGB',props.MP_NORMAL)
    for channel,slot in [('R',props.MP_AMBIENT_OCCLUSION),('G',props.MP_ROUGHNESS),('B',props.MP_METALLIC)]:assign(packed,channel,slot)
    return finish(mat)
def field_mesh(name,project,imported,mesh):
    meshname={'Generator':'SM_Field_Genset','Outcrop':'SM_Field_GraniteOutcrop'}.get(name,'SM_Field_'+name)
    path=art+'/'+meshname
    if lib.does_asset_exist(path):return lib.load_asset(path)
    data=(project.parents[1]/'assets/field'/(name+'.mesh')).read_bytes()
    nv,ni=struct.unpack_from('<II',data)
    assert len(data)==8+nv*32+ni*4 and ni%3==0
    rows=list(struct.iter_unpack('<8f',data[8:8+nv*32]))
    tri=list(struct.iter_unpack('<3I',data[8+nv*32:]))
    if name in ('Generator','Outcrop'):
        # Split overlapping shells into triangle islands. Keep the scan normals and UV seams.
        rows=[rows[index] for face in tri for index in face]
        tri=[(i,i+1,i+2) for i in range(0,len(rows),3)]
    result=mesh(meshname,[(p[0]*100,p[2]*100,p[1]*100) for p in rows],tri,[p[6:8] for p in rows],
                [],scanned_material(name,project,imported),[(p[3],p[5],p[4]) for p in rows],name!='Brush')
    return result
def aged_paint(project,imported):
    name='M_Field_WeatheredPaint'
    if lib.does_asset_exist(art+'/'+name):return lib.load_asset(art+'/'+name)
    m=create(name)
    photo=node(m,u.MaterialExpressionTextureObject,-780,0)
    photo.texture=imported('T_Field_SurfaceWear',project/'Saved/Authoring/field-scans/SurfaceWear.png')
    pos=node(m,u.MaterialExpressionWorldPosition,-780,180)
    paint=node(m,u.MaterialExpressionVertexColor,-780,350)
    code="""float2 uv=float2(P.x*.0031+P.y*.0023, P.z*.0041+P.y*.0007);
float3 pat=Texture2DSample(Wear,WearSampler,uv).rgb;
float val=dot(pat,float3(.22,.66,.12));
float oxidation=saturate((pat.r-pat.b)*1.8-.035);
return Base*(.69+.70*saturate(val*2.0))*(1-.24*oxidation)+float3(.10,.035,.012)*oxidation;"""
    assign(custom(m,code,[('P',pos,''),('Wear',photo,''),('Base',paint,'')],-270,80),'',props.MP_BASE_COLOR)
    for slot,value,y in [(props.MP_ROUGHNESS,.71,320),(props.MP_METALLIC,.24,430)]:
        n=node(m,u.MaterialExpressionConstant,-200,y);n.r=value;assign(n,'',slot)
    return finish(m)
def road_surface(key,project,imported):
    name='M_Field_Ground_'+key
    if lib.does_asset_exist(art+'/'+name):return lib.load_asset(art+'/'+name)
    m=create(name)
    base=sample(m,lib.load_asset(art+'/T_'+key+'_color'),samplers.SAMPLERTYPE_COLOR,-750,0)
    detail=sample(m,lib.load_asset('/Game/DustCircuit/Art/riverbed'),samplers.SAMPLERTYPE_COLOR,-750,210)
    normal=sample(m,lib.load_asset(art+'/T_'+key+'_normal'),samplers.SAMPLERTYPE_NORMAL,-230,550)
    packed=sample(m,mask_texture(imported,'T_Field_Tracks_'+key,project/'Saved/Authoring/districts'/(key+'-tracks.png')),samplers.SAMPLERTYPE_MASKS,-470,420)
    pos=node(m,u.MaterialExpressionWorldPosition,-1020,440)
    uv=custom(m,'return float3(P.xy/240000.0+0.5,0);',[('P',pos,'')],-800,440)
    uv.set_editor_property('output_type',u.CustomMaterialOutputType.CMOT_FLOAT2);uv.set_editor_property('code','return P.xy/240000.0+0.5;')
    wire(uv,'',packed,'')
    tint={'relay':'float3(.44,.54,.60)','port':'float3(.24,.25,.25)','cinder':'float3(.64,.43,.26)','caldera':'float3(.32,.27,.25)'}[key]
    code='float l=dot(Stone,float3(.23,.6,.17));float3 road='+tint+'*(.19+1.40*l);float3 ground=lerp(Base,road,saturate(Mask.r*1.08))*(1-.42*Mask.g);return lerp(ground,float3(.66,.48,.18),Mask.b*.87);'
    assign(custom(m,code,[('Base',base,'RGB'),('Stone',detail,'RGB'),('Mask',packed,'RGB')],-120,0),'',props.MP_BASE_COLOR)
    assign(normal,'RGB',props.MP_NORMAL)
    rough=node(m,u.MaterialExpressionConstant,-140,460);rough.r=.91;assign(rough,'',props.MP_ROUGHNESS)
    return finish(m)
def install(key,data,ground,project,place,mesh,imported,kit):
    actors=u.get_editor_subsystem(u.EditorActorSubsystem)
    paint=aged_paint(project,imported)
    terrain=road_surface(key,project,imported)
    for a in actors.get_all_level_actors():
        if a.actor_has_tag('FieldDressing'):actors.destroy_actor(a);continue
        if not isinstance(a,u.StaticMeshActor):continue
        comp=a.static_mesh_component
        if a.actor_has_tag('DistrictGround'):comp.set_material(0,terrain)
        elif a.actor_has_tag('DistrictProp') and comp.static_mesh and comp.static_mesh.get_name().removeprefix('SM_') in hardware:
            comp.set_material(0,paint)
    counts={}
    for p in data['props']:
        if not p.get('detail'):continue
        t=p['type'];counts[t]=counts.get(t,0)+1
        if t not in kit:kit[t]=field_mesh(t,project,imported,mesh)
        x,y,s=p['x'],p['z'],p['size']
        # Bedrock is embedded to prevent a visible gap where sloping ground falls away.
        sink={'Outcrop':.87,'Scree':.15,'Snag':.16,'Brush':.08}.get(t,0)*s
        a=place(kit[t],t+' detail '+str(counts[t]),x*100,y*100,ground(x,y)-sink*100,(s,s,s),math.degrees(p['yaw']),paint if t in hardware else None)
        a.tags=['FieldDressing','DistrictProp']
        comp=a.static_mesh_component
        comp.set_editor_property('ld_max_draw_distance',float(distances[t]*100))
        if t=='Brush':comp.set_collision_enabled(u.CollisionEnabled.NO_COLLISION)
    if key=='port':
        sea_mat='M_Field_HarborWater'
        if lib.does_asset_exist(art+'/'+sea_mat):water=lib.load_asset(art+'/'+sea_mat)
        else:
            water=create(sea_mat)
            tint=node(water,u.MaterialExpressionConstant3Vector,-200,0);tint.constant=u.LinearColor(.041,.111,.126,1)
            assign(tint,'',props.MP_BASE_COLOR)
            rough=node(water,u.MaterialExpressionConstant,-220,130);rough.r=.27;assign(rough,'',props.MP_ROUGHNESS)
            finish(water)
        watermesh=mesh('SM_HarborWater',[(-350000,-100400,285),(350000,-100400,285),(350000,-350000,285),(-350000,-350000,285)],[(0,1,2),(0,2,3)],[(0,0),(100,0),(100,50),(0,50)],[],water,collision=False)
        a=place(watermesh,'Outer harbour',0,0,0);a.tags=['FieldDressing']
        a.static_mesh_component.set_collision_enabled(u.CollisionEnabled.NO_COLLISION)
    place_relief(key,project,mesh,place,terrain)
    counts['FabShowcase']=place_showcase(key,data,ground,project,place)
    u.log('FIELD_DRESSING '+key+' '+str(counts))
