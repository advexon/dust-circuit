# Producing the Windows build

Open `unreal/DustCircuit/DustCircuit.uproject` with Unreal Engine 5.5.1. The editable production branch is `production/visual-overhaul`. The game and editor have separate targets. Run the following commands in PowerShell from `unreal/DustCircuit`.

```powershell
$engine = 'D:/Program Files/Epic Games/UE_5.5'
./Tools/package-windows.ps1 -EngineRoot $engine -ReleaseName Dust-Circuit-PC-0262 -Configuration Shipping
./Tools/package-windows.ps1 -EngineRoot $engine -ReleaseName Dust-Circuit-PC-0262-Development -Configuration Development
```

Build the configurations sequentially because UAT uses the same staging directory. The script cooks the eight levels and their runtime content, stages IoStore and the UE prerequisites, includes player instructions and credits, and creates a portable ZIP. The Shipping launcher handles DX12 startup and its DX11 retry. The Development build uses Epic's bootstrap executable. Both run from the extracted Windows directory.

## Rebuild the four open districts

`Tools/Production/author_spectacle26.py` adds the landmarks, ground layers, skies and lighting to Cinder Basin, Whiteout Relay, Tidebreak Port and Ember Caldera. It can be run again on its own output. Build the editor target first, because the shoreline material is finished by the `Circuit.BindShoreline` console command in the game module. Run `bake_fissures.py` and `bake_skylights.py` with the system Python, then run the authoring script in the Unreal Python commandlet. The palettes live in `LOOK` in the authoring script. Bake the skylights again after changing them. Set `DUST_SPECTACLE` to a level name to limit the pass to one district. The log ends with `SPECTACLE26_COMPLETE`.

## Redraw the navigation charts

Each district has a detailed `Atlas` chart for the minimap and a simplified `Overview` for the full map, menu map and replay. Run `Tools/Production/survey_districts.py` in the Unreal Python commandlet to record the scenery in the shipping maps (add `-OnlyCinderBasin` to limit it to one). Run `bake_minimap_charts.py` with the system Python, which needs `Saved/T_Fissures.png` from `bake_fissures.py`. Then run `import_minimap_charts.py` in the commandlet. Add `--overview-only` to skip the detailed charts. Colours live in `STYLE` in the bake script. The game redraws roads as shapes, so keep `RoadInk` in `CircuitMapInk.h` in step with them. `bake_district_atlases.py` still writes the road and landmark tables, and its older photographic charts are no longer used.

## Reproduce gameplay and profiling evidence

The playtests use private user directories. The regression runner launches the actual Unreal executable, drives the simulation through real controls and validates the completed match reports. It can run multiple matches concurrently for functionality. Use an isolated real-time match for performance. The Python checks use Pillow and the resource sampler requires psutil. On NVIDIA systems the sampler also uses nvidia-smi.

