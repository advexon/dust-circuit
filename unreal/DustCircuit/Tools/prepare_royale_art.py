"""Update the existing basin. Bake the photographic skylight and create runtime FX materials."""
from pathlib import Path
import unreal as u
R = "/Game/DustCircuit/Art/"
library = u.EditorAssetLibrary
edit = u.MaterialEditingLibrary
tools = u.AssetToolsHelpers.get_asset_tools()
level = u.get_editor_subsystem(u.LevelEditorSubsystem)
actors = u.get_editor_subsystem(u.EditorActorSubsystem)
if not level.load_level("/Game/DustCircuit/CinderBasin"):
    raise RuntimeError("Cinder Basin failed to load")
project = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())).resolve()
probe = R + "T_BasinLight"
if not library.does_asset_exist(probe):
    task = u.AssetImportTask()
    task.filename = str(project.parents[1]/"assets/rally/cinder-light.hdr")
    task.destination_name = "T_BasinLight"
    task.destination_path = R.rstrip("/")
    task.automated = task.save = True
    tools.import_asset_tasks([task])
cube = library.load_asset(probe)
assert isinstance(cube,u.TextureCube), "Expected a latitude-longitude HDR environment"
for obj in actors.get_all_level_actors():
    if isinstance(obj,(u.ExponentialHeightFog,u.SkyAtmosphere)):
        actors.destroy_actor(obj)
    elif isinstance(obj,u.SkyLight):
        comp = obj.light_component
        comp.set_editor_property("real_time_capture",False)
        comp.set_editor_property("source_type",u.SkyLightSourceType.SLS_SPECIFIED_CUBEMAP)
        comp.set_editor_property("cubemap",cube)
        comp.set_editor_property("source_cubemap_angle",54.0)
    elif isinstance(obj,u.StaticMeshActor) and obj.static_mesh_component.static_mesh and obj.static_mesh_component.static_mesh.get_name()=="SM_DesertSky":
        obj.set_actor_location(u.Vector(0,0,-6500),False,False)
    elif isinstance(obj,u.DirectionalLight):
        obj.light_component.set_editor_property("atmosphere_sun_light",False)

def create(name):
    return tools.create_asset(name,R.rstrip("/"),u.Material,u.MaterialFactoryNew())

if not library.does_asset_exist(R+"M_Field"):
    mat = create("M_Field")
    mat.set_editor_property("shading_model",u.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property("two_sided",True)
    mat.set_editor_property("blend_mode",u.BlendMode.BLEND_TRANSLUCENT)
    color = edit.create_material_expression(mat,u.MaterialExpressionVertexColor,-200,0)
    assert edit.connect_material_property(color,"A",u.MaterialProperty.MP_OPACITY)
else:
    mat = library.load_asset(R+"M_Field")
    color = edit.get_material_property_input_node(mat,u.MaterialProperty.MP_OPACITY)
# VertexColor's composite output is unnamed in UE 5.5. A failed connection
# here gives a black curtain even when the procedural mesh has cyan vertices.
assert color and edit.connect_material_property(color,"",u.MaterialProperty.MP_EMISSIVE_COLOR)
assert edit.get_material_property_input_node(mat,u.MaterialProperty.MP_EMISSIVE_COLOR) == color
edit.recompile_material(mat)
library.save_loaded_asset(mat,False)

for name,rgb in [("M_Pulse",(1.2,3.6,3.8)),("M_HostilePulse",(4.6,1.35,.18)),("M_Impact",(5.2,3.4,.6))]:
    if library.does_asset_exist(R+name):
        mat = library.load_asset(R+name)
        edit.set_material_usage(mat,u.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES)
        library.save_loaded_asset(mat,False)
        continue
    mat = create(name)
    mat.set_editor_property("shading_model",u.MaterialShadingModel.MSM_UNLIT)
    color = edit.create_material_expression(mat,u.MaterialExpressionConstant3Vector,-260,10)
    color.constant = u.LinearColor(*rgb,1)
    edit.connect_material_property(color,"",u.MaterialProperty.MP_EMISSIVE_COLOR)
    edit.set_material_usage(mat,u.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES)
    edit.recompile_material(mat)
    library.save_loaded_asset(mat)
import array
import math
import wave
for name,start,end,length in [("S_Pulse",760,112,.15),("S_Break",195,31,.49),("S_Alert",520,780,.24)]:
    if library.does_asset_exist(R+name):
        continue
    samples = array.array("h")
    rate,phase = 24000,0
    for i in range(int(length*rate)):
        t = i/rate
        phase += math.tau*(start+(end-start)*t/length)/rate
        envelope = min(1,t/.006)*(1-t/length)**2
        samples.append(int(18000*envelope*(math.sin(phase)+.24*math.sin(phase*2.03))/1.24))
    audio = project/"Saved/Authoring"/(name+".wav")
    audio.parent.mkdir(parents=True,exist_ok=True)
    with wave.open(str(audio),"wb") as out:
        out.setparams((1,2,rate,len(samples),"NONE","not compressed"))
        out.writeframes(samples.tobytes())
    task = u.AssetImportTask()
    task.filename = str(audio)
    task.destination_path = R.rstrip("/")
    task.automated = task.save = True
    tools.import_asset_tasks([task])
    assert library.does_asset_exist(R+name)
assert level.save_current_level()
u.log("CINDER_HORIZON_AND_MATERIALS_READY")
