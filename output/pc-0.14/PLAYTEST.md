# Dust Circuit on Windows · 0.14.0

[Play on this PC](../../release/Dust-Circuit-PC/Windows/DustCircuit.exe) · [Portable ZIP](../../release/Dust-Circuit-PC-014-Windows.zip) · [Controls](../../unreal/DustCircuit/Tools/WINDOWS-QUICKSTART.txt) · [Build and test instructions](../../docs/PRODUCTION_GUIDE.md)

## What changed

The [garage](garage/briefing.png) puts the eight districts, map, mode, paint and deploy controls on one screen. On High or above, drag across the car or move the right stick to [inspect the bodywork](garage/inspection.png). Lower presets use static portraits. Four [original AI-generated illustrations](garage/district-art.json) replace terrain thumbnails. These are menu art. The driving captures below show actual game rendering.

The dashboard shows heading, the next safe direction and distance, squad health and range, and clearer item slots. The countdown, start, storm warning and two possible finishes have separate sound cues. Snow, airborne grit and ash distinguish Whiteout Relay, Cinder Basin and Ember Caldera.

The race report shows the finishing order and traces the drive on a map. Press **R** or **controller X** to play at 8× or pause. Jump ten seconds with the arrows or D-pad, or click the timeline. The replay is available after the match until you leave the report. It starts at local entry and stores map positions, pickups, eliminations and the shrinking zone in memory.

## Final Shipping build

Eight full automated matches finished with ten drivers each. The checks exercised briefing and waypoint controls, the start, minimap, standings, career record and replay controls. Click a district for the driving view, the frame count for the replay, or Report for final standings.

| District | Mode | Seed | Match time | Crates | Replay frames | Finish |
|---|---|---:|---:|---:|---:|---|
| [Cinder Basin](matches/CinderBasin-solo-28700/drive.jpg) | Solo | 28700 | 2:58 | 24 | [425](matches/CinderBasin-solo-28700/replay.jpg) | [Report](matches/CinderBasin-solo-28700/result.jpg) |
| [Whiteout Relay](matches/WhiteoutRelay-duos-28801/drive.jpg) | Duos | 28801 | 3:04 | 21 | [435](matches/WhiteoutRelay-duos-28801/replay.jpg) | [Report](matches/WhiteoutRelay-duos-28801/result.jpg) |
| [Tidebreak Port](matches/TidebreakPort-5v5-28902/drive.jpg) | 5v5 | 28902 | 2:52 | 27 | [411](matches/TidebreakPort-5v5-28902/replay.jpg) | [Report](matches/TidebreakPort-5v5-28902/result.jpg) |
| [Ember Caldera](matches/EmberCaldera-solo-29000/drive.jpg) | Solo | 29000 | 3:13 | 24 | [463](matches/EmberCaldera-solo-29000/replay.jpg) | [Report](matches/EmberCaldera-solo-29000/result.jpg) |
| [Granite Pass](matches/Terrain001-duos-29101/drive.jpg) | Duos | 29101 | 4:24 | 34 | [630](matches/Terrain001-duos-29101/replay.jpg) | [Report](matches/Terrain001-duos-29101/result.jpg) |
| [Slate Highlands](matches/Terrain002-duos-29201/drive.jpg) | Duos | 29201 | 3:34 | 33 | [514](matches/Terrain002-duos-29201/replay.jpg) | [Report](matches/Terrain002-duos-29201/result.jpg) |
| [Osmic Rally](matches/OsmicRally-duos-29301/drive.jpg) | Duos | 29301 | 1:46 | 30 | [252](matches/OsmicRally-duos-29301/replay.jpg) | [Report](matches/OsmicRally-duos-29301/result.jpg) |
| [Pavel Circuit](matches/SmallCircuit-5v5-29402/drive.jpg) | 5v5 | 29402 | 1:10 | 30 | [167](matches/SmallCircuit-5v5-29402/replay.jpg) | [Report](matches/SmallCircuit-5v5-29402/result.jpg) |

[Match data](matches/suite.json) · Windows, GeForce RTX 4070, DirectX 12, 1920 × 1080 output. The Low preset (Performance in the test runner) renders the world at 85% per dimension and the HUD at display resolution. Tests ran concurrently, offscreen, at 3× simulation speed. Frame times from these runs cannot establish real-time FPS on this or other GPUs. The sample covers all eight maps and all three modes, one mode per map.

### Bot driving and a reproducible grid defect

Bots now look ahead for braking distance, account for available grip, yield at converging paths and steer through a follow-up turn after reversing. In [an earlier packaged test](../pc-0.12/matches/WhiteoutRelay-duos-28801/match.json) on Whiteout Relay seed 28801, Jackal managed 17.3 metres before the storm took it out. The first 0.14 candidate still allowed a start between freight containers. An editor run had missed the failure.

The four open districts now check the chassis width and the first 14 metres of the proposed launch path before accepting a generated starting spot. [Jackal on the rebuilt seed](matches/WhiteoutRelay-duos-28801/match.json) travelled 1,582 metres and opened 4 crates. The regression check fails if a driver attempts six or more recoveries and covers less than 30 metres. The shortest bot drive in these eight runs was 119.5 metres. More seeds and human races would help assess balance.

### Additional checks

- [Host](network/host.json) and [guest](network/guest.json) completed a 123.2-second Tidebreak Port Duos match. Two local processes shared one PC with eight bots. The guest saw the squad rally and both paint choices. Internet latency and separate networks remain untested.
- The [1080p High preset inspection](garage/menu.json) verified the live preview and a simulated right-stick rotation. [All five liveries](liveries/liveries.json) passed the DirectX 11 selection, persistence, damage and repair checks. [Settings](preferences/reload.json) persisted through a restart. [Simulated controller inputs](preferences/drive.json) drove 86.9 metres, steered and opened and closed the map.
- The archive verifier compared every path and file hash to the extracted directory for [Shipping](package.json) (47 files) and [Development](development-package.json) (57 files). It also checked the expected districts, portraits, sound packages, credits and cooked content. Gameplay tests above used Shipping.

## Reference and limits

The local PUBG installation contains 399 Unreal .pak files totalling 46.1 GiB in TslGame/Content/Paks. Package names distinguish the lobby, HUD, observer view, inventory, options, maps, heightmaps, vehicles, effects and audio. This suggested reviewing the complete player journey from choosing a district to understanding the finish, and testing the packaged game separately from the editor.

The inspection used file names and sizes only. The installed build exposed no editable project or C++ source. Its internal code, server design and production process cannot be inferred from package names. Dust Circuit uses its own code and art. No PUBG content was extracted or reused.

Dust Circuit remains a ten-driver game with direct-connect multiplayer. The largest visual gap is the difference in detail between the district illustrations and the playable terrain, buildings and props. The next art pass should focus on road edges, surface variation and recognizable silhouettes at the points where players fight for supplies.