```powershell
$game = '../../release/Dust-Circuit-PC-0262/Windows/DustCircuit.exe'
$dev = '../../release/Dust-Circuit-PC-0262-Development/Windows/DustCircuit/Binaries/Win64/DustCircuit.exe'
python Tools/Production/audit_sources.py ../../output/pc-0.26.2/source-audit.json
python Tools/playtest-look.py --exe $game --venue 0 1 2 3 4 5 6 7
python Tools/playtest-matrix.py --exe $game --output Saved/TestMatrix --workers 4
python Tools/playtest-practice.py --exe $game --click-return --livery 3
python Tools/playtest-handling.py --exe $game --fixed-hz 30
python Tools/playtest-loot.py --exe $game --output ../../output/pc-0.26.2/loot30 --fixed-hz 30
python Tools/playtest-loot.py --exe $game --output ../../output/pc-0.26.2/loot60 --fixed-hz 60
python Tools/playtest-boost.py --exe $game --output ../../output/pc-0.26.2/boost30 --fixed-hz 30
python Tools/playtest-boost.py --exe $game --output ../../output/pc-0.26.2/boost60 --fixed-hz 60
python Tools/playtest-collisions.py --exe $game
python Tools/playtest-scenery.py --exe $game --output ../../output/pc-0.26.2/impacts --fixed-hz 60 --workers 1
python Tools/playtest-starts.py --exe $game --output ../../output/pc-0.26.2/starts
python Tools/playtest-matrix.py --exe $game --output ../../output/pc-0.26.2/matches --representative --workers 2
python Tools/playtest-driving-audio.py --exe $game --output ../../output/pc-0.26.2/driving-audio
python Tools/playtest-armory.py --exe $game
python Tools/Production/check_graphics_menu.py $game ../../output/pc-0.26.2/quality/tiers.json
python Tools/Production/benchmark_windows.py $game ../../output/pc-0.26.2/after
python Tools/Production/profile_windows.py $dev ../../output/pc-0.26.2/profiling D:/DustCircuit-Production
python Tools/record-windows-take.py --exe $game --take menu --output ../../output/pc-0.26.2/media/menu
python Tools/playtest-liveries.py --exe $game
python Tools/playtest-liveries.py --exe $game --inspect
python Tools/playtest-player-settings.py --exe $game
python Tools/playtest-network.py --exe $game --arena TidebreakPort --mode duos --seed 91431 --verify-squad --verify-boost --verify-liveries --verify-menu --width 1280 --height 720
python Tools/Production/verify_distribution.py ../../release/Dust-Circuit-PC-0262/Windows ../../release/Dust-Circuit-PC-0262-Windows.zip ../../output/pc-0.26.2/package.json
```

The loot test drives through fresh supplies and two eliminated vehicles on the Tidebreak freight road. It checks that a full rack stays unchanged, both boxes in a pair break, the hull stays intact and the occupied restock waits. Use the grid-loading captures and Saved/LoadingFrames.txt in each test profile to check deployment and movie player animation.

Each match report includes the XP award. The regression runner recomputes it from the placement, eliminations, damage and crates in the report and compares the saved career file. The player settings test also drives the leave and quit prompts with keyboard and controller input. Set `dust.ShadowContrast` to 1 in a Development build to compare the shade lift with the authored lighting.

Use a fresh matrix output directory after recompilation. The resume index compares the build signature before accepting stored results.

## Boost and traffic checks

The driving test repeats a rolling start on Tidebreak Port with throttle alone and with Shift. The next pass presses the left stick with a quarter tank and checks that empty charge locks the boost until the tank refills to 25%. A final handbrake turn checks the drift bonus and verifies that the buggy cannot boost while sliding under the handbrake. The match report accounts for charge consumed and earned separately from ordinary driving, drifting and supply boxes.

For the network test, the guest sends its boost request in the steering packet. The host owns wheel contact, speed, charge and thrust. The test checks that the guest sees the active state and the reduced charge while the host logs the same driver's use.

## Collision regression

The scenery check selects a mature tree, a rock and a sapling with a clear approach on each course. It drives the same buggy into the same sapling twice, restoring its hull before the faster attempt. Each run checks the contact, damage, rendered particles and clearance through the original position. A successful break requires both a clear collision trace and the centre of the buggy to pass through. The isolated 60 Hz simulation step applies only to these private profiles.

The fitted capsule radius must be at most 17.5 cm and the tree height at most 8.1 m after scaling. Snapping requires 14.5 m/s along the impact normal. The host clears one instance in place so other indices remain stable for collision queries and network clients. The broken base stays for the round. Loose foliage and the falling crown are cosmetic.

## District finishing pass

Use the editor Python commandlet after importing the base districts, downloaded courses, depot and terrain grain. The checked-in levels already include these changes. Rebuild lighting before the industrial dressing so that both layers retain their own tags. Save work in the editor before regenerating shared assets.

