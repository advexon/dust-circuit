"""Make the buggy's automatic upshift attainable within its 5,000 RPM rev range."""
import unreal

def read(path):
    blue = unreal.EditorAssetLibrary.load_asset(path)
    cdo = unreal.get_default_object(blue.generated_class())
    drive = cdo.get_component_by_class(unreal.ChaosWheeledVehicleMovementComponent)
    assert drive.get_outer() == cdo, drive.get_path_name()
    engine = drive.get_editor_property("engine_setup")
    gearbox = drive.get_editor_property("transmission_setup")
    return blue, drive, engine, gearbox

buggy = "/Game/VehicleTemplate/Blueprints/OffroadCar/OffroadCar_Pawn"
base = "/Game/VehicleTemplate/Blueprints/VehicleAdvPawn"
blue, drive, engine, gearbox = read(buggy)
upshift_rpm = 4300.0
redline = engine.get_editor_property("max_rpm")
ratios = list(gearbox.get_editor_property("forward_gear_ratios"))
downshift_rpm = gearbox.get_editor_property("change_down_rpm")
assert redline == 5000 and 0 < downshift_rpm < upshift_rpm < redline
assert gearbox.get_editor_property("use_automatic_gears") and len(ratios) >= 2, ratios
assert all(0 < higher < lower for lower, higher in zip(ratios, ratios[1:])), ratios
# The slowest post-shift engine speed must still sit above the downshift gate.
assert min(upshift_rpm * higher / lower for lower, higher in zip(ratios, ratios[1:])) > downshift_rpm
before = gearbox.get_editor_property("change_up_rpm")
if before != upshift_rpm:
    blue.modify()
    drive.modify()
    gearbox.set_editor_property("change_up_rpm", upshift_rpm)
    drive.set_editor_property("transmission_setup", gearbox)
    unreal.BlueprintEditorLibrary.compile_blueprint(blue)
    assert read(buggy)[3].get_editor_property("change_up_rpm") == upshift_rpm
    assert unreal.EditorAssetLibrary.save_loaded_asset(blue, only_if_is_dirty=False)

assert read(base)[3].get_editor_property("change_up_rpm") == 6000.0
unreal.log(f"DUST_GEARBOX prior={before} upshift={upshift_rpm} redline={redline} downshift={downshift_rpm} ratios={ratios} parent_unchanged=true")
