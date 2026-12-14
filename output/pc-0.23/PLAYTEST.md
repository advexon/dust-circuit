# Dust Circuit for Windows 0.23.0

14 December 2026 · [Before and after](compare.html) · [High graphics at 1080p](high/drive.png) · [Garage](garage-high/briefing.png)

## What changed

Every district has revised sunlight, atmospheric perspective and terrain materials. Cloud cover drifts across the sky. The buggy uses new paint and wheel finishes, contact shadows and surface-dependent tire tracks. The garage shows a live model on all presets. The race display groups the tachometer, gear, speed, hull and equipment on the left. The replay and standings share the finish screen.

During review we increased the live garage resolution, broke up the rock and snow on the ridges and corrected a reverse indicator during the countdown. All checks below use the revised Shipping package.

## Eight complete matches

The automated driver played one ten-buggy match per district at 1920 × 1080 on DirectX 12. Low is logged as Performance and uses an 85% scene scale with a display-resolution HUD. All eight finished with one team remaining. Each verified 49 road routes, loading animation, both minimap ranges and replay controls. The time column is in-game seconds. The track column counts segments generated for the watched buggy during the match. Only the newest 176 can be drawn at once and each fades within six seconds.

| District | Mode | Seconds | Winner | Track segments | Captures |
| --- | --- | ---: | --- | ---: | --- |
| Cinder Basin | Solo | 158.6 | Rig 07 | 3,980 | [Drive](matches/CinderBasin-solo-28700/drive.png) · [Garage](matches/CinderBasin-solo-28700/menu.png) · [Finish](matches/CinderBasin-solo-28700/result.jpg) |
| Whiteout Relay | Duos | 130.5 | Sidewinder | 5,829 | [Drive](matches/WhiteoutRelay-duos-28801/drive.png) · [Garage](matches/WhiteoutRelay-duos-28801/menu.png) · [Finish](matches/WhiteoutRelay-duos-28801/result.jpg) |
| Tidebreak Port | 5 vs 5 | 88.4 | Redline | 3,518 | [Drive](matches/TidebreakPort-5v5-28902/drive.png) · [Garage](matches/TidebreakPort-5v5-28902/menu.png) · [Finish](matches/TidebreakPort-5v5-28902/result.jpg) |
| Ember Caldera | Solo | 135.6 | Grit | 6,009 | [Drive](matches/EmberCaldera-solo-29000/drive.png) · [Garage](matches/EmberCaldera-solo-29000/menu.png) · [Finish](matches/EmberCaldera-solo-29000/result.jpg) |
| Granite Pass | Duos | 253.5 | Jackal | 9,191 | [Drive](matches/Terrain001-duos-29101/drive.png) · [Garage](matches/Terrain001-duos-29101/menu.png) · [Finish](matches/Terrain001-duos-29101/result.jpg) |
| Slate Highlands | Duos | 132.1 | Redline | 2,681 | [Drive](matches/Terrain002-duos-29201/drive.png) · [Garage](matches/Terrain002-duos-29201/menu.png) · [Finish](matches/Terrain002-duos-29201/result.jpg) |
| Osmic Rally | Duos | 94.0 | Dust Devil | 3,868 | [Drive](matches/OsmicRally-duos-29301/drive.png) · [Garage](matches/OsmicRally-duos-29301/menu.png) · [Finish](matches/OsmicRally-duos-29301/result.jpg) |
| Pavel Circuit | 5 vs 5 | 85.7 | Sidewinder | 3,551 | [Drive](matches/SmallCircuit-5v5-29402/drive.png) · [Garage](matches/SmallCircuit-5v5-29402/menu.png) · [Finish](matches/SmallCircuit-5v5-29402/result.jpg) |

The driver and bots broke 282 boxes, including 56 with a full inventory. All eight runs generated tire marks (38,627 segments overall). [Match records](matches/suite.json)

A separate [Cinder Basin match](high/match.json) on High finished at native 1080p. [Start](high/horizon.png) · [Driving](high/drive.png) · [Finish](high/result.png)

## Other checks

- Garage inspection passed with both [Low](garage-performance/inspection.png) and [High](garage-high/inspection.png) at 1080p. The tests rotated the camera with controller input and compared the frames. All [five finishes](liveries/liveries.json) survived a drive, damage, repair and relaunch under DirectX 11 at 720p.
- All [five loot cases](loot60/loot.json) and [four boost trials](boost60/boost.json) passed at a fixed 60 Hz, including full inventories, wreck salvage and drifting. [Eight collision trials](collisions.json) and [Driving School](practice.json) also passed.
- The [two-process Duos check](network.json) on Tidebreak Port finished with one winning team. The host and guest agreed on the winner, confirmed the rally and boost checks, and the guest reported zero blocking wrecks.
- Both [Shipping](package.json) and [Development](development-package.json) archives match their extracted folders byte for byte. They include the eight levels and all 18 expected sky, relief and finish assets. The [source audit](source-audit.json) found no unresolved asset references among the checked bindings. The Shipping archive SHA-256 is `c0a9c9a7d53c97da904ec4fd6bd36a41ae60ff64106f71d3c3c81bd990c5522e`.

## Scope

Tests ran offscreen on this Windows PC with an RTX 4070. Matches ran at triple simulation speed with overlapping jobs, so the timing samples are unsuitable for an FPS comparison. The High run logged a 289 ms 99th-percentile frame time on the opening grid during automated capture. A real-time run without capture would be needed to establish how often players see startup hitches. The network test used loopback on one PC. The images in the viewer compare 0.22 and 0.23 using the same map, mode and seed. Movement and loot can differ. Some older props and the underlying vehicle and terrain meshes remain in use.