```powershell
$project = (Get-Item DustCircuit.uproject).FullName
$cmd = Join-Path $engine 'Engine/Binaries/Win64/UnrealEditor-Cmd.exe'
function Invoke-DistrictAuthoring([string]$file) {
    $path = (Get-Item $file).FullName
    & $cmd $project -run=PythonScript "-script=$path" -unattended -NoSplash -nosound -nop4 -nullrhi
    if ($LASTEXITCODE) { throw "Failed to run $file" }
}
python Tools/Production/bake_rally_lines.py
Invoke-DistrictAuthoring Tools/Production/author_industrial_surfaces.py
Invoke-DistrictAuthoring Tools/Production/author_district_light.py
$env:DUST_TRIM_ALL = '1'
Invoke-DistrictAuthoring Tools/DepotArt/industrial_detail.py
Invoke-DistrictAuthoring Tools/Production/author_vehicle_trim.py
# Only when rebuilding from the licensed source meshes staged by prepare_vehicle_weapons.py
Invoke-DistrictAuthoring Tools/import_vehicle_weapons.py
Invoke-DistrictAuthoring Tools/Production/finish_palette.py
node Tools/Production/grow_sprays.mjs
if ($LASTEXITCODE) { throw "Foliage atlas generation failed" }
Invoke-DistrictAuthoring Tools/Production/author_verges.py
Invoke-DistrictAuthoring Tools/Production/author_conifers.py
node Tools/Production/grow_broadleaf.mjs
node Tools/Production/grow_meadow.mjs
Invoke-DistrictAuthoring Tools/Production/bake_habitat.py
Invoke-DistrictAuthoring Tools/Production/author_landscape.py
Invoke-DistrictAuthoring Tools/Production/solid_scenery.py
python Tools/Production/bake_weather_field.py
if ($LASTEXITCODE) { throw "Weather texture bake failed" }
Invoke-DistrictAuthoring Tools/Production/author_visual23.py
Invoke-DistrictAuthoring Tools/Production/author_rally_finish.py
Invoke-DistrictAuthoring Tools/DepotArt/inventory_depot.py
python Tools/Production/build_asset_registry.py
```

For the 0.23 lighting and material pass, run the weather bake with NumPy, SciPy and Pillow in the external Python environment. It writes tileable cloud and rock data to `Saved/T_WeatherField.png` and `Saved/T_Scree.png`. The visual commandlet imports both as linear masks, builds the eight sky materials and six ridge materials, layers the ground and vegetation and saves the eight district levels. Look for eight `PC023 Lit` entries and `OPTICS_COMPLETE`. The rally finish pass preserves existing livery parameters and changes four material instance parents. Check for two `RALLY_FINISH_READY` entries. Run these steps after any older authors that rebuild the base materials or lights. Existing ground and leaf layers and existing rally parents are reused to prevent stacking the effect.

The lighting pass uses the generated Saved/DistrictExpansion/layouts.json from Tools/DownloadedMaps/bake_routes.py. The industrial detail pass uses the four original route graphs in Source/DustCircuit/DistrictRoads.inl. Setting DUST_TRIM_REUSE to 1 reuses baked geometry and checks its triangle counts. Inspect the commandlet logs for WORLD_SHADER_COMPLETE, LIGHTING_VERIFIED and TRIM_VERIFIED. The Windows package verifier checks the new crate shader, surfaces and all detail mesh names.

The scenery pass replaces the actors tagged `CircuitScenery16` and fits them to terrain triangles. The final conifer pass reuses their anchors and adds saplings, grass and shrubs under the Osmic Rally canopy. It reopens the five wooded districts and checks the mesh selections, four detail levels, placement counts and disabled collision on the decorative vegetation. Look for `SCENERY_VERIFIED` and `CANOPIES_VERIFIED`. Compare `Saved/PC017-conifers.json` with the [tree inventory](../output/pc-0.17/conifers.json). Check the mountain starts from both the chase camera and the hood.

The packaged game uses the checked-in assets. Regenerating just the forest on existing districts requires only the Node atlas generator and the conifer commandlet with `Saved/DistrictExpansion/layouts.json` available. The mounted equipment importer expects the existing licensed game art in `Saved/Authoring/armory`. See [Armory credits](../assets/weapon-art/CREDITS.txt) for the underlying art.

## Landscape layers

Compile the Editor target before the landscape pass so the native `CircuitPlanting` actor and editor wind binding are available. Generate the two circuit distance fields before building the materials. The ground commandlet can be used on its own for a surface-only update. The habitat commandlet builds the grass clumps and two mountain ranges. The landscape commandlet uses `DistrictGround` triangles for slope and elevation, avoiding safety planes, roads, starting grids and key site footprints. It also builds the broadleaf trees and roadside gates. Use `-ReusePlanting` only after those meshes have been generated.

