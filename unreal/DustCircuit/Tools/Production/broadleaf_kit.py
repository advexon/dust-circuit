"""Forked thorn trees and light-barked aspen. All wood and sprays share a section."""
from math import sin, cos, tau, sqrt
from pathlib import Path
from random import Random
import sys
import unreal as u

project=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())).resolve()
sys.path[:0]=[str(project/'Tools/Production'),str(project/'Tools/DepotArt')]
import industrial_detail as kit
from author_world_finish import Graph,art,prop,st,lib
from verge_kit import bake_mesh

root=art+'Verge'
habitats=('Aspen','Acacia')


def material():
    task=u.AssetImportTask()
    task.filename=str(project.parents[1]/'assets/forest/T_Broadleaf.png')
    task.destination_path=root
    task.destination_name='T_Broadleaf'
    task.automated=True
    task.replace_existing=True
    u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    leaf=root+'/T_Broadleaf'
    atlas=lib.load_asset(leaf)
    assert atlas and atlas.blueprint_get_size_x()==2048
    atlas.set_editor_property('srgb',True)
    atlas.set_editor_property('compression_settings',u.TextureCompressionSettings.TC_BC7)
    atlas.set_editor_property('lod_group',u.TextureGroup.TEXTUREGROUP_WORLD)
    atlas.set_editor_property('never_stream',True)
    atlas.set_editor_property('do_scale_mips_for_alpha_coverage',True)
    atlas.set_editor_property('alpha_coverage_thresholds',u.Vector4(0,0,0,.33))
    assert lib.save_loaded_asset(atlas,False)
    g=Graph(root+'/M_Broadleaf')
    g.mat.set_editor_property('blend_mode',u.BlendMode.BLEND_MASKED)
    g.mat.set_editor_property('two_sided',True)
    g.mat.set_editor_property('opacity_mask_clip_value',.33)
    g.mat.set_editor_property('shading_model',u.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE)
    vertex=g.node(u.MaterialExpressionVertexColor,-1100,80)
    plants=g.tex(leaf,st.SAMPLERTYPE_COLOR,-255)
    bark=g.tex(art+'T_Field_Snag_C',st.SAMPLERTYPE_COLOR,370)
    uv=g.node(u.MaterialExpressionTextureCoordinate,-1480,238)
    is_leaf=g.custom("return step(0.,Coord.x);",[('Coord',uv,'')],1,-1090,630)
    light=g.custom("""
float drift=.5+.5*sin(dot(P.xy,float2(.0019,.0016))+.55*sin(P.y*.005));
float3 foliage=Leaf*Tint*lerp(float3(1.05,1.23,1.14),float3(1.69,1.44,1.11),drift);
float lum=dot(Wood,float3(.28,.58,.14));
float3 dry=float3(.161,.115,.077)*clamp(.23+lum*4.3,.2,1.72);
float3 pale=float3(.59,.544,.464)*clamp(.24+lum*4.1,.31,1.2);
return lerp(lerp(dry,pale,step(-3.,Coord.x))*Tint,foliage,F);
""",[('P',g.pos,''),('Leaf',plants,'RGB'),('Wood',bark,'RGB'),('Tint',vertex,''),
     ('F',is_leaf,''),('Coord',uv,'')],3,-480,-286)
    g.put(light,prop.MP_BASE_COLOR)
    g.put(g.custom("return lerp(1.,A,F);",[('A',plants,'A'),('F',is_leaf,'')],1,-310,-48),prop.MP_OPACITY_MASK)
    g.put(g.custom("return A*F*float3(.49,.53,.36);",[('A',light,''),('F',is_leaf,'')],3,-310,156),prop.MP_SUBSURFACE_COLOR)
    g.put(g.custom("return .95-.18*F;",[('F',is_leaf,'')],1,-310,318),prop.MP_ROUGHNESS)
    g.put(g.custom("return .11+.07*F;",[('F',is_leaf,'')],1,-310,485),prop.MP_SPECULAR)
    g.put(g.custom("return F*min(A,.17)*float3(.17,.20,.14);",
        [('F',is_leaf,''),('A',light,'')],3,-285,748),prop.MP_EMISSIVE_COLOR)
    # Vertex alpha is zero on the woody skeleton. A coherent gust rolls
    # across the stand, with only the tips catching the smaller ripples.
    clock=g.node(u.MaterialExpressionTime,-1090,903)
    wind=g.custom("""
float breeze=sin(dot(P.xy,float2(.003,.0017))+T*1.93);
float flutter=sin(P.z*.053+P.x*.045+T*4.2);
return Weight*Weight*float3(3.1*breeze+.99*flutter,1.29*breeze,.91*flutter);
""",[('P',g.pos,''),('T',clock,''),('Weight',vertex,'A')],3,-309,936)
    wind.set_editor_property('description','Leaf tip displacement')
    world=u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
    u.SystemLibrary.execute_console_command(world,'Circuit.BindCanopyWind')
    g.finish()
    return g.mat


