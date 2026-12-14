# Dust Circuit 0.21.0 for Windows

14 December 2026 · Unreal Engine 5.5 · Win64 Shipping

## Driving with boost

Hold **Shift** or **L3** while accelerating. Release to save charge. A full tank lasts 2.3 seconds. Driving refills the tank, controlled slides earn extra charge and a fresh supply box adds up to 15 points. Empty tanks unlock at 25%.

[Exhaust and dashboard](boost60/boosting.jpg) · [Recharging](boost60/recharge.jpg) · [Handbrake slide](boost60/drift.jpg)

The automated test launched the buggy on the Tidebreak Port freight road at 30.2 km/h and sampled its speed about 1.2 seconds later. The two fixed simulation rates check input timing. They do not measure graphics performance.

| Simulation | Throttle | Shift | Drift charge gained | L3 empty lock and recovery |
| --- | ---: | ---: | ---: | --- |
| [30 Hz](boost30/boost.json) | 59.5 km/h | 78.1 km/h | 14.5 points | Passed |
| [60 Hz](boost60/boost.json) | 59.3 km/h | 78.8 km/h | 14.7 points | Passed |

An early test found a boost pulse when coming out of a handbrake slide. The final build waits for the rear tires to regain grip. Neither final drift trial spent any charge. Both tests used simulated controls, including the controller button.

## Full matches

The packaged game ran offscreen at 1920 × 1080 using DirectX 12 and the Performance preset. Two workers used up to 3× simulation speed. Each match started with ten drivers, checked 49 road routes and ended with one team or solo driver standing. Every driver’s boost balance reconciled with recorded spending and recharge. The first seat used scripted driving inputs. Bot numbers below cover the other nine seats.

| District and match data | Mode | Game time | Winner | Bot boost time | Tree and rock hits per bot km in 0.20 | In 0.21 |
| --- | --- | ---: | --- | ---: | ---: | ---: |
| [Cinder Basin](matches/CinderBasin-solo-28700/match.json) | Solo | [3m 00s](matches/CinderBasin-solo-28700/result.jpg) | Jackal | 24.4 s | 0.13 | 1.60 |
| [Whiteout Relay](matches/WhiteoutRelay-duos-28801/match.json) | Duos | [2m 25s](matches/WhiteoutRelay-duos-28801/result.jpg) | Redline | 30.8 s | 6.42 | 1.20 |
| [Tidebreak Port](matches/TidebreakPort-5v5-28902/match.json) | 5v5 | [1m 20s](matches/TidebreakPort-5v5-28902/result.jpg) | Dust Devil | 16.2 s | 0.00 | 0.00 |
| [Ember Caldera](matches/EmberCaldera-solo-29000/match.json) | Solo | [1m 45s](matches/EmberCaldera-solo-29000/result.jpg) | Redline | 18.8 s | 1.08 | 2.49 |
| [Granite Pass](matches/Terrain001-duos-29101/match.json) | Duos | [3m 03s](matches/Terrain001-duos-29101/result.jpg) | Sidewinder | 8.4 s | 2.03 | 0.55 |
| [Slate Highlands](matches/Terrain002-duos-29201/match.json) | Duos | [2m 02s](matches/Terrain002-duos-29201/result.jpg) | Redline | 18.3 s | 0.36 | 2.24 |
| [Osmic Rally](matches/OsmicRally-duos-29301/match.json) | Duos | [2m 10s](matches/OsmicRally-duos-29301/result.jpg) | Switchback | 18.1 s | 0.00 | 0.40 |
| [Pavel Circuit](matches/SmallCircuit-5v5-29402/match.json) | 5v5 | [1m 00s](matches/SmallCircuit-5v5-29402/result.jpg) | Rig 07 | 5.4 s | 0.00 | 0.00 |

[Match index](matches/suite.json) · [Handling trials](handling.json) · [Collision and repair trials](collisions.json)

## Bot navigation

Bots check the space ahead and nearby traffic before accelerating. On Whiteout Relay they prefer roads when moving between objectives or away from the storm. The comparison uses the same map, mode and random seed from the [previous build](../pc-0.20/PLAYTEST.md). The rate divides the bots’ total tree and rock contacts by their combined distance in kilometres. It counts repeated contacts and broken trees.

Three follow-up runs repeated the same seeds at 1280 × 720. Physics timing, collisions and bot choices can change a match even with the seed held constant.

| Follow-up | Contacts per bot km | Game time | Teams left |
| --- | ---: | ---: | ---: |
| [Cinder Basin](followup/CinderBasin.json) | 0.61 | 126.0 s | 1 |
| [Whiteout Relay](followup/WhiteoutRelay.json) | 1.50 | 166.4 s | 1 |
| [Slate Highlands](followup/Terrain002.json) | 0.39 | 79.5 s | 1 |

Whiteout Relay and Granite Pass recorded fewer contacts per kilometre in the main run. Cinder Basin, Slate Highlands, Ember Caldera and Osmic Rally recorded more. One match per map in the main run is too small a sample to claim a general improvement in obstacle avoidance.

## Host and guest

Two processes on this PC completed [Tidebreak Port Duos](network.json). The host recorded 2.13 seconds of guest boost and 92.6 points spent. The guest saw boost and the squad rally. Both agreed on the winner and their final match clocks differed by 0.003 seconds. This was a loopback test. Internet latency, packet loss and separate PCs were outside its scope.

## Build checks

The [Shipping archive check](package.json) verified all 47 files in the packaged Windows folder. The [Development archive check](development-package.json) verified all 57 files. The [source audit](source-audit.json) resolved every checked content binding.

Shipping ZIP SHA-256  `ce3d89f30710a1768b5af74c0b09deab5b5570ae9ad23f33e0a3d923fb097135`
