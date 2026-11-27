"""Import the publisher's WoodenCrate.obj and the staged 1K maps into the loot library."""
from pathlib import Path
import unreal as u

src=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/"Tools/LootArt/WoodenCrate"
art="/Game/DustCircuit/Loot"
tools=u.AssetToolsHelpers.get_asset_tools()
lib=u.EditorAssetLibrary
edit=u.MaterialEditingLibrary
mat=lib.load_asset(art+"/M_SupplyWood") if lib.does_asset_exist(art+"/M_SupplyWood") else tools.create_asset("M_SupplyWood",art,u.Material,u.MaterialFactoryNew())
for index,(kind,prop) in enumerate([("Color",u.MaterialProperty.MP_BASE_COLOR),("Normal",u.MaterialProperty.MP_NORMAL),("Roughness",u.MaterialProperty.MP_ROUGHNESS)]):
    name="T_SupplyWood"+kind
    if not lib.does_asset_exist(art+"/"+name):
        task=u.AssetImportTask()
        task.filename=str(src/(name+".png"))
        task.destination_path=art
        task.automated=task.save=True
        tools.import_asset_tasks([task])
    tex=lib.load_asset(art+"/"+name)
    if kind=="Normal":
        tex.set_editor_property("compression_settings",u.TextureCompressionSettings.TC_NORMALMAP)
    tex.set_editor_property("srgb",kind=="Color")
    lib.save_loaded_asset(tex,False)
    if not edit.get_material_property_input_node(mat,prop):
        n=edit.create_material_expression(mat,u.MaterialExpressionTextureSample,-320,index*220)
        n.texture=tex
        if kind=="Normal": n.sampler_type=u.MaterialSamplerType.SAMPLERTYPE_NORMAL
        if kind=="Roughness": n.sampler_type=u.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR
        assert edit.connect_material_property(n,"R" if kind=="Roughness" else "RGB",prop)
edit.recompile_material(mat)
lib.save_loaded_asset(mat,False)
path=art+"/SM_MysteryCrate"
if not lib.does_asset_exist(path):
    positions=[]; uvs=[]; normals=[]
    verts=[]; texcoords=[]; directions=[]; triangles=[]
    for line in (src/"WoodenCrate.obj").read_text().splitlines():
        fields=line.split()
        if not fields: continue
        if fields[0]=="v" or fields[0]=="vn":
            x,y,z=map(float,fields[1:4])
            if fields[0]=="v": positions.append((x*130,z*130,y*130))
            else: normals.append((x,z,y))
        elif fields[0]=="vt":
            x,y=map(float,fields[1:3]);uvs.append((x,1-y))
        elif fields[0]=="f":
            corners=[]
            for token in fields[1:]:
                pt,uv,n=(int(v)-1 for v in token.split("/"))
                corners.append(len(verts))
                verts.append(positions[pt]);texcoords.append(uvs[uv]);directions.append(normals[n])
            for j in range(1,len(corners)-1): triangles.append((corners[0],corners[j],corners[j+1]))
    buf=u.GeometryScriptSimpleMeshBuffers()
    buf.vertices=verts;buf.uv0=texcoords;buf.normals=directions;buf.triangles=triangles
    dyn=u.DynamicMesh();dyn.append_buffers_to_mesh(buf)
    opt=u.GeometryScriptCreateNewStaticMeshAssetOptions()
    opt.enable_recompute_normals=False;opt.enable_recompute_tangents=True;opt.enable_collision=False
    mesh,result=u.GeometryScript_NewAssetUtils.create_new_static_mesh_asset_from_mesh(dyn,path,opt)
    assert mesh,str(result)
    mesh.set_material(0,mat)
    assert lib.save_loaded_asset(mesh,False)
    u.log(f"MYSTERY CRATE imported {len(triangles)} triangles")

