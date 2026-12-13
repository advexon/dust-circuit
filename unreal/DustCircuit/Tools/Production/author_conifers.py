"""Bake six evergreen silhouettes and update existing tree slots without changing collision."""
from pathlib import Path
from math import sin,cos,tau
from collections import Counter
from random import Random
import sys,json,unreal as u

project=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())).resolve()
sys.path[:0]=[str(project/'Tools/Production'),str(project/'Tools/DepotArt')]
import industrial_detail as kit
from author_world_finish import Graph,art,prop,lib,st
from apron_ground import read_surfaces,surface_z

root=art+'Verge'
lib.make_directory(root)
# Height, spread radius, first live whorl, crown shape, downward slope, mature trunk radius.
forms={
    'Pine':         (1190,232,220,.84,.43,20),
    'HighFir':      (1340,187,302,.72,.37,18),
    'ScotsPine':    (1160,309,408,.41,.14,23),
    'BlackSpruce':  (1040,194,143,.74,.51,16),
    'SnowFir':      (1140,236,179,.83,.61,19),
    'SnowSpruce':   (1270,183,252,.70,.56,18)
}
vintage=['WhiteoutRelay','Terrain001','Terrain002','OsmicRally','SmallCircuit']

def leaf_shader():
    task=u.AssetImportTask()
    task.filename=str(project.parents[1]/'assets/forest/T_ConiferSprays.png')
    task.automated=True
    task.replace_existing=True
    task.destination_path=root
    task.destination_name='T_ConiferSprays'
    u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    leaf=root+'/T_ConiferSprays'
    atlas=lib.load_asset(leaf)
    assert atlas and atlas.blueprint_get_size_x()==2048
    atlas.set_editor_property('srgb',True)
    atlas.set_editor_property('compression_settings',u.TextureCompressionSettings.TC_BC7)
    atlas.set_editor_property('lod_group',u.TextureGroup.TEXTUREGROUP_WORLD)
    atlas.set_editor_property('never_stream',True)
    atlas.set_editor_property('do_scale_mips_for_alpha_coverage',True)
    atlas.set_editor_property('alpha_coverage_thresholds',u.Vector4(0,0,0,.33))
    assert lib.save_loaded_asset(atlas,False)
    g=Graph(root+'/M_Conifer')
    g.mat.set_editor_property('blend_mode',u.BlendMode.BLEND_MASKED)
    g.mat.set_editor_property('two_sided',True)
    g.mat.set_editor_property('opacity_mask_clip_value',.33)
    g.mat.set_editor_property('shading_model',u.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE)
    v=g.node(u.MaterialExpressionVertexColor,-910,92)
    sprays=g.tex(leaf,st.SAMPLERTYPE_COLOR,-265)
    timber=g.tex(art+'T_Field_Snag_C',st.SAMPLERTYPE_COLOR,370)
    pos=g.node(u.MaterialExpressionObjectPositionWS,-835,715)
    # One section per tree. The trunk uses a separate repeat to the left of
    # the atlas. This survives mesh reduction and vertex colour compression.
    uv=g.node(u.MaterialExpressionTextureCoordinate,-1410,41)
    leafmask=g.custom('return step(0.,Coord.x);',[('Coord',uv,'')],1,-1090,99)
    pins=[('Bark',timber,'RGB'),('F',leafmask,''),('Albedo',sprays,'RGB'),('Tint',v,''),('Origin',pos,'')]
    g.put(g.custom("""
float patch=frac(dot(Origin.xy,float2(.000317,.000132)));
float3 pine=Albedo*lerp(float3(.64,.74,.89),float3(1.10,1.,.72),patch);
float snow=smoothstep(.23,.62,Albedo.b);
float3 needles=lerp(pine*1.22,Albedo*1.28,snow);
float lum=dot(Bark,float3(.24,.61,.15));
float3 trunk=float3(.155,.102,.066)*clamp(.25+lum*4.7,.23,1.62);
return lerp(trunk,needles,F)*Tint;
""",pins,3,-350,-285),prop.MP_BASE_COLOR)
    g.put(g.custom("return lerp(1.,A,F);",[('A',sprays,'A'),('F',leafmask,'')],1,-310,80),prop.MP_OPACITY_MASK)
    g.put(g.custom("return F*Tint*Albedo*float3(.38,.49,.24);",
          [('F',leafmask,''),('Tint',v,''),('Albedo',sprays,'RGB')],3,-330,261),prop.MP_SUBSURFACE_COLOR)
    g.put(g.custom("return .94-F*.19;",[('F',leafmask,'')],1,-325,427),prop.MP_ROUGHNESS)
    g.put(g.custom("return .14+F*.03;",[('F',leafmask,'')],1,-312,571),prop.MP_SPECULAR)
    # Bounce some skylight into the interior where the overlapping cards
    # would otherwise read as black, especially on the single-cascade preset.
    g.put(g.custom("return F*min(Albedo,.14)*float3(.21,.225,.20);",
          [('F',leafmask,''),('Albedo',sprays,'RGB')],3,-285,748),prop.MP_EMISSIVE_COLOR)
    g.finish()
    return g.mat

