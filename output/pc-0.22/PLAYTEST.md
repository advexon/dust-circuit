# Dust Circuit 0.22.0 for Windows

14 December 2026 · Unreal Engine 5.5 · Win64 Shipping

## What changed

Crate breakage now depends on contact with a moving buggy. Rack capacity only controls item pickup. All three slots and the current selection stay intact when a full buggy breaks a crate. Fresh supplies can still add up to 15 boost points. Salvage breaks once without giving boost. Wrecked buggies no longer occupy the drop site, and supply boxes wait for the parking space to clear before restocking.

The larger driving map has a camera cone, route arrows, storm guidance and teammate bearings. Amber parcels show supplies and ivory parcels show nearby salvage. Tight groups become a stack. Only spotted rivals appear in coral. Press **Z** on keyboard or **Y** on controller for the wide view. **V** opens the district chart.

[Local view](rounds/Terrain002-duos-29201/minimap-local.jpg) · [Wide view](rounds/Terrain002-duos-29201/minimap-wide.jpg) · [Full map](rounds/Terrain002-duos-29201/atlas.jpg) · [Deployment](rounds/Terrain002-duos-29201/grid-loading-late.jpg)

## Crate and wreck checks

The packaged game drove through seven crates across five Tidebreak Port scenarios at each simulation rate. The runs measured forward speed without resetting it after the rolling start. Both knockout cases drove past the former position of an eliminated buggy. Each destroyed crate produced one effect. The restock check advanced the game clock, verified that an occupied crate site stayed clear and then moved the car away.

| Scenario | Boxes broken per run | Minimum at 30 Hz | Minimum at 60 Hz | Hull remaining |
| --- | ---: | ---: | ---: | ---: |
| Empty rack | 1 | [48.1 km/h](loot30/empty.jpg) | [47.6 km/h](loot60/empty.jpg) | 100% |
| Full rack, consecutive crates | 2 | [43.5 km/h](loot30/full.jpg) | [44.0 km/h](loot60/full.jpg) | 100% |
| One slot free, two crates together | 2 | [43.5 km/h](loot30/last-slot.jpg) | [44.0 km/h](loot60/last-slot.jpg) | 100% |
| Wreck, full rack | 1 | [43.5 km/h](loot30/wreck-full.jpg) | [44.0 km/h](loot60/wreck-full.jpg) | 100% |
| Wreck, free slot | 1 | [43.5 km/h](loot30/wreck-open.jpg) | [44.0 km/h](loot60/wreck-open.jpg) | 100% |

[30 Hz data](loot30/loot.json) · [60 Hz data](loot60/loot.json) · [Driving School](practice.json) · [Collision and repair](collisions.json) · [Boost](boost60/boost.json)

## Complete matches

Each map hosted one automated ten-driver match on the final executable at 1920 × 1080 using DirectX 12 and the Performance preset. All eight finished with one winner or winning team. Of 268 crates broken in these matches, 58 broke with all three slots occupied. That includes 15 boxes dropped by wrecks. Inventory accounting passed for all 80 entrants.

