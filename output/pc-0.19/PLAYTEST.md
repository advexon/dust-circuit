# Dust Circuit 0.19.0 for Windows

All eight maps completed a ten-buggy match. All 16 controlled impacts stopped the buggy and caused hull damage. The [regular collision tests](collisions.json) also passed, including wall strikes, rams, friendly contact and repair.

## Solid scenery

[Level checks](solids.json) counted 36,902 solid trees and 36,177 solid rock groups. The new planting accounts for 62,724 of those obstacles. The level pass disabled 1,313 hidden tree anchors. Trunks block the chassis while branches and grass allow passage. Wheels can roll over low rubble.

The test driver aimed at a trunk and an outcrop in each packaged map. Each run checked the approach with a sweep, registered a physical hit, checked that the centre of the buggy stayed on the approach side and verified the impact label and hull loss. Speeds in km/h link to the impact frames. The tests sampled two obstacles per map.

| Course | Trees | Rock groups | Tree speed | Rock speed | Hull lost, tree / rock |
|---|---:|---:|---:|---:|---:|
| [Cinder Basin](impacts/CinderBasin.json) | 587 | 4,997 | [58.9](impacts/CinderBasin-tree.jpg) | [59.4](impacts/CinderBasin-rock.jpg) | 27.7 / 28.3 |
| [Whiteout Relay](impacts/WhiteoutRelay.json) | 6,742 | 4,202 | [59.6](impacts/WhiteoutRelay-tree.jpg) | [60.5](impacts/WhiteoutRelay-rock.jpg) | 28.6 / 29.8 |
| [Tidebreak Port](impacts/TidebreakPort.json) | 432 | 1,827 | [59.2](impacts/TidebreakPort-tree.jpg) | [47.4](impacts/TidebreakPort-rock.jpg) | 28.1 / 15.4 |
| [Ember Caldera](impacts/EmberCaldera.json) | 520 | 5,939 | [59.8](impacts/EmberCaldera-tree.jpg) | [59.3](impacts/EmberCaldera-rock.jpg) | 28.8 / 28.3 |
| [Granite Pass](impacts/Terrain001.json) | 11,017 | 8,570 | [59.5](impacts/Terrain001-tree.jpg) | [59.7](impacts/Terrain001-rock.jpg) | 28.4 / 28.7 |
| [Slate Highlands](impacts/Terrain002.json) | 14,050 | 8,800 | [59.4](impacts/Terrain002-tree.jpg) | [59.2](impacts/Terrain002-rock.jpg) | 28.3 / 28.0 |
| [Osmic Rally](impacts/OsmicRally.json) | 1,885 | 998 | [60.0](impacts/OsmicRally-tree.jpg) | [58.6](impacts/OsmicRally-rock.jpg) | 29.1 / 27.4 |
| [Pavel Circuit](impacts/SmallCircuit.json) | 1,669 | 844 | [58.5](impacts/SmallCircuit-tree.jpg) | [58.9](impacts/SmallCircuit-rock.jpg) | 27.2 / 27.7 |

One [earlier Pavel Circuit trial](pavel-repeat.json) stopped the chassis in front of the rock but recorded no damage. Three isolated repeats registered the hit and damage. The final controlled tests used a 60 Hz simulation step in each test profile. An occasional missed damage event at variable frame rates remains possible. The buggy body also briefly disappeared during a development capture on the first hit. The build now prepares damage rendering before the starting countdown. Check the linked captures for the shipping result.

## Bot driving

The two mountain matches exposed repeated recovery attempts near low rubble in the first collision build. A shallower check now follows the slope at bumper height. It also lets a buggy take an open exit when the previous heading remains blocked. Across Granite Pass and Slate Highlands, recovery went from 878 attempts over 11.59 km (75.7 per km) to 26 attempts over 12.05 km (2.2 per km). The same starting seeds and modes were used. Physics and opponent choices still vary between runs. See the [bot comparison](bot-comparison.json).

On Whiteout Relay the bots now favor ploughed roads for long crossings and limit speed when both shoulders narrow. The earlier match recorded 50 scenery contacts over 8.27 km. The repeat recorded 53 scenery contacts over 11.68 km. These are single rounds.

If several quick attempts to reverse fail to free a bot, it can right itself at its current location or move up to 4.5 metres back or 2.7 metres sideways into an open spot. It checks the intervening path, vehicle space and exit. This recovery is for bots. Players keep manual recovery on Backspace.

The table counts nine bots per match. Distance is their combined travel in kilometres. Detours and braking count steering decisions, so a single maneuver can contribute several. The two contact columns count actual contacts, including glancing hits. Bots can still collide.

| Course | Mode | Time | km | Detours | Braking | Recoveries | Trees hit | Rocks hit |
|---|---|---:|---:|---:|---:|---:|---:|---:|
| [Cinder Basin](matches/CinderBasin-solo-28700/match.json) | Solo | [1:30](matches/CinderBasin-solo-28700/result.jpg) | 7.21 | 395 | 126 | 10 | 1 | 6 |
| [Whiteout Relay](matches/WhiteoutRelay-duos-28801/match.json) | Duos | [2:31](matches/WhiteoutRelay-duos-28801/result.jpg) | 11.68 | 1339 | 199 | 44 | 40 | 13 |
| [Tidebreak Port](matches/TidebreakPort-5v5-28902/match.json) | 5v5 | [1:50](matches/TidebreakPort-5v5-28902/result.jpg) | 8.40 | 440 | 74 | 15 | 0 | 3 |
| [Ember Caldera](matches/EmberCaldera-solo-29000/match.json) | Solo | [2:25](matches/EmberCaldera-solo-29000/result.jpg) | 8.31 | 981 | 126 | 20 | 0 | 15 |
| [Granite Pass](matches/Terrain001-duos-29101/match.json) | Duos | [2:40](matches/Terrain001-duos-29101/result.jpg) | 5.42 | 526 | 136 | 9 | 3 | 1 |
| [Slate Highlands](matches/Terrain002-duos-29201/match.json) | Duos | [2:32](matches/Terrain002-duos-29201/result.jpg) | 6.63 | 934 | 294 | 17 | 5 | 1 |
| [Osmic Rally](matches/OsmicRally-duos-29301/match.json) | Duos | [1:52](matches/OsmicRally-duos-29301/result.jpg) | 6.86 | 569 | 21 | 8 | 0 | 0 |
| [Pavel Circuit](matches/SmallCircuit-5v5-29402/match.json) | 5v5 | [1:51](matches/SmallCircuit-5v5-29402/result.jpg) | 5.15 | 581 | 37 | 21 | 0 | 0 |

## Test conditions

[Full matches](matches/suite.json) used isolated profiles and automated Windows inputs with DirectX 12, 1920 × 1080 output, the Performance preset and up to 3× simulation speed. Each map passed 49 route checks, match scoring, loot accounting and results verification. The [impact suite](impacts/suite.json) used 1280 × 720 output. An earlier four-instance run on Cinder Basin dropped below 5 frames per second during accelerated testing and failed its driving checks. The final match pass used up to two concurrent matches, with a separate impact test running alongside. The runs test functionality. They do not establish normal frame rates or internet multiplayer performance.

[Windows package verification](package.json) matched all 47 files to the ZIP. [Source audit](source-audit.json) and [development package verification](development-package.json) are included.
