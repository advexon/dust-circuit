"""UnrealEditor -ExecutePythonScript drive check. Writes results under Saved/DrivingCheck."""
import json
import math
from pathlib import Path
import time
import traceback
import unreal as u

output = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_saved_dir())) / "DrivingCheck"
output.mkdir(exist_ok=True)
level = u.get_editor_subsystem(u.LevelEditorSubsystem)
ctx = u.get_editor_subsystem(u.UnrealEditorSubsystem)
state = dict(elapsed=0, samples=[], next_sample=0, begin=time.monotonic(), keys=set(), screenshot=False)

def finish(error=None):
    report = {"error":error, "samples":state["samples"]}
    (output/"drive.json").write_text(json.dumps(report,indent=2))
    level.editor_request_end_play()
    u.unregister_slate_post_tick_callback(state["handle"])
    u.EditorPythonScripting.set_keep_python_script_alive(False)

def tick(dt):
    try:
        if time.monotonic()-state["begin"] > 135:
            return finish("Timed out waiting for an active vehicle")
        world = ctx.get_game_world()
        if not world:
            return
        pawn = u.GameplayStatics.get_player_pawn(world,0)
        if not pawn:
            return
        clock = u.GameplayStatics.get_time_seconds(world)
        move = pawn.get_component_by_class(u.ChaosWheeledVehicleMovementComponent)
        if not move:
            return finish("Unexpected pawn: "+pawn.get_class().get_name())
        cmd = lambda command: u.SystemLibrary.execute_console_command(world,command)
        pressed = set()
        if 2 <= clock < 8:
            pressed.add("W")
        if 3.35 <= clock < 4.8:
            pressed.add("D")
        if 8 <= clock < 10:
            pressed.add("S")
        for key in pressed - state["keys"]:
            cmd("Input.+key "+key+" 1")
        for key in state["keys"] - pressed:
            cmd("Input.-key "+key)
        state["keys"] = pressed
        if clock >= state["next_sample"]:
            loc = pawn.get_actor_location()
            speed = pawn.get_velocity().length()*.036
            state["samples"].append({"t":round(clock,2),"x":round(loc.x),"y":round(loc.y),"z":round(loc.z),"kmh":round(speed,1),"yaw":round(pawn.get_actor_rotation().yaw,1),"pawn":pawn.get_class().get_name()})
            state["next_sample"] = clock+.25
        if clock >= 4.0 and not state["screenshot"]:
            cmd('Shot')
            state["screenshot"] = True
        if clock >= 11:
            samples = state["samples"]
            start, end = samples[0], samples[-1]
            distance = math.hypot(end["x"]-start["x"],end["y"]-start["y"])
            speeds = [s["kmh"] for s in samples]
            turned = max(abs(s["yaw"]-start["yaw"]) for s in samples)
            after_braking = [s["kmh"] for s in samples if 9.3 <= s["t"] <= 10.3]
            ok = (distance>1200 and min(s["z"] for s in samples)>-1500 and
                  max(speeds)>18 and turned>3 and after_braking and min(after_braking)<max(speeds)*.6)
            return finish(None if ok else "Vehicle failed movement/ground checks")
    except Exception:
        finish(traceback.format_exc())

u.EditorPythonScripting.set_keep_python_script_alive(True)
state["handle"] = u.register_slate_post_tick_callback(tick)
level.editor_request_begin_play()
