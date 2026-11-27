"""Author one draw-call set of collision-free rally identification panels for each grid seat."""
from pathlib import Path
import unreal as u
project=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())).resolve()
folder="/Game/DustCircuit/Grid"
assets=u.EditorAssetLibrary
assets.make_directory(folder)
tools=u.AssetToolsHelpers.get_asset_tools()
job=u.AssetImportTask();job.filename=str(project.parents[1]/"assets/vehicle-art/grid-plates.png")
job.destination_path=folder;job.destination_name="T_CompetitionPlates"
job.automated=True;job.replace_existing=True
tools.import_asset_tasks([job])
tex=assets.load_asset(folder+"/T_CompetitionPlates")
tex.srgb=True;assets.save_loaded_asset(tex,False)
mat=assets.load_asset(folder+"/M_NumberEnamel") if assets.does_asset_exist(folder+"/M_NumberEnamel") else tools.create_asset("M_NumberEnamel",folder,u.Material,u.MaterialFactoryNew())
edit=u.MaterialEditingLibrary
if not edit.get_material_property_input_node(mat,u.MaterialProperty.MP_BASE_COLOR):
    mat.set_editor_property("two_sided",True)
    sample=edit.create_material_expression(mat,u.MaterialExpressionTextureSample,-180,-160);sample.texture=tex
    assert edit.connect_material_property(sample,"RGB",u.MaterialProperty.MP_BASE_COLOR)
    for y,val,slot in [(0,.56,u.MaterialProperty.MP_ROUGHNESS),(100,.22,u.MaterialProperty.MP_METALLIC)]:
        scalar=edit.create_material_expression(mat,u.MaterialExpressionConstant,-160,y);scalar.r=val
        assert edit.connect_material_property(scalar,"",slot)
    edit.recompile_material(mat);assert assets.save_loaded_asset(mat,False)
edge=[(.03,.13),(.08,.045),(.94,.045),(.975,.105),(.975,.865),(.93,.955),(.07,.955),(.03,.875)]
for index,num in enumerate((7,12,19,24,31,38,46,53,64,72)):
    positions=[];tris=[];uv=[]
    def plate(center,across,down):
        start=len(positions)
        for x,y in edge:
            positions.append(tuple(center[i]+(x-.5)*across[i]+(y-.5)*down[i] for i in range(3)))
            uv.append(((index%4+x)/4,(index//4+y)/4))
        tris.extend((start,start+k+1,start+k) for k in range(1,len(edge)-1))
    plate((-144.5,0,82),(0,59,0),(-5,0,-27))
    plate((-78,84.5,105),(58,0,0),(0,6,-26))
    plate((-78,-84.5,105),(-58,0,0),(0,-6,-26))
    b=u.GeometryScriptSimpleMeshBuffers();b.vertices=positions;b.triangles=tris;b.uv0=uv
    dyn=u.DynamicMesh();dyn.append_buffers_to_mesh(b)
    dest=folder+f"/SM_Plate{num:02d}"
    if assets.does_asset_exist(dest):
        mesh=assets.load_asset(dest)
        _,ok=u.GeometryScript_AssetUtils.copy_mesh_to_static_mesh(dyn,mesh,u.GeometryScriptCopyMeshToAssetOptions(),u.GeometryScriptMeshWriteLOD())
    else:
        opt=u.GeometryScriptCreateNewStaticMeshAssetOptions();opt.enable_recompute_normals=True;opt.enable_recompute_tangents=True;opt.enable_collision=False
        mesh,ok=u.GeometryScript_NewAssetUtils.create_new_static_mesh_asset_from_mesh(dyn,dest,opt)
    assert ok==u.GeometryScriptOutcomePins.SUCCESS
    mesh.set_material(0,mat);assert assets.save_loaded_asset(mesh,False)
    u.log("GRID_ID_READY "+dest)