The landscape commandlet replaces its own `CircuitLand18` actors and reopens all eight levels. Check for `CANOPY_WIND_BOUND` when rebuilding foliage and `LANDSCAPE_VERIFIED` when placing it. Compare `Saved/PC018-landscape.json` with the [placement inventory](../output/pc-0.18/landscape.json). The two mountains are independent of the drivable ground. Run `solid_scenery.py` last after changing trees, stones or planting. It fits capsules to trunks and convex hulls to the new stones, restores world-static blocking on visible trees and rocks, disables retired tree anchors, then reloads all levels and checks the saved collision settings. Pass `-VerifyOnly` to check existing levels without rewriting them. The output is `Saved/PC019-solids.json`. Grass, flowers and the new road markers stay decorative.

The packaged `-CircuitSceneryCheck` test uses real planted trees and outcrops on each course. For each impact, the driver must make contact, lose hull and stay on the approach side of the obstacle face. The match reports record detour and brake decisions separately from physical contacts. A driver can make multiple decisions during one pass.

## Workshop portraits

Build DustCircuitEditor after changing the showroom code. Run this after finishing the buggy materials and trim. The renderer produces five 1920 × 1056 studio frames. The importer copies the frames into the vehicle art folder and updates the fallback briefing textures. All presets now use a live camera once the selected finish is ready. Low and Medium reuse the last frame while idle.

```powershell
& $cmd $project -game -CircuitBakeLiveries -RenderOffScreen -windowed -ForceRes -ResX=1920 -ResY=1080 -NoSound -unattended -NoSplash -d3d12
if ($LASTEXITCODE) { throw "Workshop render failed" }
Invoke-DistrictAuthoring Tools/import_garage_plate.py
```

## Art and audio sources

Rebuild the four expanded district cards from [the original illustrations](../assets/briefing) with `Tools/import_district_atlases.py -CircuitExpandedBriefings` in Unreal Editor. [Card sources and art direction](../output/pc-0.14/garage/district-art.json)

Run `Tools/Production/author_match_cues.py` with Unreal Python, `-AllowCommandletAudio` and `-AudioMixer` to regenerate the countdown, start, warning and two result sounds. Each local player uses the match stage and zone clock to schedule cues.

The engine and tire loops are generated from the project's [powertrain and tire synthesis sources](../assets/driving-audio). The gameplay mix follows the Chaos vehicle engine and wheel contacts. The packaging check verifies all nine driving SoundWaves.

- The depot's editable Blender scene, packed surface sources and export pipeline live in [assets/depot](../assets/depot) and [Tools/DepotArt](../unreal/DustCircuit/Tools/DepotArt). The visual shells and ground overlays use separate render meshes. The original level actors supply the workshop collision. A per-map snapshot checks their transforms and collision profiles.
- [Fleet plate art](../assets/vehicle-art) and [weapon finishes](../assets/weapon-art) use shared materials. The [production tools](../unreal/DustCircuit/Tools/Production) generate the 2048×1024 numbered plate sheet and 512×512 linear detail mask. Unreal imports them through its editor API. The equipped weapon assets retain artist sockets, tint regions and the recoil material path.
- [Soundscape sources](../assets/soundscape) contain district ambience, UI cues and the original briefing theme. The [gameplay music credit](../assets/soundscape/MUSIC-CREDITS.txt) and [race effects credits](../assets/race-audio/CREDITS.txt) ship with the Windows build. Run the sound importer through Unreal Editor Python with commandlet audio enabled. Set `DUST_SOUND_ASSETS` to a space-separated list to rebuild selected cues.
- Use [the package index](ASSET_INVENTORY.csv) to find native asset paths and metrics and [the license registry](ASSET_REGISTRY.csv) for acquisition and use conditions. Keep source models, texture masters and licensed marketplace originals in the production tree. The package verifier compares every distributed file and lists the cooked assets inside Unreal's containers.

[Production audit and backup](PROJECT_AUDIT.md) · [Art direction](VISUAL_OVERHAUL_PLAN.md) · [Performance report](PERFORMANCE_BASELINE.md) · [Quality scorecard](QUALITY_SCORECARD.md)