def add(a,b):
    return tuple(x+y for x,y in zip(a,b))


def radial(p,angle,length,z):
    return add(p,(cos(angle)*length,sin(angle)*length,z))


def cross(p,q):
    return p[1]*q[2]-p[2]*q[1],p[2]*q[0]-p[0]*q[2],p[0]*q[1]-p[1]*q[0]


def unit(v):
    n=sqrt(sum(x*x for x in v))
    return tuple(x/n for x in v)


def geometry(dry,lod):
    m=kit.Batch()
    rng=Random(9741 if dry else 64420)

    def face(corners):
        idx=len(m.points)
        for p,uv,color in corners:
            m.points.append(p)
            m.uv.append(uv)
            m.colors.append(color)
        m.triangles.extend(((idx,idx+2,idx+1),(idx,idx+3,idx+2)))

    def limb(p,q,r1,r2,sides,light):
        axis=unit(tuple(y-x for x,y in zip(p,q)))
        arm=unit(cross(axis,(0,1,0) if abs(axis[1])<.91 else (1,0,0)))
        perp=cross(axis,arm)
        def point(center,r,i,v):
            a=tau*i/sides
            d=r*(1+.092*sin(5*a))
            pos=add(center,tuple(d*(cos(a)*x+sin(a)*y) for x,y in zip(arm,perp)))
            l=min(1.,light*(.89+.09*sin(a*3)))
            return pos,((i/sides-2-2*dry),v),(l,l,l,0.)
        length=sqrt(sum((x-y)**2 for x,y in zip(p,q)))
        for i in range(sides):
            face((point(p,r1,i,0),point(p,r1,i+1,0),point(q,r2,i+1,length/179),point(q,r2,i,length/179)))

    def spray(base,a,rise,length,w,shade,tile):
        # Fold each spray down its midrib. The same tip and whole UV
        # island stay in place as individual folds are dropped in the distance.
        def pt(t,side):
            across=w*side
            depth=length*t
            sag=-abs(side)*w*.37
            point=radial(base,a,depth,t*rise+sag)
            pos=radial(point,a+tau/4,across,0.)
            uv=((tile+.50+.492*side)*.5,(dry+.992-.983*t)*.5)
            v=min(1.,shade*(.63+.57*t))
            return pos,uv,(v,v,v,t)
        for lo,hi in ((-1,0),(0,1)) if lod==0 else ((-1,1),):
            face((pt(0,lo),pt(0,hi),pt(1,hi),pt(1,lo)))

    def cluster(p,a,shade):
        for k in range(7):
            theta=a+k*2.39996+rng.uniform(-.26,.26)
            span=rng.uniform(83,149) if dry else rng.uniform(54,101)
            rise=rng.uniform(-22,72) if dry else rng.uniform(-47,115)
            width=rng.uniform(55,102) if dry else rng.uniform(42,79)
            if k==0:
                rise=69 if dry else 116
                span*=.56
            tone=shade*rng.uniform(.78,1.21)
            tile=int(rng.random()<.37)
            if k>=(7,6,4,2)[lod]:continue
            spray(p,theta,rise,span,width*(1.,1.06,1.19,1.46)[lod],tone,tile)

    def core(t):
        if dry:return (46*sin(t*3)-21*t,28*t*t+15*sin(5*t),288*t)
        return (11*sin(6*t)+31*t*t,13*sin(4*t)+26*t,875*t)

    n=(9,7,5,4)[lod]
    for k in range(-1,n):
        a,b=max(k/n,0.),(k+1)/n
        r=29 if dry else 19
        p=core(a) if k>=0 else (0.,0.,-96.)
        q=core(b)
        limb(p,q,r*(1.-.83*a)*1.09,r*(1.-.83*b),(12,9,6,4)[lod],.71+.29*a)

    count=11 if dry else 17
    for i in range(count):
        t=i/(count-1)
        axis=i*2.39996+rng.uniform(-.39,.39)
        p=core((.36 if dry else .26)+(.64 if dry else .74)*t)
        reach=(288-206*t**2 if dry else 142-74*t**3)*rng.uniform(.8,1.07)
        lift=rng.uniform(374,482)-p[2] if dry else rng.uniform(113,165)*(1-.69*t**4)
        mid=radial(p,axis+.28,reach*.48,lift*.54)
        end=radial(p,axis,reach,lift)
        r=(15-6*t if dry else 7-4*t)
        if lod<2:
            limb(p,mid,r,r*.68,(7,5)[lod],.73)
            limb(mid,end,r*.75,r*.18,(5,4)[lod],.84)
        else:
            limb(p,end,r,r*.22,4 if lod==2 else 3,.77)
        cluster(end,axis,.73+.25*t)
        for d in (-1,1):
            start=mid if lod<2 else radial(p,axis,reach*.48,lift*.54)
            angle=axis+d*rng.uniform(.61,1.47)
            fork=radial(start,angle,reach*rng.uniform(.38,.76),lift*rng.uniform(.24,.61))
            if lod<2:limb(start,fork,r*.54,r*.12,4,.71)
            cluster(fork,angle,.64+.26*t)
    cluster(core(1),1.38,.98)
    return m


