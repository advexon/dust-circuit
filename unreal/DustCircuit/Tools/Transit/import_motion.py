"""Rebuild the operator clips against the already-persisted native USkeleton."""
import unreal as u
from pathlib import Path
folder="/Game/DustCircuit/Transit"
lib=u.EditorAssetLibrary
tools=u.AssetToolsHelpers.get_asset_tools()
src=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/"Saved/Authoring/transit"
world=u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
u.SystemLibrary.execute_console_command(world,"Interchange.FeatureFlags.Import.FBX 0")
skel=lib.load_asset(folder+"/SK_Operator_Skeleton")
assert skel
clips=[]
for f in sorted(src.glob("A_Operator*.fbx")):
    name=f.stem.replace("A_Operator","A_Fleet")
    ui=u.FbxImportUI()
    ui.automated_import_should_detect_type=False
    ui.mesh_type_to_import=u.FBXImportType.FBXIT_ANIMATION
    ui.import_as_skeletal=True
    ui.import_mesh=False
    ui.import_animations=True
    ui.import_materials=False
    ui.import_textures=False
    ui.skeleton=skel
    ui.anim_sequence_import_data.set_editor_property('animation_length',u.FBXAnimationLengthImportType.FBXALIT_EXPORTED_TIME)
    t=u.AssetImportTask();t.filename=str(f);t.destination_path=folder;t.destination_name=name;t.replace_existing=True;t.automated=True;t.save=True;t.options=ui
    tools.import_asset_tasks([t])
    asset=lib.load_asset(folder+"/"+name)
    assert asset and asset.get_editor_property("skeleton")==skel,name
    assert asset.get_play_length()>.2,name
    assert lib.save_loaded_asset(asset,False)
    clips.append([name,asset.get_play_length()])
    u.log("TRANSIT_FINAL_CLIP "+name+" "+str(asset.get_editor_property("skeleton").get_path_name()))
import json
p=src/"imported.json"
metadata=json.loads(p.read_text());metadata["sourceClips"]=clips
p.write_text(json.dumps(metadata,indent=2))
