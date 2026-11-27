"""Author the contact wear overlay and original collision / wreck audio."""
import array
import math
from pathlib import Path
import random
import wave
import unreal as u

folder = "/Game/DustCircuit/Art"
lib = u.EditorAssetLibrary
assets = u.AssetToolsHelpers.get_asset_tools()
edit = u.MaterialEditingLibrary
name = "M_CrashWear"
mat = lib.load_asset(folder+"/"+name) if lib.does_asset_exist(folder+"/"+name) else assets.create_asset(name,folder,u.Material,u.MaterialFactoryNew())
def expression(cls,x,y,index=0):
    existing=u.find_object(mat,cls.__name__+"_"+str(index))
    return existing or edit.create_material_expression(mat,cls,x,y)
mat.set_editor_property("blend_mode", u.BlendMode.BLEND_TRANSLUCENT)
mat.set_editor_property("shading_model", u.MaterialShadingModel.MSM_UNLIT)
edit.set_material_usage(mat, u.MaterialUsage.MATUSAGE_SKELETAL_MESH)
local = expression(u.MaterialExpressionPreSkinnedPosition,-960,0)
position = expression(u.MaterialExpressionVertexInterpolator,-700,0)
assert edit.connect_material_expressions(local,"",position,"")
shader = expression(u.MaterialExpressionCustom,-220,0)
shader.set_editor_property("output_type",u.CustomMaterialOutputType.CMOT_FLOAT4)
shader.set_editor_property("code", """
float d = min(length(P-A)/max(RA,0.01) + (RA<=0), length(P-B)/max(RB,0.01) + (RB<=0));
float3 cell = floor(P*0.85);
float grain = frac(sin(dot(cell,float3(23.14,13.91,7.61)))*43758.5);
float scratch = smoothstep(.87,.99,sin(dot(P,float3(.12,.29,1.38))+.45*sin(P.y*.23)));
float metal = scratch*smoothstep(.4,.84,grain);
float edge = saturate((1-d)*4 + (grain-.5)*.65);
return float4(lerp(float3(.043,.039,.037),float3(.36,.36,.35),metal),edge*(.20+.35*grain+.28*metal));
""")
nodes = {"P":position}
for i,param in enumerate(("A","B","RA","RB")):
    cls = u.MaterialExpressionVectorParameter if len(param)==1 else u.MaterialExpressionScalarParameter
    node = expression(cls,-700,100+i*100,i%2)
    node.set_editor_property("parameter_name",param)
    nodes[param] = node
inputs=[]
for k in nodes:
    pin=u.CustomInput()
    pin.set_editor_property("input_name",k)
    inputs.append(pin)
shader.set_editor_property("inputs",inputs)
for k,node in nodes.items():
    assert edit.connect_material_expressions(node,"",shader,k)
for alpha,prop in [(False,u.MaterialProperty.MP_EMISSIVE_COLOR),(True,u.MaterialProperty.MP_OPACITY)]:
    mask = expression(u.MaterialExpressionComponentMask,50,100*alpha,int(alpha))
    for ch in "rgba": mask.set_editor_property(ch, alpha if ch=="a" else not alpha)
    assert edit.connect_material_expressions(shader,"",mask,"")
    assert edit.connect_material_property(mask,"",prop)
edit.recompile_material(mat)
assert lib.save_loaded_asset(mat,False)

# Preserve the vehicle's authored UVs, materials, rig attachments and collision hull.
# Only the visible body is exchanged on a heavy impact. Wheels and suspension keep simulating.
body=lib.load_asset("/Game/Vehicles/OffroadCar/SM_Offroad_Body")
util=u.GeometryScript_AssetUtils
for front,rear,suffix in [(1,0,"Front"),(0,1,"Rear"),(1,1,"Both")]:
    dest=folder+"/SM_Crumpled"+suffix
    if lib.does_asset_exist(dest):
        continue
    mesh=u.DynamicMesh()
    _,outcome=util.copy_mesh_from_static_mesh(body,mesh,u.GeometryScriptCopyMeshFromAssetOptions(),u.GeometryScriptMeshReadLOD())
    assert outcome==u.GeometryScriptOutcomePins.SUCCESS
    _,positions,gaps=mesh.get_all_vertex_positions(False)
    points=u.GeometryScript_List.convert_vector_list_to_array(positions)
    changed=0
    for i,v in enumerate(points):
        end=front if v.x>0 else rear
        start=62 if v.x>0 else 57
        w=max(0,min(1,(abs(v.x)-start)/100))*end
        if w<=0: continue
        w=w*w*(3-2*w)
        sign=1 if v.x>0 else -1
        points[i]=u.Vector(v.x-sign*w*(25+8*math.cos(v.y*.055)),v.y+w*6*math.sin(v.x*.082),
                           v.z+w*(8+9*math.sin(v.x*.084+v.y*.045)))
        changed+=1
    assert changed>50
    mesh.set_all_mesh_vertex_positions(u.GeometryScript_List.convert_array_to_vector_list(points))
    variant=lib.duplicate_asset(body.get_path_name().split(".")[0],dest)
    _,outcome=util.copy_mesh_to_static_mesh(mesh,variant,u.GeometryScriptCopyMeshToAssetOptions(),u.GeometryScriptMeshWriteLOD())
    assert outcome==u.GeometryScriptOutcomePins.SUCCESS
    assert lib.save_loaded_asset(variant,False)

out = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_saved_dir()))/"Authoring"
out.mkdir(exist_ok=True,parents=True)
rate = 32000
for index,(name,seconds) in enumerate([("S_WallThud",.38),("S_RamCrunch",.49),("S_WreckBlast",1.6)]):
    if lib.does_asset_exist(folder+"/"+name):
        continue
    rng = random.Random(48120+index)
    pcm = array.array("h")
    low = slow = phase = 0.
    for i in range(round(rate*seconds)):
        t = i/rate
        noise = rng.uniform(-1,1)
        low += .19*(noise-low)
        slow += .035*(noise-slow)
        phase += math.tau*(42+67*math.exp(-t*12))/rate
        if index==0:
            sample = .85*math.sin(phase)*math.exp(-17*t) + 1.2*low*math.exp(-28*t)
        elif index==1:
            rattle = sum(math.exp(-(t-delay)*52) for delay in [0,.017,.046,.088] if t>=delay)
            sample = low*rattle + .31*math.sin(phase)*math.exp(-13*t) + .17*math.sin(2*math.pi*356*t)*math.exp(-18*t)
        else:
            sample = (4.5*slow+1.05*low)*math.exp(-3.3*t) + .86*math.sin(phase)*math.exp(-6.2*t) + noise*.5*math.exp(-36*t)
        pcm.append(round(28600*math.tanh(sample)*min(t/.002,1)*min((seconds-t)/.04,1)))
    path=out/(name+".wav")
    with wave.open(str(path),"wb") as f:
        f.setparams((1,2,rate,0,"NONE","not compressed")); f.writeframes(pcm.tobytes())
    task=u.AssetImportTask()
    task.filename,task.destination_path=str(path),folder
    task.automated=task.replace_existing=task.save=True
    assets.import_asset_tasks([task])
    assert lib.does_asset_exist(folder+"/"+name)
