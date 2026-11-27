import unreal as u
lib=u.EditorAssetLibrary
folder="/Game/DustCircuit/Transit/"
mesh=lib.load_asset(folder+"SK_Operator")
for m in mesh.get_editor_property("materials"):
    name=str(m.get_editor_property("imported_material_slot_name"))
    asset=m.get_editor_property("material_interface")
    assert asset is not None,name
    u.log("TRANSIT_VERIFIED_MATERIAL "+name+" "+asset.get_path_name()+" registered="+str(asset.get_editor_property("used_with_skeletal_mesh")))
bounds=mesh.get_bounds()
for n in ("Idle","IdleLook","Jump","Land","Operate","Run","Walk"):
    a=lib.load_asset(folder+"A_Fleet"+n)
    assert a.get_editor_property("skeleton")==mesh.get_editor_property("skeleton"),n
u.log("TRANSIT_FLEET_VERIFIED")
