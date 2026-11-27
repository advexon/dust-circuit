"""Reopen the persisted combat maps and compare each upgraded render shell with its gameplay collider."""
import json
from pathlib import Path
import unreal as u

root=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())).resolve()
levels=u.get_editor_subsystem(u.LevelEditorSubsystem);actors=u.get_editor_subsystem(u.EditorActorSubsystem)
mesh=u.EditorAssetLibrary.load_asset('/Game/DustCircuit/Depot/SM_ServiceWorkshop')
source_mesh=u.EditorAssetLibrary.load_asset('/Game/DustCircuit/Districts/Art/SM_Workshop')
mat=u.EditorAssetLibrary.load_asset('/Game/DustCircuit/Depot/M_ProcessVessel')
reference=json.loads((root/'Saved/DepotArt/reference-colliders.json').read_text())
expected=json.loads((root/'Saved/DepotArt/districts.json').read_text())
counts=[mesh.get_num_triangles(i) for i in range(mesh.get_num_lods())]
assert len(counts)==4 and counts==sorted(counts,reverse=True)
def key(actor):
    p=actor.get_actor_location()
    return tuple(round(x,1) for x in (p.x,p.y,p.z))
result={}
for district,data in expected.items():
    assert levels.load_level('/Game/DustCircuit/Districts/Royale/'+district)
    scene=actors.get_all_level_actors()
    meshes=[(a,a.static_mesh_component) for a in scene if isinstance(a,u.StaticMeshActor)]
    old={key(a):(a,c) for a,c in meshes if c.static_mesh==source_mesh}
    new={key(a):(a,c) for a,c in meshes if c.static_mesh==mesh}
    assert len(new)==len(old)==data['workshops'] and set(new)==set(old),district
    original_by_location={tuple(row['position_cm']):row for row in reference[district]}
    assert set(old)==set(original_by_location),district
    for xyz,(a,c) in old.items():
        visual,vc=new[xyz]
        assert a.get_editor_property('hidden') and not visual.get_editor_property('hidden')
        original=original_by_location[xyz]
        original_mode=str(c.get_editor_property('body_instance').get_editor_property('collision_enabled'))
        assert original_mode==original['collision'] and str(c.get_collision_profile_name())==original['profile'], (district,xyz,original)
        assert c.static_mesh.get_path_name()==original['mesh']
        assert vc.get_editor_property('body_instance').get_editor_property('collision_enabled')==u.CollisionEnabled.NO_COLLISION
        r=a.get_actor_rotation()
        s=a.get_actor_scale3d()
        assert [round(v,2) for v in (r.roll,r.pitch,r.yaw)]==original['rotation']
        assert [round(v,3) for v in (s.x,s.y,s.z)]==original['scale']
        for getter,fields in [('get_actor_rotation',('pitch','roll','yaw')),('get_actor_scale3d',('x','y','z'))]:
            first=getattr(a,getter)()
            second=getattr(visual,getter)()
            assert all(abs(getattr(first,f)-getattr(second,f)) < .03 for f in fields),district
    deco=[c for a,c in meshes if a.actor_has_tag('DepotApron')]
    assert not any(isinstance(a,u.DecalActor) and a.actor_has_tag('DistrictDepotArchitecture') for a in scene)
    assert len(deco)==data['aprons'] and all(c.get_material(0) and c.get_editor_property('body_instance').get_editor_property('collision_enabled')==u.CollisionEnabled.NO_COLLISION for c in deco)
    tank=[c for a,c in meshes if c.static_mesh and c.static_mesh.get_name()=='SM_Tank']
    assert len(tank)==data['tanks'] and all(c.get_material(0)==mat for c in tank)
    assert len([a for a in scene if isinstance(a,u.PlayerStart)])==1
    assert len([a for a in scene if a.actor_has_tag('DistrictSite')])==7
    result[district]={**data,'matching_transforms_and_colliders':len(old),'aprons_reopened':len(deco),'process_vessels_reopened':len(tank)}
p=root/'Saved/DepotArt/verification.json'
p.write_text(json.dumps({'mesh_lods':counts,'districts':result,'native_material_slots':len(mesh.static_materials)},indent=2))
u.log('DEPOT_PLACEMENTS_VERIFIED '+str(sum(r['matching_transforms_and_colliders'] for r in result.values())))