def bake():
    library={}
    mat=material()
    sm=u.get_editor_subsystem(u.StaticMeshEditorSubsystem) or u.get_default_object(u.StaticMeshEditorSubsystem)
    for row,name in enumerate(habitats):
        base=geometry(row,0)
        mesh=bake_mesh(base,name,mat)
        settings=[u.StaticMeshReductionSettings(percent_triangles=1.,screen_size=size)
                  for size in (1.,.153,.074,.032)]
        assert sm.set_lods(mesh,u.StaticMeshReductionOptions(
            auto_compute_lod_screen_size=False,reduction_settings=settings))==4
        for i in (1,2,3):
            m=geometry(row,i)
            buf=u.GeometryScriptSimpleMeshBuffers()
            buf.vertices,buf.vertex_colors=m.points,m.colors
            buf.triangles,buf.uv0=m.triangles,m.uv
            dyn=u.DynamicMesh()
            dyn.append_buffers_to_mesh(buf)
            dest=u.GeometryScriptMeshWriteLOD()
            dest.set_editor_property('lod_index',i)
            _,status=u.GeometryScript_AssetUtils.copy_mesh_to_static_mesh(
                dyn,mesh,u.GeometryScriptCopyMeshToAssetOptions(),dest)
            assert status==u.GeometryScriptOutcomePins.SUCCESS
        counts=[mesh.get_num_triangles(i) for i in range(4)]
        assert counts[0]>counts[1]>counts[2]>counts[3] and mesh.get_num_sections(0)==1
        assert lib.save_loaded_asset(mesh,False)
        library[name]=mesh
        u.log('BROADLEAF_READY '+name+' '+str(counts))
    return library
