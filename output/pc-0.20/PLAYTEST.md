# Dust Circuit 0.20.0 • Windows playtest

The packaged Windows game completed eight automated matches, 32 scenery impacts and eight crash trials. [Open the impact gallery](gallery.html) to compare the low-speed hit, break, landing, mature tree and rock on each course.

## Trees and rocks

A sapling can break when its fitted trunk radius is at most 17.5 cm, its height is at most 8.1 m and the impact speed toward the trunk reaches 52.2 km/h. The speedometer can show more in a glancing hit. A clean break costs up to 10 hull points. The jagged stump remains passable for the round. Fallen branches settle, then clear away over eight seconds.

Each row uses the same sapling twice. At low speed it held the buggy back. At high speed the test confirmed a single break, a rendered falling crown, debris, a clear trace through the original trunk and a buggy that travelled beyond it. Mature trees and rocks blocked the vehicle. The linked images show the physical tests.

| Course | Slow hit km/h | Break km/h | Mature tree HP lost | Rock HP lost | Past trunk (m) |
|---|---:|---:|---:|---:|---:|
| [Cinder Basin](impacts/CinderBasin.json) | [30.0](impacts/CinderBasin-sapling.jpg) | [78.8](impacts/CinderBasin-break.jpg) | [32.2](impacts/CinderBasin-tree.jpg) | [29.9](impacts/CinderBasin-rock.jpg) | [13.2](impacts/CinderBasin-fallen.jpg) |
| [Whiteout Relay](impacts/WhiteoutRelay.json) | [26.1](impacts/WhiteoutRelay-sapling.jpg) | [75.1](impacts/WhiteoutRelay-break.jpg) | [33.1](impacts/WhiteoutRelay-tree.jpg) | [31.4](impacts/WhiteoutRelay-rock.jpg) | [13.4](impacts/WhiteoutRelay-fallen.jpg) |
| [Tidebreak Port](impacts/TidebreakPort.json) | [27.2](impacts/TidebreakPort-sapling.jpg) | [76.0](impacts/TidebreakPort-break.jpg) | [32.7](impacts/TidebreakPort-tree.jpg) | [17.3](impacts/TidebreakPort-rock.jpg) | [14.5](impacts/TidebreakPort-fallen.jpg) |
| [Ember Caldera](impacts/EmberCaldera.json) | [28.0](impacts/EmberCaldera-sapling.jpg) | [76.2](impacts/EmberCaldera-break.jpg) | [32.0](impacts/EmberCaldera-tree.jpg) | [29.9](impacts/EmberCaldera-rock.jpg) | [13.7](impacts/EmberCaldera-fallen.jpg) |
| [Granite Pass](impacts/Terrain001.json) | [25.8](impacts/Terrain001-sapling.jpg) | [74.9](impacts/Terrain001-break.jpg) | [32.9](impacts/Terrain001-tree.jpg) | [30.2](impacts/Terrain001-rock.jpg) | [13.1](impacts/Terrain001-fallen.jpg) |
| [Slate Highlands](impacts/Terrain002.json) | [27.6](impacts/Terrain002-sapling.jpg) | [76.1](impacts/Terrain002-break.jpg) | [32.8](impacts/Terrain002-tree.jpg) | [29.6](impacts/Terrain002-rock.jpg) | [10.2](impacts/Terrain002-fallen.jpg) |
| [Osmic Rally](impacts/OsmicRally.json) | [26.9](impacts/OsmicRally-sapling.jpg) | [75.6](impacts/OsmicRally-break.jpg) | [33.5](impacts/OsmicRally-tree.jpg) | [28.9](impacts/OsmicRally-rock.jpg) | [11.0](impacts/OsmicRally-fallen.jpg) |
| [Pavel Circuit](impacts/SmallCircuit.json) | [27.1](impacts/SmallCircuit-sapling.jpg) | [75.9](impacts/SmallCircuit-break.jpg) | [31.8](impacts/SmallCircuit-tree.jpg) | [29.1](impacts/SmallCircuit-rock.jpg) | [12.5](impacts/SmallCircuit-fallen.jpg) |

