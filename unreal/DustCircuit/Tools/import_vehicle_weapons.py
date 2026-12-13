"""Run in the UE Python commandlet after prepare_vehicle_weapons.py."""
import json
import runpy
from pathlib import Path
import unreal as u

project = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())).resolve()
source = project/"Saved/Authoring/armory"
folder = "/Game/DustCircuit/Armory"
assets = u.EditorAssetLibrary
tools = u.AssetToolsHelpers.get_asset_tools()
edit = u.MaterialEditingLibrary
assets.make_directory(folder)


def texture(name):
    task = u.AssetImportTask()
    task.filename = str(source / (name+".png"))
    task.destination_path = folder
    task.destination_name = name
    task.replace_existing = True
    task.automated = True
    tools.import_asset_tasks([task])
    result = assets.load_asset(folder+"/"+name)
    result.set_editor_property("srgb", True)
    result.set_editor_property("compression_settings", u.TextureCompressionSettings.TC_EDITOR_ICON)
    result.set_editor_property("mip_gen_settings", u.TextureMipGenSettings.TMGS_NO_MIPMAPS)
    result.set_editor_property("filter", u.TextureFilter.TF_NEAREST)
    assets.save_loaded_asset(result,False)
    return result


paint, glow = texture("T_ArmoryPaint"), texture("T_ArmoryGlow")
name = "M_ArmoryFinish"
mat = assets.load_asset(folder+"/"+name) if assets.does_asset_exist(folder+"/"+name) else tools.create_asset(name,folder,u.Material,u.MaterialFactoryNew())
# The running default objects retain the existing material, including its
# motion graph. Reuse those nodes and update only the four surface channels.
existing=edit.get_material_property_input_node(mat,u.MaterialProperty.MP_BASE_COLOR)


def node(cls,x,y):
    return edit.create_material_expression(mat,cls,x,y)


def prop(expr,channel,slot):
    assert edit.connect_material_property(expr,channel,slot)


# The palette occupies UV0. The second UV channel tiles microdetail in centimetres.
surface=runpy.run_path(str(project/"Tools/Production/import_finish.py"))["worked_metal"]
finish=runpy.run_path(str(project/"Tools/Production/finish_palette.py"))
cladding=runpy.run_path(str(project/"Tools/Production/roof_shells.py"))["cladding"]
def inputs(expr):
    return edit.get_inputs_for_material_expression(mat,expr)

if isinstance(existing,u.MaterialExpressionCustom):
    old=inputs(existing)
    paint_sample=old[0]
    detail=old[-1]
    prior=edit.get_material_property_input_node(mat,u.MaterialProperty.MP_EMISSIVE_COLOR)
    if isinstance(prior,u.MaterialExpressionCustom):
        glow_sample=inputs(prior)[1]
        vertex,uv2=old[1:3]
    else:
        glow_sample=prior
        vertex=inputs(edit.get_material_property_input_node(mat,u.MaterialProperty.MP_ROUGHNESS))[0]
        uv2=node(u.MaterialExpressionTextureCoordinate,-950,-98)
else:
    paint_sample=existing or node(u.MaterialExpressionTextureSample,-950,-670)
    glow_sample=edit.get_material_property_input_node(mat,u.MaterialProperty.MP_EMISSIVE_COLOR) or node(u.MaterialExpressionTextureSample,-950,-470)
    vertex=edit.get_material_property_input_node(mat,u.MaterialProperty.MP_ROUGHNESS) or node(u.MaterialExpressionVertexColor,-950,50)
    detail=node(u.MaterialExpressionTextureSample,-950,-270)
    uv1=node(u.MaterialExpressionTextureCoordinate,-1200,-270)
    uv1.coordinate_index=1
    assert edit.connect_material_expressions(uv1,"",detail,"")
    uv2=node(u.MaterialExpressionTextureCoordinate,-950,-98)
paint_sample.texture=paint
glow_sample.texture=glow
detail.texture=surface
detail.sampler_type=u.MaterialSamplerType.SAMPLERTYPE_MASKS
uv2.coordinate_index=2


def surface_layer(label,code,kind,bindings,y,slot):
    expr=edit.get_material_property_input_node(mat,slot)
    if not isinstance(expr,u.MaterialExpressionCustom):
        expr=node(u.MaterialExpressionCustom,-270,y)
    expr.modify()
    expr.set_editor_property("description",label)
    expr.set_editor_property("output_type",kind)
    inputs=[]
    for key,_,_ in bindings:
        item=u.CustomInput()
        item.set_editor_property("input_name",key)
        inputs.append(item)
    expr.set_editor_property("inputs",inputs)
    expr.set_editor_property("code",code)
    for key,source,channel in bindings:
        assert edit.connect_material_expressions(source,channel,expr,key)
    prop(expr,"",slot)


packed=[("Surface",uv2,""),("Finish",detail,"RGB")]
surface_layer("Anodized casing and enamel",finish["enamel_code"],u.CustomMaterialOutputType.CMOT_FLOAT3,
              [("Ink",paint_sample,"RGB"),("Paint",vertex,"")]+packed,-640,u.MaterialProperty.MP_BASE_COLOR)
surface_layer("Surface polish and oxidation",finish["rough_code"],u.CustomMaterialOutputType.CMOT_FLOAT1,
              packed,-420,u.MaterialProperty.MP_ROUGHNESS)
surface_layer("Exposed alloy",finish["metal_code"],u.CustomMaterialOutputType.CMOT_FLOAT1,
              packed,-230,u.MaterialProperty.MP_METALLIC)
