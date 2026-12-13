"""Three hand-authored distance meshes per habitat. Plants are in centimetres."""
from math import sin, cos, tau, sqrt
from random import Random
from pathlib import Path
import sys
import unreal as u

project=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())).resolve()
sys.path[:0]=[str(project/'Tools/Production'),str(project/'Tools/DepotArt')]
import industrial_detail as kit
from author_world_finish import Graph,art,prop,st,lib
from verge_kit import bake_mesh

root=art+'Verge'
habitats=('Green','Dry','Frost','Heath')


def material():
    task=u.AssetImportTask()
    task.filename=str(project.parents[1]/'assets/forest/T_MeadowTufts.png')
    task.destination_path=root
    task.destination_name='T_MeadowTufts'
    task.automated=True
    task.replace_existing=True
    u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    leaf=root+'/T_MeadowTufts'
    atlas=lib.load_asset(leaf)
    assert atlas and atlas.blueprint_get_size_x()==2048
    atlas.set_editor_property('srgb',True)
    atlas.set_editor_property('compression_settings',u.TextureCompressionSettings.TC_BC7)
    atlas.set_editor_property('lod_group',u.TextureGroup.TEXTUREGROUP_WORLD)
    atlas.set_editor_property('never_stream',True)
    atlas.set_editor_property('do_scale_mips_for_alpha_coverage',True)
    atlas.set_editor_property('alpha_coverage_thresholds',u.Vector4(0,0,0,.32))
    assert lib.save_loaded_asset(atlas,False)
    g=Graph(root+'/M_Meadow')
    g.mat.set_editor_property('blend_mode',u.BlendMode.BLEND_MASKED)
    g.mat.set_editor_property('two_sided',True)
    g.mat.set_editor_property('opacity_mask_clip_value',.32)
    g.mat.set_editor_property('shading_model',u.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE)
    g.mat.set_editor_property('tangent_space_normal',False)
    vertex=g.node(u.MaterialExpressionVertexColor,-1100,80)
    plants=g.tex(leaf,st.SAMPLERTYPE_COLOR,-255)
    side=g.node(u.MaterialExpressionTwoSidedSign,-1100,350)
    # Angle normals upward to keep a folded clump from showing hard facets.
    g.put(g.custom("return Side*float3(.03,.09,.995);",[('Side',side,'')],3,-310,620),prop.MP_NORMAL)
    light=g.custom("""
float drift=.5+.5*sin(dot(P.xy,float2(.0028,.0016))+.55*sin(P.y*.0106));
return Leaf*Tint*lerp(float3(.85,.92,.89),float3(1.31,1.19,1.08),drift);
""",[('P',g.pos,''),('Leaf',plants,'RGB'),('Tint',vertex,'')],3,-480,-286)
    g.put(light,prop.MP_BASE_COLOR)
    g.put(plants,prop.MP_OPACITY_MASK,'A')
    g.put(g.custom("return A*float3(.37,.4,.3);",[('A',light,'')],3,-310,156),prop.MP_SUBSURFACE_COLOR)
    g.put(g.custom("return .9-.13*F;",[('F',vertex,'A')],1,-310,318),prop.MP_ROUGHNESS)
    g.put(g.custom("return .09+.06*F;",[('F',vertex,'A')],1,-310,485),prop.MP_SPECULAR)
    g.finish()
    return g.mat


def geometry(row,lod):
    """Seeded golden-angle tufts with independently bent and crossed blades."""
    m=kit.Batch()
    rng=Random(91039+row*591)
    count=(66,51,39,50)[row]
    # R2 distribution across a soft-edged disc. Dropping each second or
    # fourth card leaves similar coverage after enlarging the survivors.
    for i in range(count):
        a=i*2.399963+row+rng.uniform(-.21,.21)
        dist=198*sqrt((i+.3)/count)*rng.uniform(.91,1.1)
        x,y=cos(a)*dist,sin(a)*dist
        kind=rng.choices((0,1,2,3),(40,38,16,6 if row!=3 else 13))[0]
        angle=rng.random()*tau
        w=rng.uniform(33,56)*(1,.98,.78,.93)[row]
        h=rng.uniform(47,89)*(1,.87,.65,.94)[row]*(1.1-.35*(dist/211)**2)
        bend=h*rng.uniform(.12,.37)
        shine=rng.uniform(.68,1.13)
        tint=(shine*rng.uniform(.84,1.12),shine,shine*rng.uniform(.81,1.13))
        if lod==2 and i%3==2:continue
        sheets=(2,2 if i%2==0 else 1,1)[lod]
        for j in range(sheets):
            axis=angle+j*tau*.235
            ca,sa=cos(axis),sin(axis)
            sections=((-1,0),(0,1)) if lod==0 else ((-1,1),)
            tile=kind if j==0 else (kind+1)%2
            for lo,hi in sections:
                start=len(m.points)
                for edge,t in ((lo,0),(hi,0),(hi,1),(lo,1)):
                    # Keep the perimeter stable when thinning interior blades.
                    width=edge*w*(1.+(0.,.13,.61)[lod]*max(0.,min(1.,(175.-dist)/70.)))
                    lean=t*bend+(1-abs(edge))*w*.28
                    m.points.append((x+ca*width-sa*lean,y+sa*width+ca*lean,-11+t*(11+h)))
                    m.uv.append(((tile+.5+edge*.493)*.25,(row+.993-.986*t)*.25))
                    m.colors.append(tuple(min(1,c*(.58+.63*t)) for c in tint)+(float(t),))
                m.triangles.extend(((start,start+2,start+1),(start,start+3,start+2)))
    return m


def bake():
    library={}
    mat=material()
    sm=u.get_editor_subsystem(u.StaticMeshEditorSubsystem) or u.get_default_object(u.StaticMeshEditorSubsystem)
    for row,name in enumerate(habitats):
        base=geometry(row,0)
        mesh=bake_mesh(base,'Meadow'+name,mat)
        settings=[u.StaticMeshReductionSettings(percent_triangles=1.,screen_size=size)
                  for size in (1.,.21,.076)]
        assert sm.set_lods(mesh,u.StaticMeshReductionOptions(
            auto_compute_lod_screen_size=False,reduction_settings=settings))==3
        for i in (1,2):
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
        counts=[mesh.get_num_triangles(i) for i in range(3)]
        assert counts[0]>counts[1]>counts[2] and mesh.get_num_sections(0)==1
        assert lib.save_loaded_asset(mesh,False)
        library[name]=mesh
        u.log('MEADOW_READY '+name+' '+str(counts))
    return library