| District | Mode | Game time | Crates | Full rack | Wreck drops broken | Minimap | Loading |
| --- | --- | ---: | ---: | ---: | ---: | --- | --- |
| [Cinder Basin](rounds/CinderBasin-solo-28700/match.json) | Solo | [3m 05s](rounds/CinderBasin-solo-28700/result.jpg) | 19 | 0 | 5 | [Local](rounds/CinderBasin-solo-28700/minimap-local.jpg) · [Wide](rounds/CinderBasin-solo-28700/minimap-wide.jpg) | [Start](rounds/CinderBasin-solo-28700/grid-loading.jpg) · [Later](rounds/CinderBasin-solo-28700/grid-loading-late.jpg) |
| [Whiteout Relay](rounds/WhiteoutRelay-duos-28801/match.json) | Duos | [2m 10s](rounds/WhiteoutRelay-duos-28801/result.jpg) | 25 | 1 | 2 | [Local](rounds/WhiteoutRelay-duos-28801/minimap-local.jpg) · [Wide](rounds/WhiteoutRelay-duos-28801/minimap-wide.jpg) | [Start](rounds/WhiteoutRelay-duos-28801/grid-loading.jpg) · [Later](rounds/WhiteoutRelay-duos-28801/grid-loading-late.jpg) |
| [Tidebreak Port](rounds/TidebreakPort-5v5-28902/match.json) | 5v5 | [1m 56s](rounds/TidebreakPort-5v5-28902/result.jpg) | 27 | 2 | 5 | [Local](rounds/TidebreakPort-5v5-28902/minimap-local.jpg) · [Wide](rounds/TidebreakPort-5v5-28902/minimap-wide.jpg) | [Start](rounds/TidebreakPort-5v5-28902/grid-loading.jpg) · [Later](rounds/TidebreakPort-5v5-28902/grid-loading-late.jpg) |
| [Ember Caldera](rounds/EmberCaldera-solo-29000/match.json) | Solo | [1m 57s](rounds/EmberCaldera-solo-29000/result.jpg) | 23 | 2 | 5 | [Local](rounds/EmberCaldera-solo-29000/minimap-local.jpg) · [Wide](rounds/EmberCaldera-solo-29000/minimap-wide.jpg) | [Start](rounds/EmberCaldera-solo-29000/grid-loading.jpg) · [Later](rounds/EmberCaldera-solo-29000/grid-loading-late.jpg) |
| [Granite Pass](rounds/Terrain001-duos-29101/match.json) | Duos | [2m 25s](rounds/Terrain001-duos-29101/result.jpg) | 41 | 11 | 8 | [Local](rounds/Terrain001-duos-29101/minimap-local.jpg) · [Wide](rounds/Terrain001-duos-29101/minimap-wide.jpg) | [Start](rounds/Terrain001-duos-29101/grid-loading.jpg) · [Later](rounds/Terrain001-duos-29101/grid-loading-late.jpg) |
| [Slate Highlands](rounds/Terrain002-duos-29201/match.json) | Duos | [1m 55s](rounds/Terrain002-duos-29201/result.jpg) | 38 | 8 | 7 | [Local](rounds/Terrain002-duos-29201/minimap-local.jpg) · [Wide](rounds/Terrain002-duos-29201/minimap-wide.jpg) | [Start](rounds/Terrain002-duos-29201/grid-loading.jpg) · [Later](rounds/Terrain002-duos-29201/grid-loading-late.jpg) |
| [Osmic Rally](rounds/OsmicRally-duos-29301/match.json) | Duos | [1m 45s](rounds/OsmicRally-duos-29301/result.jpg) | 47 | 19 | 5 | [Local](rounds/OsmicRally-duos-29301/minimap-local.jpg) · [Wide](rounds/OsmicRally-duos-29301/minimap-wide.jpg) | [Start](rounds/OsmicRally-duos-29301/grid-loading.jpg) · [Later](rounds/OsmicRally-duos-29301/grid-loading-late.jpg) |
| [Pavel Circuit](rounds/SmallCircuit-5v5-29402/match.json) | 5v5 | [1m 10s](rounds/SmallCircuit-5v5-29402/result.jpg) | 48 | 15 | 3 | [Local](rounds/SmallCircuit-5v5-29402/minimap-local.jpg) · [Wide](rounds/SmallCircuit-5v5-29402/minimap-wide.jpg) | [Start](rounds/SmallCircuit-5v5-29402/grid-loading.jpg) · [Later](rounds/SmallCircuit-5v5-29402/grid-loading-late.jpg) |

[Match index](rounds/suite.json) · [Loading animation and minimap checks](screens.json)

The game recorded multiple startup and travel paint calls for each run. A pixel comparison of the moving strip on the deployment screen confirmed motion between two captured frames on every map. A separate comparison checked for visible changes when switching minimap ranges. These tests ran offscreen with accelerated match simulation. They do not establish real-time frame rates or benchmark other PCs.

## Multiplayer

Two processes on this PC completed [Tidebreak Port Duos](network.json). The guest resolved 8 wrecked vehicles. None still had actor or chassis collision enabled at the end of the round. The host and guest agreed on the winner, the guest’s crate count and the last surviving team. The guest also saw the squad rally and boost. Internet conditions and separate PCs remain untested.

## Package verification

The [Shipping archive](package.json) matched all 47 files in the Windows package and the tested copy. The [Development archive](development-package.json) matched all 57 files in its folder. The [source audit](source-audit.json) resolved all checked content bindings.

Shipping ZIP SHA-256  `431a949538a1e4ff93c45c93f3c927bd9e1c7e0993bb8ad5252adef70b564f84`