surface_layer("Amber inset",finish["glow_code"],u.CustomMaterialOutputType.CMOT_FLOAT3,
              [("Surface",uv2,""),("Glow",glow_sample,"RGB")],-58,u.MaterialProperty.MP_EMISSIVE_COLOR)


def bind_motion():
    time=node(u.MaterialExpressionTime,-640,200)
    pulse=node(u.MaterialExpressionCustom,-270,350)
    pulse.set_editor_property("description","Slide recoil on the moving weapon assembly")
    pulse.set_editor_property("output_type",u.CustomMaterialOutputType.CMOT_FLOAT3)
    fields=("Clock","FiredAt","Stroke","Mobile")
    inputs=[]
    for key in fields:
        value=u.CustomInput()
        value.set_editor_property("input_name",key)
        inputs.append(value)
    pulse.set_editor_property("inputs",inputs)
    pulse.set_editor_property("code","float t=max(0.0,Clock-FiredAt); float travel=saturate(t/0.018)*pow(saturate(1.0-t/0.16),2.0); return float3(-Stroke*Mobile*travel,0,0);")
    for idx,param in enumerate(("FiredAt","Stroke")):
        data=node(u.MaterialExpressionScalarParameter,-660,285+idx*120)
        data.set_editor_property("parameter_name",param)
        data.set_editor_property("use_custom_primitive_data",True)
        data.set_editor_property("primitive_data_index",idx)
        assert edit.connect_material_expressions(data,"",pulse,param)
    assert edit.connect_material_expressions(time,"",pulse,"Clock")
    assert edit.connect_material_expressions(vertex,"A",pulse,"Mobile")
    direction=node(u.MaterialExpressionTransform,0,320)
    direction.set_editor_property("transform_source_type",u.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_LOCAL)
    direction.set_editor_property("transform_type",u.MaterialVectorCoordTransform.TRANSFORM_WORLD)
    assert edit.connect_material_expressions(pulse,"",direction,"")
    world=u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
    u.SystemLibrary.execute_console_command(world,"Circuit.BindWeaponRecoil")


if not existing:
    bind_motion()
edit.recompile_material(mat)
assert assets.save_loaded_asset(mat,False)

for name in ("SM_Standard","SM_Repeater","SM_Scatter","SM_Launcher"):
    data=json.loads((source/(name+".json")).read_text())
    pts,idx,uv,detail_uv,paintdata,coatings=[],[],[],[],[],[]
    def append_triangle(tri,tint,rough,metal,mobile):
        offset=len(pts)
        pts.extend(tri)
        idx.append((offset,offset+1,offset+2))
        edge=[tri[1][k]-tri[0][k] for k in range(3)]
        side=[tri[2][k]-tri[0][k] for k in range(3)]
        crossing=[edge[(k+1)%3]*side[(k+2)%3]-edge[(k+2)%3]*side[(k+1)%3] for k in range(3)]
        normal_axis=max(range(3),key=lambda k:abs(crossing[k]))
        axes=[k for k in range(3) if k!=normal_axis]
        detail_uv.extend([(p[axes[0]]/36.,p[axes[1]]/36.) for p in tri])
        coatings.extend([(rough,metal)]*3)
        paintdata.extend([(*tint,float(mobile))]*3)
    for row,coords in zip(data["faces"],data["uv"],strict=True):
        tri,col,mobile=row
        rgb=bytes.fromhex(col)
        bare=max(rgb)-min(rgb)<28 and max(rgb)>75
        uv.extend(coords)
        append_triangle(tri,(0.,0.,0.),.35 if bare else .47,.79 if bare else .36,mobile)
    for tri,(tint,rough,metal),mobile in cladding(name):
        uv.extend([(.99,.99)]*3)
        append_triangle(tri,tint,rough,metal+1.,mobile)
    buf=u.GeometryScriptSimpleMeshBuffers()
    buf.vertices=pts;buf.triangles=idx;buf.uv0=uv;buf.uv1=detail_uv;buf.uv2=coatings;buf.vertex_colors=paintdata
    dyn=u.DynamicMesh()
    dyn.append_buffers_to_mesh(buf)
    path=folder+"/"+name
    if assets.does_asset_exist(path):
        mesh=assets.load_asset(path)
        settings=u.GeometryScriptCopyMeshToAssetOptions()
        settings.enable_recompute_normals=True
        settings.enable_recompute_tangents=True
        _,result=u.GeometryScript_AssetUtils.copy_mesh_to_static_mesh(dyn,mesh,settings,u.GeometryScriptMeshWriteLOD())
    else:
        options=u.GeometryScriptCreateNewStaticMeshAssetOptions()
        options.enable_recompute_normals=True
        options.enable_recompute_tangents=True
        options.enable_collision=False
        mesh,result=u.GeometryScript_NewAssetUtils.create_new_static_mesh_asset_from_mesh(dyn,path,options)
    assert result==u.GeometryScriptOutcomePins.SUCCESS and mesh, name
    mesh.set_material(0,mat)
    sockets={"Muzzle": data["muzzle"]}
    if name=="SM_Launcher":
        x,y,z=data["muzzle"]
        sockets["MuzzleB"]=(x,-y,z)
    for key,position in sockets.items():
        socket=mesh.find_socket(key)
        if not socket:
            socket=u.StaticMeshSocket(outer=mesh)
            socket.set_editor_property("socket_name",key)
            mesh.add_socket(socket)
        socket.set_editor_property("relative_location",u.Vector(*position))
        assert mesh.find_socket(key)
    assert assets.save_loaded_asset(mesh,False)
    assert mesh.get_num_triangles(0) >= len(idx)*.98 and mesh.get_num_sections(0)==1
    u.log(f"ARMORY_READY {name}: {len(idx)} triangles, muzzle {data['muzzle']}")
