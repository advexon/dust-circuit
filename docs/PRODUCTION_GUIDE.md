# Producing the Windows build

Open `unreal/DustCircuit/DustCircuit.uproject` with Unreal Engine 5.5.1. The editable production branch is `production/visual-overhaul`. The game and editor have separate targets. Run the following commands in PowerShell from `unreal/DustCircuit`.

```powershell
$engine = 'D:/Program Files/Epic Games/UE_5.5'
./Tools/package-windows.ps1 -EngineRoot $engine -ReleaseName Dust-Circuit-PC-014 -Configuration Shipping
./Tools/package-windows.ps1 -EngineRoot $engine -ReleaseName Dust-Circuit-PC-014-Development -Configuration Development
```

Build the configurations sequentially because UAT uses the same staging directory. The script cooks the eight levels and their runtime content, stages IoStore and the UE prerequisites, includes player instructions and credits, and creates a portable ZIP. The Shipping launcher handles DX12 startup and its DX11 retry. The Development build uses Epic's bootstrap executable. Both run from the extracted Windows directory.

## Reproduce gameplay and profiling evidence

The playtests use private user directories. The regression runner launches the actual Unreal executable, drives the simulation through real controls and validates the completed match reports. It can run multiple matches concurrently for functionality. Use an isolated real-time match for performance. The Python checks use Pillow and the resource sampler requires psutil. On NVIDIA systems the sampler also uses nvidia-smi.

```powershell
$game = '../../release/Dust-Circuit-PC-014/Windows/DustCircuit.exe'
$dev = '../../release/Dust-Circuit-PC-014-Development/Windows/DustCircuit/Binaries/Win64/DustCircuit.exe'
python Tools/playtest-matrix.py --exe $game --output ../../output/pc-0.14/matches --representative --workers 2
python Tools/playtest-driving-audio.py --exe $game --output ../../output/pc-0.14/driving-audio
python Tools/playtest-armory.py --exe $game
python Tools/playtest-practice.py --exe $game --click-return
python Tools/Production/check_graphics_menu.py $game ../../output/pc-0.14/quality/tiers.json
python Tools/Production/benchmark_windows.py $game ../../output/pc-0.14/after
python Tools/Production/profile_windows.py $dev ../../output/pc-0.14/profiling D:/DustCircuit-Production
python Tools/record-windows-take.py --exe $game --take menu --output ../../output/pc-0.14/media/menu
python Tools/playtest-liveries.py --exe $game
python Tools/playtest-liveries.py --exe $game --inspect
python Tools/playtest-player-settings.py --exe $game
python Tools/playtest-network.py --exe $game --arena TidebreakPort --mode duos --seed 91431 --verify-squad --verify-liveries --width 1280 --height 720
python Tools/Production/verify_distribution.py ../../release/Dust-Circuit-PC-014/Windows ../../release/Dust-Circuit-PC-014-Windows.zip ../../output/pc-0.14/package.json
```

Use a fresh matrix output directory after recompilation. The resume index compares the build signature before accepting stored results.

## Art and audio sources

Rebuild the four expanded district cards from [the original illustrations](../assets/briefing) with `Tools/import_district_atlases.py -CircuitExpandedBriefings` in Unreal Editor. [Card sources and art direction](../output/pc-0.14/garage/district-art.json)

Run `Tools/Production/author_match_cues.py` with Unreal Python, `-AllowCommandletAudio` and `-AudioMixer` to regenerate the countdown, start, warning and two result sounds. Each local player uses the match stage and zone clock to schedule cues.

The engine and tire loops are generated from the project's [powertrain and tire synthesis sources](../assets/driving-audio). The gameplay mix follows the Chaos vehicle engine and wheel contacts. The packaging check verifies all nine driving SoundWaves.

- The depot's editable Blender scene, packed surface sources and export pipeline live in [assets/depot](../assets/depot) and [Tools/DepotArt](../unreal/DustCircuit/Tools/DepotArt). The visual shells and ground overlays use separate render meshes. The original level actors supply the workshop collision. A per-map snapshot checks their transforms and collision profiles.
- [Fleet plate art](../assets/vehicle-art) and [weapon finishes](../assets/weapon-art) use shared materials. The [production tools](../unreal/DustCircuit/Tools/Production) generate the 2048×1024 numbered plate sheet and 512×512 linear detail mask. Unreal imports them through its editor API. The equipped weapon assets retain artist sockets, tint regions and the recoil material path.
- [Soundscape sources](../assets/soundscape) contain district ambience, UI cues and the original briefing theme. The [gameplay music credit](../assets/soundscape/MUSIC-CREDITS.txt) and [race effects credits](../assets/race-audio/CREDITS.txt) ship with the Windows build. Run the sound importer through Unreal Editor Python with commandlet audio enabled. Set `DUST_SOUND_ASSETS` to a space-separated list to rebuild selected cues.
- Use [the package index](ASSET_INVENTORY.csv) to find native asset paths and metrics and [the license registry](ASSET_REGISTRY.csv) for acquisition and use conditions. Keep source models, texture masters and licensed marketplace originals in the production tree. The package verifier compares every distributed file and lists the cooked assets inside Unreal's containers.

[Production audit and backup](PROJECT_AUDIT.md) · [Art direction](VISUAL_OVERHAUL_PLAN.md) · [Performance report](PERFORMANCE_BASELINE.md) · [Quality scorecard](QUALITY_SCORECARD.md)