def geometry(name,seed,lod=0):
    h,r,skirt,profile,drop,radius=forms[name]
    snow=name.startswith('Snow')
    rng=Random(seed)
    m=kit.Batch()
    def face(p,col,uv):
        index=len(m.points)
        m.points.extend(p)
        m.triangles.extend([(index,index+2,index+1),(index,index+3,index+2)])
        m.colors.extend(col)
        m.uv.extend(uv)
    lean=rng.uniform(-42,42)
    def core(z):
        return (lean*(z/h)**1.35+3*sin(11*z/h),11*sin(z/h*3.6)+3*sin(z*.013))
    sides=(13,10,7,5)[lod]
    def trunk(z,i):
        a=tau*i/sides
        rad=radius*(1.-.95*(z/h)**1.05)*(1+.086*sin(a*5.))
        if z<100:rad*=1+max(0,1-z/100)*(.43+.32*sin(7*a))
        x,y=core(z)
        return x+rad*cos(a),y+rad*sin(a),z
    levels=[0,42,118,253,391,532,689,804,941,1037,h]
    levels=[z for z in levels if z<=h]
    if lod>=2:levels=[0,118,532,h] if lod==2 else [0,h]
    for j,(z0,z1) in enumerate(zip([-128]+levels,levels)):
        for i in range(sides):
            def point(z,n):
                x,y,_=trunk(max(z,0),n)
                return x,y,z
            coords=[(z0,i),(z0,i+1),(z1,i+1),(z1,i)]
            def light(z,k):
                l=(.57+.25*sin(5*k*tau/sides)+.08*cos(z*.019))*min(1,max(.42,(z+50)/119))
                return (l,l,l,0)
            face([point(z,k) for z,k in coords],[light(z,k) for z,k in coords],
                [(k/sides-2,z/278) for z,k in coords])
    # Spiral whorls, split limbs and vertical secondary sprays. The ridge of
    # each bough is raised, so both top and side views retain real volume.
    def bough(z,a,length,sag,spread,brightness,tile,loaded,roll=.0):
        cx,cy=core(z)
        ca,sa=cos(a),sin(a)
        curl=rng.uniform(-.13,.13)
        arch=rng.uniform(-.16,.10)
        def vert(d,w):
            along=d*length
            side=(curl*d*d+spread*w*cos(roll))*length
            down=(sag*d+arch*4*d*(1-d)+abs(w)*spread*.36-w*spread*sin(roll))*length
            return cx+ca*along-sa*side,cy+sa*along+ca*side,z-down
        # Remove the internal folds first, then the small upright twigs.
        # Each distance retains full UV islands and the same branch tips.
        upright=abs(roll)>1.
        if lod==3 and upright:return
        rows=((0.,.51),(.51,1.)) if lod==0 or (lod==1 and not upright) else ((0.,1.),)
        widths=((-1.,0.),(0.,1.)) if lod==0 or (lod==1 and upright) else ((-1.,1.),)
        for low,high in rows:
            for edge,end in widths:
                coords=((low,edge),(high,edge),(high,end),(low,end))
                def tint(d,w):
                    b=min(.99,brightness*(.42+.60*d)*(.96+.04*w))
                    return b,b,b,1
                face([vert(d,w) for d,w in coords],[tint(d,w) for d,w in coords],
                     [((tile+.009+.982*d)*.5,(int(loaded)+.5+w*.491)*.5) for d,w in coords])
    turns=17 if profile>.5 else 13
    yellow=name in ('HighFir','ScotsPine')
    for j in range(turns):
        t=j/turns
        angle=j*2.39996+rng.uniform(-.7,.7)
        n=round(10-4*t+rng.uniform(-1.4,1.1))
        for i in range(n):
            a=angle+i*tau/n+rng.uniform(-.18,.18)
            z=skirt+t*(h-skirt)+rng.uniform(-26.,26.)
            length=rng.uniform(.71,1.19)*r*(1.-t)**profile+26*t
            if j==0:length*=rng.uniform(.57,.99)
            sag=drop+rng.uniform(-.21,.14)-t*.38
            tint=rng.uniform(.70,1.16)*(.84+.21*t)
            tile=int((rng.random()<.68)==yellow)
            bough(z,a,length,sag,rng.uniform(.255,.41),tint,tile,snow and rng.random()<.81,rng.uniform(-.38,.38))
            if i%3!=0:
                bough(z+6,a+.06,length*.94,sag-.04,.232,tint*.87,tile,snow and rng.random()<.34,1.44)
    for i in range(24):
        t=i/24.
        bough(h-190+i*7.3,i*2.4,71-51*t,-.58-.82*t,.48,.98,int(yellow),snow)
    return m


