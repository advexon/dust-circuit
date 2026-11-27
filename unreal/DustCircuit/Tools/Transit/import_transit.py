"""Import Cinder Valley coach and adult operator using Unreal 5.5 editor asset APIs."""
import unreal as u
import json,gzip,re
from pathlib import Path
src=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/"Saved/Authoring/transit"
folder="/Game/DustCircuit/Transit"
lib=u.EditorAssetLibrary
tools=u.AssetToolsHelpers.get_asset_tools()
edit=u.MaterialEditingLibrary
sme=u.get_editor_subsystem(u.StaticMeshEditorSubsystem) or u.get_default_object(u.StaticMeshEditorSubsystem)
world=u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
u.SystemLibrary.execute_console_command(world,"Interchange.FeatureFlags.Import.FBX 0")
lib.make_directory(folder)
coach=json.loads((src/"coach.json").read_text());operator=json.loads((src/"operator.json").read_text())
def safe(s):return re.sub("[^A-Za-z0-9_]","_",s)
def ingest(path,name,options=None):
    t=u.AssetImportTask();t.filename=str(path);t.destination_path=folder;t.destination_name=name;t.replace_existing=True;t.automated=True;t.save=True
    if options:t.options=options
    tools.import_asset_tasks([t])
    asset=lib.load_asset(folder+"/"+name)
    if not asset:raise RuntimeError(f"Import failed {name}: {t.imported_object_paths}")
    return asset
textures={}
def texture(name,kind):
    if name in textures:return textures[name]
    key="T_CV_"+safe(name)
    path=next(iter(src.glob(name+".*")))
    tex=lib.load_asset(folder+"/"+key) if lib.does_asset_exist(folder+"/"+key) else ingest(path,key)
    if kind=="normal":
        tex.set_editor_property("compression_settings",u.TextureCompressionSettings.TC_NORMALMAP)
        tex.set_editor_property("flip_green_channel",True)
    if kind in ("normal","orm"):tex.set_editor_property("srgb",False)
    tex.set_editor_property("max_texture_size",2048);tex.set_editor_property("never_stream",False)
    lib.save_loaded_asset(tex,False);textures[name]=tex;return tex
materials={}
def make(n,s):
    key="M_CV_"+safe(n);path=folder+"/"+key
    m=lib.load_asset(path) if lib.does_asset_exist(path) else tools.create_asset(key,folder,u.Material,u.MaterialFactoryNew())
    edit.delete_all_material_expressions(m)
    def node(cls,x,y):return edit.create_material_expression(m,cls,x,y)
    def attach(v,chan,p):assert edit.connect_material_property(v,chan,p)
    def connect(v,c,t,p):assert edit.connect_material_expressions(v,c,t,p)
    def scalar(num,y):
        v=node(u.MaterialExpressionConstant,-220,y);v.r=num;return v
    def sample(k,y):
        t=node(u.MaterialExpressionTextureSample,-500,y);t.texture=texture(s[k],k)
        if k=="normal":t.sampler_type=u.MaterialSamplerType.SAMPLERTYPE_NORMAL
        if k=="orm":t.sampler_type=u.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR
        return t
    color=node(u.MaterialExpressionConstant3Vector,-510,-320);color.constant=u.LinearColor(*s["color"],1.)
    base=None
    if s.get("base"):
        base=sample("base",-140)
        v=node(u.MaterialExpressionMultiply,-250,-170);connect(base,"RGB",v,"A");connect(color,"",v,"B")
        # Coach color is already baked into the atlas.
        if n=="CoachPaint":color.constant=u.LinearColor(1.,1.,1.,1.)
        attach(v,"",u.MaterialProperty.MP_BASE_COLOR)
    else:attach(color,"",u.MaterialProperty.MP_BASE_COLOR)
    if s.get("normal"):attach(sample("normal",110),"RGB",u.MaterialProperty.MP_NORMAL)
    if s.get("orm"):
        orm=sample("orm",350);attach(orm,"G",u.MaterialProperty.MP_ROUGHNESS);attach(orm,"B",u.MaterialProperty.MP_METALLIC)
    else:
        attach(scalar(s["rough"],380),"",u.MaterialProperty.MP_ROUGHNESS);attach(scalar(s["metal"],500),"",u.MaterialProperty.MP_METALLIC)
    if s.get("mask"):
        m.set_editor_property("blend_mode",u.BlendMode.BLEND_MASKED);m.set_editor_property("two_sided",True);attach(base,"A",u.MaterialProperty.MP_OPACITY_MASK)
    elif s.get("alpha",1)<1:
        m.set_editor_property("blend_mode",u.BlendMode.BLEND_TRANSLUCENT);m.set_editor_property("two_sided",True);attach(scalar(s["alpha"],620),"",u.MaterialProperty.MP_OPACITY)
    if s.get("em",0)>0:
        emit=node(u.MaterialExpressionMultiply,-220,710);connect(color,"",emit,"A");connect(scalar(s["em"],780),"",emit,"B");attach(emit,"",u.MaterialProperty.MP_EMISSIVE_COLOR)
    edit.recompile_material(m);lib.save_loaded_asset(m,False);return m
