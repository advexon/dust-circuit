"""Run inside the Unreal editor Python commandlet after make_loot_art.py."""
import json
from pathlib import Path
import unreal as u
ROOT=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())).resolve()
ART="/Game/DustCircuit/Loot"
lib=u.EditorAssetLibrary
lib.make_directory(ART)
tools=u.AssetToolsHelpers.get_asset_tools()
edit=u.MaterialEditingLibrary
path=ART+"/M_RaidPaint"
mat=lib.load_asset(path) if lib.does_asset_exist(path) else tools.create_asset("M_RaidPaint",ART,u.Material,u.MaterialFactoryNew())
if not edit.get_material_property_input_node(mat,u.MaterialProperty.MP_BASE_COLOR):
    color=edit.create_material_expression(mat,u.MaterialExpressionVertexColor,-280,0)
    assert edit.connect_material_property(color,"",u.MaterialProperty.MP_BASE_COLOR)
    for prop,num,y in [(u.MaterialProperty.MP_ROUGHNESS,.48,110),(u.MaterialProperty.MP_METALLIC,.35,220)]:
        node=edit.create_material_expression(mat,u.MaterialExpressionConstant,-200,y)
        node.r=num
        assert edit.connect_material_property(node,"",prop)
    edit.recompile_material(mat)
    lib.save_loaded_asset(mat,False)
for f in sorted((ROOT/"Saved/Authoring/loot").glob("SM_*.json")):
    name=ART+"/"+f.stem
    if lib.does_asset_exist(name): continue
    verts,tri,colors=[],[],[]
    for pts,hexcolor in json.loads(f.read_text()):
        i=len(verts); verts.extend(pts); tri.append((i,i+1,i+2))
        srgb=[int(hexcolor[j:j+2],16)/255 for j in (0,2,4)]
        rgb=[(v/12.92 if v<=.04045 else ((v+.055)/1.055)**2.4) for v in srgb]
        colors.extend([(*rgb,1)]*3)
    buf=u.GeometryScriptSimpleMeshBuffers()
    buf.vertices=verts;buf.triangles=tri;buf.vertex_colors=colors
    buf.uv0=[(0,0),(1,0),(0,1)]*len(tri)
    dyn=u.DynamicMesh();dyn.append_buffers_to_mesh(buf)
    options=u.GeometryScriptCreateNewStaticMeshAssetOptions()
    options.enable_recompute_normals=True
    options.enable_recompute_tangents=True
    options.enable_collision=False
    mesh,result=u.GeometryScript_NewAssetUtils.create_new_static_mesh_asset_from_mesh(dyn,name,options)
    assert mesh, str(result)
    mesh.set_material(0,mat)
    lib.save_loaded_asset(mesh,False)
    u.log("Loot mesh %s, %d triangles"%(f.stem,len(tri)))

import array
import math
import random
import wave
for name,duration in [("S_Repeater",.11),("S_PodLaunch",.38),("S_Salvage",.27)]:
    if lib.does_asset_exist(ART+"/"+name): continue
    rate=24000
    samples=array.array("h")
    rng=random.Random(17)
    phase=0
    for i in range(int(rate*duration)):
        t=i/rate; fraction=t/duration
        if name=="S_Salvage":
            pitch=560 if fraction<.44 else 840
            phase+=math.tau*pitch/rate; value=math.sin(phase)
        else:
            freq=(145*(1-fraction)+52) if name=="S_Repeater" else (110+fraction*680)
            phase+=math.tau*freq/rate
            value=.68*math.sin(phase)+.32*rng.uniform(-1,1)
        samples.append(int(21000*value*min(1,t/.004)*(1-fraction)**1.4))
    file=ROOT/"Saved/Authoring/loot"/(name+".wav")
    with wave.open(str(file),"wb") as out:
        out.setparams((1,2,rate,len(samples),"NONE","not compressed"));out.writeframes(samples.tobytes())
    task=u.AssetImportTask(); task.filename=str(file);task.destination_path=ART;task.automated=True;task.save=True
    tools.import_asset_tasks([task])
    assert lib.does_asset_exist(ART+"/"+name)
