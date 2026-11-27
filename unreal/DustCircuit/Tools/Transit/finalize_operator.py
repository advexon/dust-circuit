import unreal as u
lib=u.EditorAssetLibrary
folder="/Game/DustCircuit/Transit/"
mesh=lib.load_asset(folder+"SK_Operator")
materials=mesh.get_editor_property("materials")
for i,slot in enumerate(materials):
    name=str(slot.get_editor_property("imported_material_slot_name"))
    m=slot.get_editor_property("material_interface")
    wanted=lib.load_asset(folder+"M_CV_"+name)
    u.log("TRANSIT_SURFACE "+name+" native="+str(m)+" wanted="+str(wanted))
    if wanted:
        if not wanted.get_editor_property("used_with_skeletal_mesh"):
            wanted.set_editor_property("used_with_skeletal_mesh",True)
            u.MaterialEditingLibrary.recompile_material(wanted);lib.save_loaded_asset(wanted,False)
        slot.set_editor_property("material_interface",wanted)
        materials[i]=slot
mesh.set_editor_property("materials",materials)
assert lib.save_loaded_asset(mesh,False)
assert all(x.get_editor_property("material_interface") for x in mesh.get_editor_property("materials"))
for p in lib.list_assets(folder,False):
    if "/A_Fleet" in str(p):
        clip=lib.load_asset(p);u.log("TRANSIT_VERIFY_FLEET "+str(clip.get_name())+" "+str(clip.get_editor_property("skeleton")))
