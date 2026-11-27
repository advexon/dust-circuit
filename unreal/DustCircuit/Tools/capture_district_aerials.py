"""Bake north-up aerial plates from the playable Unreal levels in a rendering editor running with -ExecutePythonScript."""
from pathlib import Path
import traceback
import unreal as u

project = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
out = project / "Saved/Authoring/districts/aerial"
out.mkdir(parents=True, exist_ok=True)
levels = {"cinder":"CinderBasin", "relay":"WhiteoutRelay", "port":"TidebreakPort", "caldera":"EmberCaldera"}
grid = 4
tile_world = 200000 / grid
def bake():
    for key, level in levels.items():
        world = u.EditorLoadingAndSavingUtils.load_map("/Game/DustCircuit/Districts/Royale/" + level)
        assert world, level
        u.SystemLibrary.execute_console_command(world, "AssetCompilingManager.FinishAllCompilation")
        for _ in range(18):
            yield
        actors = u.get_editor_subsystem(u.EditorActorSubsystem)
        camera = actors.spawn_actor_from_class(u.SceneCapture2D, u.Vector(0,0,26000), u.Rotator(pitch=-90, yaw=0, roll=0), transient=True)
        capture = camera.capture_component2d
        capture.set_editor_property("capture_every_frame", False)
        capture.set_editor_property("capture_on_movement", False)
        capture.set_editor_property("projection_type", u.CameraProjectionMode.ORTHOGRAPHIC)
        capture.set_editor_property("ortho_width", tile_world)
        capture.set_editor_property("capture_source", u.SceneCaptureSource.SCS_SCENE_COLOR_HDR)
        target = u.RenderingLibrary.create_render_target2d(world, 768, 768, u.TextureRenderTargetFormat.RTF_RGBA16F)
        capture.set_editor_property("texture_target", target)
        for row in range(grid):
            for col in range(grid):
                pos = u.Vector(100000-(row+.5)*tile_world, -100000+(col+.5)*tile_world, 26000)
                camera.set_actor_location(pos, False, True)
                yield
                capture.capture_scene()
                yield
                name = f"{key}_{row}_{col}.hdr"
                u.RenderingLibrary.export_render_target(world, target, str(out), name)
                assert (out/name).stat().st_size > 1024, name
        actors.destroy_actor(camera)
        u.log("AERIAL_READY "+key)


def advance(_delta):
    try:
        next(work)
        return
    except StopIteration:
        pass
    except Exception:
        u.log_error(traceback.format_exc())
    u.unregister_slate_post_tick_callback(handle)
    u.EditorPythonScripting.set_keep_python_script_alive(False)


work = bake()
u.EditorPythonScripting.set_keep_python_script_alive(True)
handle = u.register_slate_post_tick_callback(advance)
