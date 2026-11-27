# Cinder Valley transit service

The **Bus route** button on the solo briefing opens a local, three-stop driving shift in Cinder Basin. The player starts as the adult operator beside fleet coach 07. The route uses the visible quarry road and three surveyed service bays. Open the front doors, walk up, board, close the doors and drive. Pull within 8.5 m of each marker and slow below 1.8 km/h. Hold the doors fully open for 1.25 seconds to register the stop. The final stop completes the shift. Returning to the briefing restores the district, match format and tactical pin.

| On foot | Control |
| --- | --- |
| Walk or sprint | WASD, hold Left Shift |
| Look or jump | Mouse, Space |
| Board through the stopped open doorway | F |
| Operate a nearby entrance | E |
| Return to briefing | M |

| Driving | Control |
| --- | --- |
| Accelerate, brake or steer | W, S or Space, A/D |
| Open or close folding doors | E |
| Exit into a clear area beside the open doorway | F |
| Switch chase view and cab | Tab |
| Look around | Right mouse drag |
| Headlamps, wipers, left and right indicators | L, V, Z, X |
| Return to briefing | M |

Xbox-style pads use the left stick for walking/steering, right stick for looking, triggers for driving/braking, X for doors, Y to board, B for the camera, A for jumping and View to leave. Cab instruments, steering wheel, throttle and brake pedals, road wheels, entry linkages, stop arm, wipers, head/turn/brake lights and a reverse-facing video mirror follow vehicle state. The handbrake and traction interlock engage while the doors are open. The mirror renders only when occupied in cab view and scales its resolution and update interval with graphics quality.

## Art and physics

The exterior starts from Grab3D's commercially reusable CC0 School Bus. Seventeen independent UE mesh assemblies provide 75,594 LOD0 triangles after adapting the model. The body LODs contain 53,868, 33,399 and 16,699 triangles. The Blender project has window cutouts, glazing, paired padded seats and frames, seatbelts, grab rails, tread steps, roof and aisle framing, dashboard, instrument markings, independent pedals, animated doors, wipers and original Cinder Valley fleet lettering. The paint has the publisher's 2K color, tangent normal and packed roughness/metalness atlas. See the source CSV for all assets.

On the lower two shadow-quality settings, one instanced material supplies soft contact shading below the four tires and three underfloor sections. The seven patches are positioned on the actual terrain plane. Clearance and camera distance fade the effect. The shader receives per-instance strength and uses a radial falloff. On higher shadow-quality settings the vehicle uses the project lighting directly.

The bus uses four native Chaos Vehicle wheel stations, a six-speed automatic gearbox, rear-wheel drive, a 7.1-tonne vehicle mass and an independently sized coach collision body. The adult uses a 53-bone MakeHuman-derived rig with skin, hair, eyes, work shirt, jeans and boots. Its authoring FBX uses metre units. The visible mesh is scaled 100× in Unreal, producing a 167.6 cm operator. Its 37,794 source triangles include garments and facial geometry. Native sequences cover walking, running, standing idle, looking around, jumping, landing and a custom seated operating pose.

## Editing and rebuilding

Editable scenes are in `assets/transit/CinderValley_Coach.blend` and `assets/transit/CinderValley_Operator.blend`. The rigs and original surface detail remain editable in Blender. Complete attribution is in `assets/transit/CREDITS.txt` and `docs/transit-sources.csv`. All source URLs and SHA-256 fingerprints are pinned in `assets/transit/source-files.json`. Run these from `unreal/DustCircuit` with Blender 4.5 LTS and Unreal Engine 5.5.1. `SOURCE` denotes a local download folder.

```text
python Tools/Transit/fetch_sources.py SOURCE
blender -b -P Tools/Transit/author_coach.py -- SOURCE Saved/Authoring/transit ../../assets/transit/CinderValley_Coach.blend
blender -b -P Tools/Transit/author_operator.py -- SOURCE/person Saved/Authoring/transit ../../assets/transit/CinderValley_Operator.blend
python Tools/Transit/operator_surfaces.py SOURCE/person Saved/Authoring/transit
UnrealEditor-Cmd.exe DustCircuit.uproject -run=pythonscript -script=Tools/Transit/import_transit.py -d3d11 -unattended
UnrealEditor-Cmd.exe DustCircuit.uproject -run=pythonscript -script=Tools/Transit/import_motion.py -d3d11 -unattended
UnrealEditor-Cmd.exe DustCircuit.uproject -run=pythonscript -script=Tools/Transit/finalize_operator.py -d3d11 -unattended
UnrealEditor-Cmd.exe DustCircuit.uproject -run=pythonscript -script=Tools/Transit/create_contact_material.py -d3d11 -unattended
```

The source pack and the generated native assets cover one adult and one local service shift. Passenger boarding, facial dialogue, finger IK and a multiplayer bus service remain outside this slice. Boarding interpolates an animated walk through the door. The driver's seated pose is authored and the steering and pedal linkages are animated separately. Exterior mirrors on the mesh are fixed surfaces. A budgeted rear-view display in cab mode supplies the live mirror view.

## Checking the shift

Launch the game with `-CircuitTransitCheck` and a fresh `-UserDir` to select the actual menu hitbox, walk, board, drive the route with the Chaos vehicle controls, dismount and return. Add `-CircuitTransitFilm` to allow longer camera holds for capture. A run writes five native viewport PNGs and `transit.json` under the selected profile's `Saved/Playtests/Transit` folder. The report includes the movement-component odometer, speed, serviced stops, door cycles, camera changes and restoration of the original menu selection.

In the Windows Shipping executable, a 1920 × 1080 DirectX 11 run finished all three stops in 37.74 simulation seconds. It recorded a 30.45 km/h peak, 141.19 m on the odometer, 3.45 m of walking, one boarding, one dismount, four door openings and two camera switches. All five screenshots and the machine-readable result are in `output/pc-0.10/transit`. The test restored the initial district configuration on returning to the briefing. The packaged before-and-after contact image and measured brightness values are saved beside the route evidence. A separate native wheel survey intersected each fitted tread with the measured road plane at the depot and terminus. The largest clearance across all eight samples was 0.83 cm.