operator_only=__import__("os").environ.get("DUST_TRANSIT_OPERATOR_ONLY")=="1"
for n,props in {**coach['materials'],**operator['materials']}.items():
    existing=folder+"/M_CV_"+safe(n)
    materials[n]=lib.load_asset(existing) if lib.does_asset_exist(existing) else make(n,props)
    for kind in ("base","normal","orm"):
        if props.get(kind):texture(props[kind],kind)
    assert materials[n],n
poly={}
for n,inf in coach["meshes"].items():
    if operator_only:
        mesh=lib.load_asset(folder+"/SM_Coach"+n);assert mesh,n
        poly[n]=[mesh.get_num_triangles(i) for i in range(mesh.get_num_lods())];continue
    with gzip.open(src/(n+".json.gz"),"rt",encoding="utf8") as f:sections=json.load(f)
    dyn=u.DynamicMesh()
    for i,(mat,sec) in enumerate(sections.items()):
        b=u.GeometryScriptSimpleMeshBuffers()
        b.vertices=sec["pos"];b.normals=sec["normal"];b.uv0=sec["uv"];b.triangles=sec["tri"]
        dyn.append_buffers_to_mesh(b,material_id=i)
    path=folder+"/SM_Coach"+n
    if lib.does_asset_exist(path):
        mesh=lib.load_asset(path);_,rc=u.GeometryScript_AssetUtils.copy_mesh_to_static_mesh(dyn,mesh,u.GeometryScriptCopyMeshToAssetOptions(),u.GeometryScriptMeshWriteLOD())
    else:
        opt=u.GeometryScriptCreateNewStaticMeshAssetOptions();opt.enable_recompute_tangents=True;opt.enable_collision=False
        mesh,rc=u.GeometryScript_NewAssetUtils.create_new_static_mesh_asset_from_mesh(dyn,path,opt)
    assert rc==u.GeometryScriptOutcomePins.SUCCESS and mesh,n
    slots=[u.StaticMaterial(material_interface=materials[m],material_slot_name=m) for m in sections]
    mesh.set_editor_property("static_materials",slots)
    if inf["triangles"]>1000 and mesh.get_num_lods()==1:
        stages=[u.StaticMeshReductionSettings(percent_triangles=v,screen_size=s) for s,v in [(1.,1.),(.25,.62),(.080,.31)]]
        sme.set_lods(mesh,u.StaticMeshReductionOptions(auto_compute_lod_screen_size=False,reduction_settings=stages))
    assert lib.save_loaded_asset(mesh,False)
    poly[n]=[mesh.get_num_triangles(i) for i in range(mesh.get_num_lods())]
prior_meta=src/"imported.json"
clips=json.loads(prior_meta.read_text()).get("sourceClips",[]) if prior_meta.is_file() else []
if __import__("os").environ.get("DUST_TRANSIT_MESHES_ONLY")!="1":
    skui=u.FbxImportUI();skui.automated_import_should_detect_type=False;skui.mesh_type_to_import=u.FBXImportType.FBXIT_SKELETAL_MESH
    skui.import_as_skeletal=True;skui.import_mesh=True;skui.import_materials=False;skui.import_textures=False;skui.import_animations=False
    skui.create_physics_asset=False

    sk=ingest(src/"SK_Operator.fbx","SK_Operator",skui);skel=sk.get_editor_property("skeleton")
    assert skel, "FBX importer produced no skeleton for the clothed operator"
    u.log("TRANSIT_SKELETON "+skel.get_path_name())
    assert lib.save_loaded_asset(skel,False),skel.get_path_name()
    skinmats=sk.get_editor_property("materials")
    for i,slot in enumerate(skinmats):
        name=str(slot.get_editor_property("imported_material_slot_name"))
        if name not in materials:raise RuntimeError("Unknown skeletal slot "+name)
        slot.set_editor_property("material_interface",materials[name])
        skinmats[i]=slot
    sk.set_editor_property("materials",skinmats);lib.save_loaded_asset(sk,False)
    assert lib.save_loaded_asset(skel,False)
    assert lib.save_loaded_asset(sk,False)
metadata=dict(meshes=poly,materials=list(materials),textures={k:[t.blueprint_get_size_x(),t.blueprint_get_size_y()] for k,t in textures.items()},operatorTriangles=operator["triangles"],operatorBones=operator["bones"],sourceClips=clips)
(src/"imported.json").write_text(json.dumps(metadata,indent=2));u.log("TRANSIT_ASSET_IMPORT_COMPLETE")
