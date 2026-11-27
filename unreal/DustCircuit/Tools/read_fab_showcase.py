"""Export the placed scenery of Poly Haven's untouched UE5 Showcase map for district adaptation."""
import collections
import json
from pathlib import Path
import unreal as u

project=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())).resolve()
level=u.get_editor_subsystem(u.LevelEditorSubsystem)
assert level.load_level('/Game/Namaqualand/Levels/Showcase')
groups=collections.defaultdict(list)
def record(mesh,t):
    p=t.translation;r=t.rotation.rotator();s=t.scale3d
    groups[mesh.get_path_name()].append([round(v,3) for v in [p.x,p.y,p.z,r.roll,r.pitch,r.yaw,s.x,s.y,s.z]])
for a in u.get_editor_subsystem(u.EditorActorSubsystem).get_all_level_actors():
    for c in a.get_components_by_class(u.StaticMeshComponent):
        mesh=c.static_mesh
        if not mesh or not mesh.get_path_name().startswith('/Game/Namaqualand/Meshes/'):continue
        if isinstance(c,u.InstancedStaticMeshComponent):
            for i in range(c.get_instance_count()):record(mesh,c.get_instance_transform(i,world_space=True))
        else:record(mesh,c.get_world_transform())
out=project.parent.parent/'fab-showcase-layout.json'
out.write_text(json.dumps(groups,separators=(',',':')))
u.log('FAB_SHOWCASE_EXPORTED '+str(out)+' '+str({k:len(v) for k,v in groups.items()}))

# Keep the arrangement of a 56-metre section of the original scene and its actual mesh dependencies.
game=project.parents[3]
import shutil
from math import hypot
chosen={'SM_quiver_tree_01_NN','SM_cliff_side_01_a_NN','SM_namaqualand_boulder_04_NN',
        'SM_wild_rooibos_bush_a_NN','SM_crystalline_iceplant_a_NN','SM_namaqualand_boulders_01_a_NN'}
layout={}
for path,rows in groups.items():
    if path.split('.')[-1] not in chosen:continue
    layout[path]=[r for r in rows if hypot(r[0],r[1]-1400)<2800]
assert len(layout)==len(chosen) and all(layout.values())
registry=u.AssetRegistryHelpers.get_asset_registry()
registry.wait_for_completion()
options=u.AssetRegistryDependencyOptions(include_soft_package_references=True,include_hard_package_references=True)
pending={path.split('.')[0] for path in layout}
copied=set()
while pending:
    pkg=pending.pop()
    if pkg in copied or not pkg.startswith('/Game/Namaqualand/'):continue
    relative=pkg[len('/Game/'):]
    source=project/'Content'/(relative+'.uasset')
    assert source.is_file(),pkg
    dest=game/'Content'/(relative+'.uasset')
    dest.parent.mkdir(parents=True,exist_ok=True)
    if not dest.exists():shutil.copyfile(source,dest)
    copied.add(pkg)
    pending.update(str(d) for d in registry.get_dependencies(pkg,options) or [])
out=game/'Tools/FabArt/ShowcasePatch.json'
out.parent.mkdir(exist_ok=True)
out.write_text(json.dumps(layout,separators=(',',':')))
u.log('FAB_DEPENDENCIES '+str(len(copied))+' SOURCE_INSTANCES '+str(sum(map(len,layout.values()))))