def bake():
    from verge_kit import bake_mesh
    material=leaf_shader()
    meshes={}
    sm=u.get_editor_subsystem(u.StaticMeshEditorSubsystem) or u.get_default_object(u.StaticMeshEditorSubsystem)
    for idx,name in enumerate(forms):
        tree=geometry(name,6008+idx*971)
        mesh=bake_mesh(tree,name,material)
        settings=[u.StaticMeshReductionSettings(percent_triangles=1.,screen_size=size)
                  for size in (1.,.134,.061,.026)]
        assert sm.set_lods(mesh,u.StaticMeshReductionOptions(auto_compute_lod_screen_size=False,
                            reduction_settings=settings))==len(settings)
        for i in range(1,4):
            dec=geometry(name,6008+idx*971,i)
            buf=u.GeometryScriptSimpleMeshBuffers()
            buf.vertices,buf.vertex_colors=dec.points,dec.colors
            buf.triangles,buf.uv0=dec.triangles,dec.uv
            dyn=u.DynamicMesh()
            dyn.append_buffers_to_mesh(buf)
            dest=u.GeometryScriptMeshWriteLOD()
            dest.set_editor_property('lod_index',i)
            _,status=u.GeometryScript_AssetUtils.copy_mesh_to_static_mesh(
                dyn,mesh,u.GeometryScriptCopyMeshToAssetOptions(),dest)
            assert status==u.GeometryScriptOutcomePins.SUCCESS
        counts=[mesh.get_num_triangles(i) for i in range(mesh.get_num_lods())]
        assert counts[0]>1000 and counts[-1]<counts[0]*.35,(name,counts)
        assert lib.save_loaded_asset(mesh,False)
        meshes[name]=mesh
        u.log('FOREST_BUILT '+name+' '+str(counts))
    return meshes

def canopy_variant(key,x,y):
    # Stable across editor reloads and independent of actor enumeration order.
    seed=(round(x)*73856093 ^ round(y)*19349663)&0xffffffff
    rng=Random(seed)
    if key=='WhiteoutRelay':return rng.choice(('SnowFir','SnowFir','SnowSpruce'))
    if key=='OsmicRally':return rng.choice(('ScotsPine','ScotsPine','Pine','BlackSpruce','HighFir'))
    return rng.choice(('HighFir','Pine','Pine','BlackSpruce','ScotsPine'))

