"""Capture source placement and collision data for acceptance comparisons on a disposable pre-change copy."""
import json
import os
from pathlib import Path
import unreal as u

levels = u.get_editor_subsystem(u.LevelEditorSubsystem)
actors = u.get_editor_subsystem(u.EditorActorSubsystem)
source_mesh = u.EditorAssetLibrary.load_asset('/Game/DustCircuit/Districts/Art/SM_Workshop')
records = {}
for district in ['CinderBasin', 'WhiteoutRelay', 'TidebreakPort', 'EmberCaldera', 'Terrain001', 'Terrain002', 'OsmicRally', 'SmallCircuit']:
    assert levels.load_level('/Game/DustCircuit/Districts/Royale/' + district)
    rows = []
    for actor in actors.get_all_level_actors():
        if not isinstance(actor, u.StaticMeshActor) or actor.static_mesh_component.static_mesh != source_mesh:
            continue
        c = actor.static_mesh_component
        p = actor.get_actor_location()
        r = actor.get_actor_rotation()
        s = actor.get_actor_scale3d()
        rows.append(dict(position_cm=[round(v,1) for v in (p.x,p.y,p.z)], rotation=[round(v,2) for v in (r.roll,r.pitch,r.yaw)],
                         scale=[round(v,3) for v in (s.x,s.y,s.z)], collision=str(c.get_editor_property('body_instance').get_editor_property('collision_enabled')),
                         profile=str(c.get_collision_profile_name()), mesh=c.static_mesh.get_path_name()))
    records[district] = sorted(rows,key=lambda x:x['position_cm'])
out = Path(os.environ['DUST_WORKSHOP_SNAPSHOT'])
out.write_text(json.dumps(records, indent=2),encoding='utf-8')
u.log('DEPOT_BASELINE '+str(sum(map(len,records.values()))))
