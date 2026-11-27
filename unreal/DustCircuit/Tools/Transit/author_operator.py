"""Assemble, clothe, pose and export the original Cinder Valley adult operator. Blender 4.5 LTS.
blender -b -P author_operator.py -- <downloaded source directory> <export directory> <editable.blend>
"""
import bpy, bmesh, sys, json, re, math, os
from mathutils import Vector, Matrix
from pathlib import Path
src,out,blend=map(Path,sys.argv[sys.argv.index("--")+1:]);out.mkdir(parents=True,exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.gltf(filepath=str(src/"base_body_anim.glb"))
arm=next(o for o in bpy.context.scene.objects if o.type=="ARMATURE")
for n in ("clothing_shirt","clothing_jeans","clothing_boots","hair_short02"):
    before=set(bpy.data.objects)
    bpy.ops.import_scene.gltf(filepath=str(src/(n+".glb")))
    new=set(bpy.data.objects)-before
    for o in new:
        if o.type!="MESH":continue
        w=o.matrix_world.copy();o.parent=arm;o.matrix_world=w
        for mod in o.modifiers:
            if mod.type=="ARMATURE":mod.object=arm
    for o in new:
        if o.type=="ARMATURE":bpy.data.objects.remove(o,do_unlink=True)
objects=[o for o in bpy.context.scene.objects if o.type=="MESH"]
body=next(o for o in objects if o.name in ("Body","base"))
for o in objects:
    if o.data.shape_keys:
        o.shape_key_clear()
bm=bmesh.new();bm.from_mesh(body.data)
# Continuous sleeves, trousers and boots cover these parts in every pose.
hidden=[f for f in bm.faces if all((body.matrix_world@v.co).z<1.31 and abs((body.matrix_world@v.co).x)<.409 for v in f.verts)]
bmesh.ops.delete(bm,geom=hidden,context="FACES");bm.to_mesh(body.data);bm.free()
def safe(n):return re.sub("[^A-Za-z0-9_]","_",n)
meta={}
for o in objects:
    for m in o.data.materials:
        if m.name in meta:continue
        bs=next((n for n in m.node_tree.nodes if n.type=='BSDF_PRINCIPLED'),None)
        if not bs:continue
        base=bs.inputs["Base Color"];props=dict(color=list(base.default_value[:3]),rough=float(bs.inputs["Roughness"].default_value),metal=0,alpha=1,em=0)
        def image_at(sock):
            if not sock.links:return None
            node=sock.links[0].from_node
            if node.type=="NORMAL_MAP" and node.inputs["Color"].links:node=node.inputs["Color"].links[0].from_node
            return node.image if node.type=="TEX_IMAGE" else None
        for field,input_name in [("base","Base Color"),("normal","Normal"),("mask","Alpha")]:
            im=image_at(bs.inputs[input_name])
            if not im or not im.packed_file:continue
            b=im.packed_file.data;key=safe(im.name)
            (out/(key+(".png" if b[:4]==b"\x89PNG" else ".jpg"))).write_bytes(b);props[field]=key
        if m.name in ("Eyebrow","Eyelash","Hair_short02") and "base" in props:props["mask"]=props["base"]
        if m.name=="Cornea":props["alpha"]=.08;props["color"]=[.15,.16,.14];props["rough"]=.06
        meta[m.name]=props
anim=arm.animation_data
clips={}
for track in list(anim.nla_tracks):
    for s in track.strips:clips[track.name.lower()]=s.action
    anim.nla_tracks.remove(track)
for action in bpy.data.actions:
    for key in ("idle","walk","run","jump","land","idle_look"):
        if action.name.lower() in (key,key+"_armature") or action.name.lower().startswith(key+"."):clips.setdefault(key,action)
print("CLIPS",[(k,a.name) for k,a in clips.items()])
arm.name="OperatorRig";anim.action=None
for p in arm.pose.bones:p.matrix_basis=Matrix.Identity(4)
def pose_dir(name,direction):
    p=arm.pose.bones[name];M=arm.matrix_world@p.matrix;head=arm.matrix_world@p.head;tail=arm.matrix_world@p.tail
    rot=(tail-head).normalized().rotation_difference(Vector(direction).normalized()).to_matrix().to_4x4()
    p.matrix=arm.matrix_world.inverted()@Matrix.Translation(head)@rot@Matrix.Translation(-head)@M
    bpy.context.view_layer.update()
sit=bpy.data.actions.new("Operate");anim.action=sit
for suffix,sg in [("_l",1),("_r",-1)]:
    pose_dir("thigh"+suffix,(sg*.12,-1,.06));pose_dir("calf"+suffix,(sg*.02,-.32,-1.))
    pose_dir("foot"+suffix,(sg*.10,-1,-.16))
    pose_dir("upperarm"+suffix,(sg*.27,-.47,-.84));pose_dir("lowerarm"+suffix,(-sg*.22,-.91,.32));pose_dir("hand"+suffix,(0,-.77,.45))
for fr in (1,36,72):
    if fr>1:
        head=arm.pose.bones["head"];head.rotation_mode="XYZ";head.rotation_euler.y=math.radians(2 if fr==36 else 0)
    for p in arm.pose.bones:
        for key in ("location","rotation_quaternion" if p.rotation_mode=="QUATERNION" else "rotation_euler","scale"):p.keyframe_insert(key,frame=fr)
clips["operate"]=sit
scene=bpy.context.scene;scene.render.fps=24;scene.frame_start=1;scene.frame_end=72;scene.frame_set(1)
for a in clips.values():a.use_fake_user=True
bpy.ops.wm.save_as_mainfile(filepath=str(blend),compress=True)
def select(mesh=True):
    bpy.ops.object.select_all(action="DESELECT");arm.select_set(True);bpy.context.view_layer.objects.active=arm
    if mesh:
        for o in objects:o.select_set(True)
def export(path,bake,mesh):
    select(mesh)
    bpy.ops.export_scene.fbx(filepath=str(path),use_selection=True,object_types={"ARMATURE","MESH"} if mesh else {"ARMATURE"},
        add_leaf_bones=False,bake_anim=bake,bake_anim_use_all_actions=False,bake_anim_use_nla_strips=False,
        bake_anim_force_startend_keying=True,bake_anim_step=1,bake_anim_simplify_factor=.1,
        use_mesh_modifiers=False,apply_scale_options="FBX_SCALE_UNITS",mesh_smooth_type="FACE",path_mode="STRIP")
anim.action=None
for p in arm.pose.bones:p.matrix_basis=Matrix.Identity(4)
bpy.context.view_layer.update();export(out/"SK_Operator.fbx",False,True)
for key in ("idle","walk","run","operate","jump","land","idle_look"):
    if key not in clips:continue
    anim.action=clips[key]
    for p in arm.pose.bones:p.matrix_basis=Matrix.Identity(4)
    scene.frame_start=math.floor(clips[key].frame_range.x);scene.frame_end=math.ceil(clips[key].frame_range.y)
    scene.frame_set(scene.frame_start)
    export(out/("A_Operator"+key.title().replace("_","")+".fbx"),True,False)
(out/"operator.json").write_text(json.dumps({"materials":meta,"bones":len(arm.data.bones),"triangles":sum(sum(len(p.vertices)-2 for p in o.data.polygons) for o in objects),"clips":list(clips)},indent=2))
