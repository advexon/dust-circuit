"""Bake solid trunk and stone collision after any district planting pass."""
from collections import Counter
import json
from pathlib import Path
import sys
import unreal as u

project=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())).resolve()
sys.path[:0]=[str(project/'Tools/Production'),str(project/'Tools/DepotArt')]
import industrial_detail as kit
from author_landscape import keys

# Radius and upper centre in local cm. The lower end extends below the soil.
# A leaning trunk follows its wood, never the extremities of the canopy.
trunks={
    'SM_Pine':(20,850,0,0), 'SM_HighFir':(18,940,0,0),
    'SM_BlackSpruce':(16,705,0,0), 'SM_ScotsPine':(23,800,0,0),
    'SM_SnowFir':(19,780,0,0), 'SM_SnowSpruce':(18,882,0,0),
    'SM_Aspen':(19,630,24,25), 'SM_Acacia':(29,250,60,32),
}
trees=set(trunks)|{'SM_quiver_tree_01_NN','SM_Spruce'}
stones={'SM_Field_GraniteOutcrop','SM_Field_Scree','SM_Sandstone'}
rocks=stones|{'SM_Basalt','SM_Boulder','SM_namaqualand_boulder_04_NN',
              'SM_namaqualand_boulders_01_a_NN','SM_cliff_side_01_a_NN'}
off=u.CollisionEnabled.NO_COLLISION
solid=u.CollisionEnabled.QUERY_AND_PHYSICS
seen=set()

def shape(mesh,name):
    if name in seen or name not in trunks and name not in stones:return
    world=u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
    values=' '.join(map(str,trunks.get(name,())))
    u.SystemLibrary.execute_console_command(world,f'Circuit.FitScenery {mesh.get_path_name()} {values}')
    body=mesh.get_editor_property('body_setup')
    assert body.get_editor_property('collision_trace_flag')==u.CollisionTraceFlag.CTF_USE_SIMPLE_AS_COMPLEX,name
    assert u.EditorAssetLibrary.save_loaded_asset(mesh,False),name
    seen.add(name)

def walk(key,install):
    assert kit.LEVELS.load_level(kit.MAPS+key)
    stats=Counter()
    for a in kit.ACTORS.get_all_level_actors():
        if not isinstance(a,(u.StaticMeshActor,u.CircuitPlanting)):continue
        c=a.get_component_by_class(u.StaticMeshComponent)
        if not c or not c.static_mesh:continue
        name=c.static_mesh.get_name()
        if name not in trees and name not in rocks:continue
        # Retired snowy spruces and quivers are only alignment anchors.
        visible=c.get_editor_property('visible') and not c.get_editor_property('hidden_in_game') and not a.get_editor_property('hidden')
        kind='CircuitTree' if name in trees else 'CircuitRock'
        count=c.get_instance_count() if isinstance(c,u.InstancedStaticMeshComponent) else 1
        if install:
            if visible:shape(c.static_mesh,name)
            a.modify()
            c.modify()
            a.tags=[t for t in a.tags if str(t) not in ('CircuitTree','CircuitRock')]+([kind] if visible else [])
            a.set_actor_enable_collision(visible)
            c.set_collision_profile_name('BlockAll' if visible else 'NoCollision')
            c.set_collision_enabled(solid if visible else off)
            c.set_editor_property('generate_overlap_events',False)
        body=c.get_editor_property('body_instance')
        assert body.get_editor_property('collision_enabled')==(solid if visible else off),(key,name)
        assert a.actor_has_tag(kind)==visible
        if visible:
            assert str(c.get_collision_profile_name())=='BlockAll',name
            if name in trunks or name in stones:
                setup=c.static_mesh.get_editor_property('body_setup')
                assert setup.get_editor_property('collision_trace_flag')==u.CollisionTraceFlag.CTF_USE_SIMPLE_AS_COMPLEX,name
            stats['trees' if name in trees else 'rockGroups']+=count
            if isinstance(a,u.CircuitPlanting):stats['planted']+=count
        else:stats['disabledHidden']+=count
    assert min(stats['trees'],stats['rockGroups'],stats['planted'])>100,(key,stats)
    if install:assert kit.LEVELS.save_current_level()
    u.log('SOLID '+key+' '+str(stats))
    return dict(stats)

if __name__=='__main__':
    check=u.SystemLibrary.parse_param(u.SystemLibrary.get_command_line(),'VerifyOnly')
    report={}
    if not check:
        report={key:walk(key,True) for key in keys}
        assert seen==set(trunks)|stones,seen
    verified={key:walk(key,False) for key in keys}
    assert check or verified==report
    (project/'Saved/PC019-solids.json').write_text(json.dumps(verified,indent=2))
    u.log('SCENERY_VERIFIED '+str(sum(row['planted'] for row in verified.values())))