def understory(actors,assets):
    # Regrow only the gravel-course forest floor. The other districts retain
    # dry grasses, snow and rock fields. Keep the understorey off the route.
    surfaces=read_surfaces(actors)
    grass=lib.load_asset(root+'/SM_Grass')
    brush=lib.load_asset(art+'SM_Field_Brush')
    data=json.loads((project/'Saved/DistrictExpansion/layouts.json').read_text())['OsmicRally']
    pts=[(x*100,y*100) for x,y in data['nodes']]
    def clear(x,y):
        for a,b in data['edges']:
            ox,oy=pts[a]
            dx,dy=pts[b][0]-ox,pts[b][1]-oy
            t=max(0,min(1,((x-ox)*dx+(y-oy)*dy)/max(1.,dx*dx+dy*dy)))
            if (x-ox-dx*t)**2+(y-oy-dy*t)**2<1720**2:return False
        return True
    counts=Counter()
    old=kit.TAG
    kit.TAG='CircuitUnderstory17'
    try:
        for tree in actors:
            if not tree.actor_has_tag('CircuitScenery16'):continue
            c=tree.static_mesh_component
            if c.static_mesh.get_name().removeprefix('SM_') not in forms:continue
            anchor=tree.get_actor_location()
            rng=Random((round(anchor.x)*277)^round(anchor.y))
            if rng.random()<.34:continue
            for k in range(rng.choice((1,2,3))):
                a=rng.random()*tau
                d=rng.uniform(120,578)
                x,y=anchor.x+cos(a)*d,anchor.y+sin(a)*d
                if not clear(x,y):continue
                z=surface_z(x,y,surfaces)
                if z is None or z< -1490:continue
                q=rng.random()
                if q<.19:
                    mesh=assets['BlackSpruce']
                    size,reach,sink=rng.uniform(.22,.49),21100,9.
                elif q<.57:
                    mesh=brush
                    size,reach,sink=rng.uniform(.48,1.07),14300,17.
                else:
                    mesh=grass
                    size,reach,sink=rng.uniform(.87,1.64),9300,7.
                counts[mesh.get_name()]+=1
                kit.place(mesh,'Forest floor',u.Vector(x,y,z-sink),u.Rotator(yaw=rng.random()*360),
                          u.Vector(size,size,size),reach,mesh!=grass)
    finally:
        kit.TAG=old
    return dict(counts)

def install():
    assets=bake()
    rows={}
    low={}
    for key in vintage:
        assert kit.LEVELS.load_level(kit.MAPS+key)
        for a in kit.ACTORS.get_all_level_actors():
            if a.actor_has_tag('CircuitUnderstory17'):kit.ACTORS.destroy_actor(a)
        scene=kit.ACTORS.get_all_level_actors()
        counts=Counter()
        for a in scene:
            if not a.actor_has_tag('CircuitScenery16'):continue
            c=a.static_mesh_component
            if c.static_mesh.get_name().removeprefix('SM_') not in forms:continue
            p=a.get_actor_location()
            selected=canopy_variant(key,p.x,p.y)
            a.modify()
            c.modify()
            c.set_static_mesh(assets[selected])
            c.set_material(0,assets[selected].get_material(0))
            counts[selected]+=1
        assert sum(counts.values())>275
        if key=='OsmicRally':low=understory(scene,assets)
        assert kit.LEVELS.save_current_level()
        rows[key]=dict(counts)
    for key,counts in rows.items():
        assert kit.LEVELS.load_level(kit.MAPS+key)
        check=Counter()
        ground=Counter()
        for a in kit.ACTORS.get_all_level_actors():
            if a.actor_has_tag('CircuitUnderstory17'):
                comp=a.static_mesh_component
                assert comp.get_editor_property('body_instance').get_editor_property('collision_enabled')==u.CollisionEnabled.NO_COLLISION
                ground[comp.static_mesh.get_name()]+=1
            if not a.actor_has_tag('CircuitScenery16'):continue
            c=a.static_mesh_component
            name=c.static_mesh.get_name().removeprefix('SM_')
            if name not in forms:continue
            assert c.get_editor_property('body_instance').get_editor_property('collision_enabled')==u.CollisionEnabled.NO_COLLISION
            assert c.get_material(0).get_name()=='M_Conifer' and c.static_mesh.get_num_lods()==4
            check[name]+=1
        assert check==counts,(check,counts)
        assert ground==(low if key=='OsmicRally' else {})
    result={'placements':rows,'OsmicUnderstory':low,'triangles':{k:[m.get_num_triangles(i) for i in range(4)] for k,m in assets.items()}}
    (project/'Saved/PC017-conifers.json').write_text(json.dumps(result,indent=2))
    u.log('CANOPIES_VERIFIED '+str(sum(sum(v.values()) for v in rows.values())))

if __name__=='__main__':
    install()
