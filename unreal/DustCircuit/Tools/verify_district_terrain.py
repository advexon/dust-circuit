"""Run with UnrealEditor-Cmd -ExecutePythonScript in a full editor physics world."""
import json
import math
from pathlib import Path
import unreal as u

project=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
actors=u.get_editor_subsystem(u.EditorActorSubsystem)
editor=u.get_editor_subsystem(u.UnrealEditorSubsystem)
world=editor.get_editor_world()
name=world.get_name()
assert name in ('CinderBasin','WhiteoutRelay','TidebreakPort','EmberCaldera'),name
def road(x,y):
    hit=u.SystemLibrary.line_trace_single_for_objects(world,u.Vector(x,y,18000),u.Vector(x,y,-10000),
            [u.ObjectTypeQuery.OBJECT_TYPE_QUERY1],True,[],u.DrawDebugTrace.NONE,True)
    if hit is None:
        u.log_warning("No world-static collision at "+str((x,y)));return False
    values=hit.to_tuple()
    ok=bool(values[0] and values[9] and values[9].actor_has_tag('DistrictGround'))
    if not ok:u.log_warning('Trace object '+str(values))
    return ok
counts={'DistrictSite':0,'DistrictDepot':0,'outerRoadChecks':0,'perimeterWalls':0}
for a in actors.get_all_level_actors():
    if a.get_actor_label().startswith('District perimeter'):counts['perimeterWalls']+=1
    for tag in ('DistrictSite','DistrictDepot'):
        if a.actor_has_tag(tag):
            p=a.get_actor_location()
            assert road(p.x,p.y),(name,tag,str(p))
            counts[tag]+=1
# All eight directions must have a patch of drivable ground 940-960 m from the origin.
for i in range(8):
    angle=i*math.tau/8
    assert any(road(radius*math.cos(angle),radius*math.sin(angle)) for radius in range(94000,96100,200)),(name,i)
    counts['outerRoadChecks']+=1
assert counts['DistrictSite']==7 and counts['DistrictDepot']>=29 and counts['perimeterWalls']==4,counts
u.log('DRIVABLE_DISTRICT '+name+' '+str(counts))
(project/'Saved/Authoring'/('physics-'+name+'.json')).write_text(json.dumps(counts,indent=2))
