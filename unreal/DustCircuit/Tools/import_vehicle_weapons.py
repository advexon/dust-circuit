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
existing_paint=edit.get_material_property_input_node(mat,u.MaterialProperty.MP_BASE_COLOR)
finished=isinstance(existing_paint,u.MaterialExpressionCustom) and existing_paint.get_editor_property("description")=="Anodized casing and enamel"


def node(cls,x,y):
    return edit.create_material_expression(mat,cls,x,y)


def prop(expr,channel,slot):
    assert edit.connect_material_property(expr,channel,slot)


# The palette occupies UV0. The second UV channel tiles microdetail in centimetres.
surface=runpy.run_path(str(project/"Tools/Production/import_finish.py"))["worked_metal"]
finish=runpy.run_path(str(project/"Tools/Production/finish_palette.py"))
enamel_code,rough_code,metal_code=(finish[k] for k in ("enamel_code","rough_code","metal_code"))
if finished:
    for slot,code in ((u.MaterialProperty.MP_BASE_COLOR,enamel_code),
                      (u.MaterialProperty.MP_ROUGHNESS,rough_code),
                      (u.MaterialProperty.MP_METALLIC,metal_code)):
        layer=edit.get_material_property_input_node(mat,slot)
        assert isinstance(layer,u.MaterialExpressionCustom),slot
        layer.set_editor_property("code",code)
else:
    paint_sample=existing_paint or node(u.MaterialExpressionTextureSample,-950,-670)
    paint_sample.texture=paint
    glow_sample=edit.get_material_property_input_node(mat,u.MaterialProperty.MP_EMISSIVE_COLOR) or node(u.MaterialExpressionTextureSample,-950,-470)
    glow_sample.texture=glow
    vertex=edit.get_material_property_input_node(mat,u.MaterialProperty.MP_ROUGHNESS) or node(u.MaterialExpressionVertexColor,-950,50)
    detail=node(u.MaterialExpressionTextureSample,-950,-270)
    detail.texture=surface
    detail.sampler_type=u.MaterialSamplerType.SAMPLERTYPE_MASKS
    uv1=node(u.MaterialExpressionTextureCoordinate,-1200,-270)
    uv1.coordinate_index=1
    assert edit.connect_material_expressions(uv1,"",detail,"")
    def surface_layer(label,code,kind,bindings,y,slot):
        expr=node(u.MaterialExpressionCustom,-270,y)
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
    surface_layer("Anodized casing and enamel", enamel_code,
        u.CustomMaterialOutputType.CMOT_FLOAT3,[("Ink",paint_sample,"RGB"),("Finish",detail,"RGB")],-600,u.MaterialProperty.MP_BASE_COLOR)
    surface_layer("Surface polish and oxidation", rough_code,
        u.CustomMaterialOutputType.CMOT_FLOAT1,[("Base",vertex,"R"),("Finish",detail,"RGB")],-350,u.MaterialProperty.MP_ROUGHNESS)
    surface_layer("Exposed alloy", metal_code,
        u.CustomMaterialOutputType.CMOT_FLOAT1,[("Base",vertex,"G"),("Finish",detail,"RGB")],-160,u.MaterialProperty.MP_METALLIC)
    prop(glow_sample,"RGB",u.MaterialProperty.MP_EMISSIVE_COLOR)
# Newly created materials also need the socket-synchronized slide used by the existing finish.
if not existing_paint:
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
edit.recompile_material(mat)
assert assets.save_loaded_asset(mat,False)

for name in ("SM_Standard","SM_Repeater","SM_Scatter","SM_Launcher"):
    data=json.loads((source/(name+".json")).read_text())
    pts,idx,uv,detail_uv,paintdata=[],[],[],[],[]
    for row,coords in zip(data["faces"],data["uv"],strict=True):
        tri,col,mobile=row
        offset=len(pts)
        pts.extend(tri)
        idx.append((offset,offset+1,offset+2))
        uv.extend(coords)
        edge=[tri[1][k]-tri[0][k] for k in range(3)]
        side=[tri[2][k]-tri[0][k] for k in range(3)]
        crossing=[edge[(k+1)%3]*side[(k+2)%3]-edge[(k+2)%3]*side[(k+1)%3] for k in range(3)]
        normal_axis=max(range(3),key=lambda k:abs(crossing[k]))
        axes=[k for k in range(3) if k!=normal_axis]
        detail_uv.extend([(p[axes[0]]/36.,p[axes[1]]/36.) for p in tri])
        rgb=bytes.fromhex(col)
        bare=max(rgb)-min(rgb)<28 and max(rgb)>75
        paintdata.extend([(.37 if bare else .54,.70 if bare else .23,0,mobile)]*3)
    buf=u.GeometryScriptSimpleMeshBuffers()
    buf.vertices=pts;buf.triangles=idx;buf.uv0=uv;buf.uv1=detail_uv;buf.vertex_colors=paintdata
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
    u.log(f"ARMORY_READY {name}: {len(idx)} triangles, muzzle {data['muzzle']}")
