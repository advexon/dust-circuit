"""Assemble the vehicle service depot from Poly Haven's measured modular architecture in Blender 4.5."""
import bpy
import json
import math
from mathutils import Matrix, Vector
from pathlib import Path
import sys

stage,output=map(lambda s:Path(s).resolve(),sys.argv[sys.argv.index("--")+1:])
source=stage/"source"; output.mkdir(exist_ok=True,parents=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
library=bpy.data.collections.new("Source modules"); bpy.context.scene.collection.children.link(library)
def import_set(name):
    before=set(bpy.data.objects)
    bpy.ops.import_scene.gltf(filepath=str(source/name/(name+".gltf")))
    new=set(bpy.data.objects)-before
    result={}
    for ob in new:
        if ob.type!="MESH":continue
        world=ob.matrix_world.copy()
        ob.parent=None;ob.matrix_world=world
        for coll in list(ob.users_collection):coll.objects.unlink(ob)
        library.objects.link(ob)
        result[ob.name]=ob
    return result
facade=import_set("modular_factory_facade")
poles=import_set("modular_electricity_poles")
boxes=import_set("utility_box_02")
def original_mat(name,path):
    m=bpy.data.materials.new(name);m.use_nodes=True
    im=bpy.data.images.load(str(path),check_existing=True)
    tex=m.node_tree.nodes.new('ShaderNodeTexImage');tex.image=im
    m.node_tree.links.new(tex.outputs["Color"],m.node_tree.nodes.get("Principled BSDF").inputs["Base Color"])
    return m
roof=original_mat("depot_roof",source/"worn_corrugated_iron/Diffuse.jpg")
sign=original_mat("enamel_sign",stage/"art/Enamel.jpg")
works=bpy.data.collections.new("District fleet workshop");bpy.context.scene.collection.children.link(works)
def add(ob,name,m):
    instance=ob.copy();instance.name=name;works.objects.link(instance);instance.matrix_world=m
    return instance
def transform(x,y,z,angle=0,scale=(1,1,1)):
    return Matrix.Translation((x,y,z))@Matrix.Rotation(angle,4,'Z')@Matrix.Diagonal((*scale,1.))
def wall(name,width,x,y,heading):
    modules={
        "window":("wall_window_centered_medium_01","window_centered_medium_01"),
        "large":("wall_window_centered_large_03","window_centered_large_03"),
        "blind":("wall_standard_standard_01",),
        "entry":("wall_door_recessed_small_01","door_recessed_small_01"),
        "garage":("wall_door_garage_door_01","door_garage_door_01"),
    }
    span=6 if name=='garage' else 3
    sx=width/span
    # Source wall runs from -span to zero, outward normal -Y in Blender.
    start=transform(x,y,-.10,heading)@transform(width,0,0,scale=(sx,1,1.36))
    for key in modules[name]: add(facade[key],key,start)
    for seg in range(span//3):
        sub=start@transform(-3*seg,0,0)
        add(facade["cornice02_standard_standard_01"],"cast coping",sub@transform(0,0,3))
        add(facade["wall_pier_standard_01"],"masonry pier",sub)
def run(x,y,angle,length,types):
    weights=[2 if t=="garage" else 1 for t in types]
    for typ,w in zip(types,weights):
        span=length*w/sum(weights)
        wall(typ,span,x,y,angle);x+=span*math.cos(angle);y+=span*math.sin(angle)
run(-7.1,-4.2,0,14.2,["window","entry","window","large","window"])
run(7.1,4.2,math.pi,14.2,["large","blind","window","entry","window"])
run(7.1,-4.2,math.pi/2,8.4,["garage","blind"])
run(-7.1,4.2,-math.pi/2,8.4,["blind","garage"])
def panel(name,points,uvs,mat):
    mesh=bpy.data.meshes.new(name);mesh.from_pydata(points,[],[tuple(range(len(points)))]);mesh.update()
    mesh.materials.append(mat);uv=mesh.uv_layers.new()
    for loop,co in zip(uv.data,uvs):loop.uv=co
    ob=bpy.data.objects.new(name,mesh);works.objects.link(ob)
# Slight fall across the continuous roof. UVs represent the 1.8m scan's measured span.
panel("galvanised roof",[(-7.33,-4.43,4.08),(7.33,-4.43,4.08),(7.33,4.43,4.17),(-7.33,4.43,4.17)],[(0,0),(8.15,0),(8.15,4.92),(0,4.92)],roof)
for side in (-1,1):
    w=2.35;y=side*4.30;e=-side
    panel("riveted enamel fascia",[(-w*e,y,2.99),(w*e,y,2.99),(w*e,y,4.165),(-w*e,y,4.165)],[(0,0),(1,0),(1,1),(0,1)],sign)
# Use the complete artist-authored pole preset, including transformer, insulators and terminal blocks.
for name,ob in poles.items():
 if name.startswith("preset_03_"):
    add(ob,name,transform(-6.65,3.84,-.05)@Matrix.Translation((6.5,0,0))@ob.matrix_world)
cab=next(iter(boxes.values()))
add(cab,"utility cabinet",transform(-5.85,4.26,.13,math.pi)@cab.matrix_world)
# Electrical service drops from the wall-mounted transformer to a weatherhead.
def cable(name,points):
    curve=bpy.data.curves.new(name,"CURVE");curve.dimensions="3D";curve.bevel_depth=.018;curve.bevel_resolution=1
    spline=curve.splines.new("POLY"); spline.points.add(len(points)-1)
    for p,co in zip(spline.points,points):p.co=(*co,1)
    ob=bpy.data.objects.new(name,curve);works.objects.link(ob)
    bpy.ops.object.select_all(action='DESELECT');ob.select_set(True);bpy.context.view_layer.objects.active=ob
    bpy.ops.object.convert(target='MESH')
    mat=bpy.data.materials.get("line_jacket") or bpy.data.materials.new("line_jacket")
    mat.diffuse_color=(.023,.028,.03,1)
    ob.data.materials.append(mat)
for j in range(2):
    p0=Vector((-6.65+j*.13,3.84,5.6+j*.08));p1=Vector((4.5+j*.14,3.84,4.25))
    pt=[p0.lerp(p1,i/14)-Vector((0,0,.55*4*(i/14)*(1-i/14))) for i in range(15)]
    cable("insulated service drop",pt)
# Keep the editable linked assembly, hide the component library from rendering.
library.hide_render=True;library.hide_viewport=True
for ob in list(bpy.data.objects):
 if not ob.users_collection and ob.type!="MESH":bpy.data.objects.remove(ob)
bpy.ops.file.pack_all()
bpy.ops.wm.save_as_mainfile(filepath=str(output/"DistrictFleetWorkshop.blend"),compress=True)
bpy.ops.object.select_all(action='DESELECT')
for ob in works.objects:ob.select_set(True)
bpy.context.view_layer.objects.active=next(iter(works.objects))
# Export a single render mesh. Preserve the editable linked modules in the saved .blend.
bpy.ops.object.make_single_user(type='SELECTED_OBJECTS',object=True,obdata=True,material=False,animation=False,obdata_animation=False)
bpy.ops.object.join()
merged=bpy.context.object
bpy.ops.object.transform_apply(location=True,rotation=True,scale=True)
merged.name='SM_ServiceWorkshop'
mod=merged.modifiers.new('Distance-appropriate hardware density','DECIMATE')
mod.ratio=.48
mod.delimit={'UV','MATERIAL'}
bpy.ops.object.modifier_apply(modifier=mod.name)
bpy.ops.export_scene.fbx(filepath=str(output/"SM_ServiceWorkshop.fbx"),use_selection=True,bake_anim=False,
    mesh_smooth_type='FACE',axis_forward='-Y',axis_up='Z',apply_unit_scale=True,add_leaf_bones=False)
# Store material assignments from vendored source, deduplicating window glass texture sharing in Unreal.
records={}
for asset in ("modular_factory_facade","modular_electricity_poles","utility_box_02"):
    base=source/asset
    gl=json.loads((base/(asset+".gltf")).read_text())
    for m in gl['materials']:
        p=m['pbrMetallicRoughness']
        def tex(info):
            return str((base/gl['images'][gl['textures'][info['index']]['source']]['uri']).relative_to(stage))
        records[m['name']]=[tex(p['baseColorTexture']),tex(m['normalTexture']),tex(p['metallicRoughnessTexture'])]
records['depot_roof']=['source/worn_corrugated_iron/'+name+'.jpg' for name in ['Diffuse','nor_dx','arm']]
records['enamel_sign']=['art/Enamel.jpg',None,None]
records['line_jacket']=[None,None,None]
(output/'slots.json').write_text(json.dumps(records,indent=2))
print("FLEET_EXPORTED",len(works.objects),sum(len(o.data.polygons) for o in works.objects if o.type=='MESH'))