"""Run a two-direction braking comparison in a separate Unreal Editor PIE session."""
import json
import math
from pathlib import Path
import time
import traceback
import unreal as u

out = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_saved_dir())) / "DrivingCheck"
out.mkdir(exist_ok=True)
level = u.get_editor_subsystem(u.LevelEditorSubsystem)
editor = u.get_editor_subsystem(u.UnrealEditorSubsystem)
level_path = "/Game/DustCircuit/Districts/Royale/WhiteoutRelay"
# Two parallel 100 m strips with less than 0.8 m elevation change over their length.
centers = {"lane": (39764, 53945, -415), "snow": (41981, 56253, -325)}
forward = (-.721065, .692868)
passes = [(kind, direction) for direction in (1,-1) for kind in centers]
state = dict(phase="open", started=time.monotonic(), deadline=0., trials=[], keys=set(), index=0)


def finish(error=None):
    (out/"whiteout-braking.json").write_text(json.dumps({"error":error, "trials":state["trials"],
        "landing":state.get("landing")}, indent=2), encoding="utf8")
    level.editor_request_end_play()
    u.unregister_slate_post_tick_callback(state["handle"])
    u.EditorPythonScripting.set_keep_python_script_alive(False)


def press(world, wanted):
    for key in state["keys"] - wanted:
        u.SystemLibrary.execute_console_command(world, "Input.-key " + key)
    for key in wanted - state["keys"]:
        u.SystemLibrary.execute_console_command(world, "Input.+key " + key + " 1")
    state["keys"] = wanted


def tick(_dt):
    try:
        if time.monotonic()-state["started"] > 105:
            return finish("Timed out in " + state["phase"])
        world = editor.get_game_world()
        if not world:
            return
        if state["phase"] == "open":
            state["phase"]="grid"
            u.GameplayStatics.open_level(world,level_path,True,"Race=1")
            return
        pawn = u.GameplayStatics.get_player_pawn(world,0)
        if not pawn or "WhiteoutRelay" not in world.get_name():
            return
        clock = u.GameplayStatics.get_time_seconds(world)
        if clock<9:
            return
        move = pawn.get_component_by_class(u.ChaosWheeledVehicleMovementComponent)
        body = pawn.get_component_by_class(u.SkeletalMeshComponent)
        speed = abs(move.get_forward_speed())*.036
        point = pawn.get_actor_location()
        phase = state["phase"]
        if phase in ("grid","reset"):
            kind,direction = passes[state["index"]]
            x,y,z=centers[kind]
            dx,dy = (v*direction for v in forward)
            press(world, {"SpaceBar"})
            pawn.set_actor_location_and_rotation(u.Vector(x-4300*dx,y-4300*dy,z+100),
                u.Rotator(yaw=math.degrees(math.atan2(dy,dx))),False,True)
            body.set_physics_linear_velocity(u.Vector(0,0,0))
            body.set_physics_angular_velocity_in_degrees(u.Vector(0,0,0))
            state.update(phase="settle", deadline=clock+1.5)
        elif phase=="settle" and clock>=state["deadline"]:
            press(world,{"W"})
            state.update(phase="drive",deadline=clock+10)
        elif phase=="drive":
            if speed>=40:
                press(world,{"S"})
                state.update(phase="brake", start=(point.x,point.y), brake_time=clock, entry=speed, deadline=clock+8)
            elif clock>state["deadline"]:
                return finish(f"Could not reach entry speed ({speed:.1f} km/h)")
        elif phase=="brake":
            if speed<=5:
                kind,direction=passes[state["index"]]
                x,y=state["start"]
                state["trials"].append(dict(surface=kind, direction=direction, entry_kmh=round(state["entry"],2),
                    exit_kmh=round(speed,2), distance_m=round(math.hypot(point.x-x,point.y-y)*.01,2),
                    braking_seconds=round(clock-state["brake_time"],3)))
                press(world,set())
                state["index"]+=1
                if state["index"]<len(passes):
                    state["phase"]="reset"
                else:
                    for direction in (1,-1):
                        distances={t["surface"]:t["distance_m"] for t in state["trials"] if t["direction"]==direction}
                        if distances["snow"] <= distances["lane"]*1.10:
                            return finish("Loose snow did not increase braking distance by 10%")
                    state.update(phase="drop",deadline=clock+1.5)
            elif clock>state["deadline"]:
                return finish("Braking timed out")
        elif phase=="drop" and clock>=state["deadline"]:
            pawn.set_actor_location(point+u.Vector(0,0,350),False,True)
            body.set_physics_linear_velocity(u.Vector(0,0,0))
            field = next(a for a in u.GameplayStatics.get_all_actors_of_class(world,u.CircuitField))
            vapor = next(c for c in field.get_components_by_class(u.ProceduralMeshComponent) if c.get_name()=="SurfaceClouds")
            state.update(phase="land",drop_time=clock,airborne=False,peak_down=0.,vapor=vapor)
        elif phase=="land":
            contacts=sum(move.break_wheel_status(move.get_wheel_state(i))[0] for i in range(move.get_num_wheels()))
            state["peak_down"]=max(state["peak_down"],-pawn.get_velocity().z)
            if not contacts:
                state["airborne"]=True
            if contacts and state["airborne"] and state["peak_down"]>285:
                state["landing"]=dict(height_m=3.5, descent_mps=round(state["peak_down"]*.01,2),
                    flight_seconds=round(clock-state["drop_time"],2))
                state.update(phase="settled",deadline=clock+.18)
            elif clock-state["drop_time"]>3:
                return finish("No wheel contact after drop")
        elif phase=="settled" and clock>=state["deadline"]:
            state["landing"]["particle_section_visible"]=state["vapor"].is_visible() and state["vapor"].get_num_sections()>0
            finish(None if state["landing"]["particle_section_visible"] else "No visible particle section after landing")
    except Exception:
        finish(traceback.format_exc())


u.EditorPythonScripting.set_keep_python_script_alive(True)
level.load_level(level_path)
state["handle"]=u.register_slate_post_tick_callback(tick)
level.editor_request_begin_play()