The initial Osmic Rally test recorded an extra 0.27 hull points of damage after the tree broke, and the later contact displaced its HUD cue. The game now ignores damage below the visible scuff threshold of 0.5. The test records the first hit and the total separately. The final repeat recorded 10.0 for both. An early Cinder Basin frame also missed the falling acacia. The game now prepares the movable tree materials during loading, and a severed trunk slides off one side of the guard.

## Buggy damage

The [eight collision trials](collisions.json) measured 34.6 hull points lost in a direct wall hit and 1.1 in a glancing one. A square ram cost the striking buggy 16.9 and the buggy hit from behind 29.6. Light nudges, convoy contact and the teammate collision caused no hull loss. The repair restored full hull and cleared the front deformation and wear. The last ram produced one knockout and one wreck blast.

[Wall impact](wall_square.jpg) · [Rear impact](ram_square.jpg) · [Damaged body](body-wear.jpg) · [After repair](body-repaired.jpg)

## Full matches

| Course | Format | Duration | Winner | Tree contacts | Trees broken | Rock contacts |
|---|---|---:|---|---:|---:|---:|
| [Cinder Basin](matches/CinderBasin-solo-28700/match.json) | Solo | [1:42](matches/CinderBasin-solo-28700/result.jpg) | Redline | 0 | 0 | 1 |
| [Whiteout Relay](matches/WhiteoutRelay-duos-28801/match.json) | Duos | [2:58](matches/WhiteoutRelay-duos-28801/result.jpg) | Rig 07 | 56 | 0 | 17 |
| [Tidebreak Port](matches/TidebreakPort-5v5-28902/match.json) | 5 vs 5 | [2:34](matches/TidebreakPort-5v5-28902/result.jpg) | Copperhead | 0 | 0 | 0 |
| [Ember Caldera](matches/EmberCaldera-solo-29000/match.json) | Solo | [2:40](matches/EmberCaldera-solo-29000/result.jpg) | Redline | 3 | 0 | 6 |
| [Granite Pass](matches/Terrain001-duos-29101/match.json) | Duos | [2:04](matches/Terrain001-duos-29101/result.jpg) | Sidewinder | 11 | 0 | 3 |
| [Slate Highlands](matches/Terrain002-duos-29201/match.json) | Duos | [1:31](matches/Terrain002-duos-29201/result.jpg) | Redline | 2 | 0 | 0 |
| [Osmic Rally](matches/OsmicRally-duos-29301/match.json) | Duos | [1:47](matches/OsmicRally-duos-29301/result.jpg) | Dust Devil | 0 | 0 | 0 |
| [Pavel Circuit](matches/SmallCircuit-5v5-29402/match.json) | 5 vs 5 | [1:15](matches/SmallCircuit-5v5-29402/result.jpg) | Sidewinder | 0 | 0 | 0 |

The eight match runs recorded 0 sapling breaks during ordinary driving. The controlled impacts above deliberately targeted trees to exercise the break threshold.

The [full matches](matches/suite.json) ran offscreen at 1920 × 1080 on DirectX 12 with the Performance preset and up to 3× simulation speed. Each match tested ten buggies, 49 route pairs, loot accounting, driving, replay and the final result. The [scenery tests](impacts/suite.json) used 1280 × 720 with a fixed 60 Hz simulation step. The separate crash trials used DirectX 11. All used isolated player profiles. These concurrent runs measure functionality. Frame times from them are unsuitable for benchmarking.

The [additional Whiteout Relay Duos match](network.json) used a separate host and guest on this PC. They agreed on the winner and which buggies survived. The test covered a local connection. A two-PC internet test and direct observation of a remote tree break remain unverified.

## Package verification

The [Shipping archive](package.json) and [Development archive](development-package.json) matched their extracted files by SHA-256. The Shipping package contains 47 files and 3,168 cooked container entries. The [source audit](source-audit.json) found no unresolved asset references among the checked bindings.

Shipping ZIP SHA-256 `bcf4bc104c6020e97298b972ebb2cb7f66bde08d62967b372d07772f0c90550f`
