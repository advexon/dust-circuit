"""Survey every playable district for its navigation chart.

Records the outline and height of every object placed in the shipping maps, so the minimap shows the
scenery a driver can actually hit. Read-only: no map or asset is changed.
Run with the PythonScript commandlet, then bake_minimap_charts.py.
"""
import json
from pathlib import Path
import unreal as u

project = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())).resolve()
out = project/"Saved/Authoring/charts"
out.mkdir(parents=True, exist_ok=True)
levels = u.get_editor_subsystem(u.LevelEditorSubsystem)
actors = u.get_editor_subsystem(u.EditorActorSubsystem)
# Chart widths in centimetres, as in CircuitRoyale.cpp.
WIDTH = {"CinderBasin": 200000, "WhiteoutRelay": 200000, "TidebreakPort": 200000, "EmberCaldera": 200000,
         "Terrain001": 400000, "Terrain002": 400000, "OsmicRally": 80000, "SmallCircuit": 60000}
selected = [k for k in WIDTH if "-Only"+k in u.SystemLibrary.get_command_line()] or list(WIDTH)

for key in selected:
    assert levels.load_level("/Game/DustCircuit/Districts/Royale/"+key), key
    width = WIDTH[key]
    shapes, meshes = [], {}
    for actor in actors.get_all_level_actors():
        for part in actor.get_components_by_class(u.StaticMeshComponent):
            mesh = part.static_mesh
            if not mesh: continue
            name = mesh.get_name()
            box = mesh.get_bounding_box()
            solid = part.get_collision_enabled() not in (u.CollisionEnabled.NO_COLLISION,)
            meshes.setdefault(name, len(meshes))
            poses = [part.get_instance_transform(i, True) for i in range(part.get_instance_count())] \
                if isinstance(part, u.InstancedStaticMeshComponent) else [part.get_world_transform()]
            for pose in poses:
                p, s, r = pose.translation, pose.scale3d, pose.rotation.rotator()
                if max(abs(p.x), abs(p.y)) > width*.75: continue
                shapes.append([meshes[name], round(p.x), round(p.y), round(p.z), round(r.yaw, 1), round(r.pitch, 1), round(r.roll, 1),
                               round(box.min.x*s.x), round(box.min.y*s.y), round(box.min.z*s.z),
                               round(box.max.x*s.x), round(box.max.y*s.y), round(box.max.z*s.z),
                               int(solid), int(part.is_visible())])
    (out/(key+".json")).write_text(json.dumps({"width": width, "meshes": list(meshes), "shapes": shapes}))
    u.log(f"SPECTACLE survey {key}: {len(shapes)} shapes")
