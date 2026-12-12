# Dust Circuit · Windows 0.15.0

[Launch on this PC](../../release/Dust-Circuit-PC/Windows/DustCircuit.exe) · [Windows ZIP](../../release/Dust-Circuit-PC-015-Windows.zip) · [Controls](../../unreal/DustCircuit/Tools/WINDOWS-QUICKSTART.txt) · [Production guide](../../docs/PRODUCTION_GUIDE.md)

## Changes players can see

- All eight districts have individual sun, sky, exposure and fog settings. Ground shaders add grain, road wear and roughness. Both short courses have new distant ridges.
- The [industrial layer](checks/industrial-detail.json) uses 52 new meshes in 1,315 placements, including ventilation, tank rails, freight hardware, service yards and shoulder debris. Another [2,202 small shrubs and stones](checks/vegetation.json) follow the imported courses. The editor verified these decorative layers have no collision.
- Orange straps, hazard markings and steel corners distinguish supplies. Crates fit the slope using four ground samples. Compare [the same hill before](matches/Terrain001-duos-29101/drive.jpg) and [after alignment](final/Terrain001-duos-29101/drive.jpg).
- AI drivers consider the entire road distance to a moving target, release reverse after a recovery and move on from blocked crates. The minimap points from the buggy's position when it shifts away from the dial centre at speed.
- Online guests can switch camera with **Tab** and request recovery with **Backspace** or controller **B**. Replicated standings and replays agree at the finish. The guest loading screen now follows the spectated buggy.
- Short visual effects survive their first rendered frame. The visible storm boundary updates more often and reuses sampled ground heights. Weather density follows graphics changes in a race.

## Final Windows build

Each link in the first column shows a chase-camera capture. These offscreen runs used the packaged game, ten drivers, 1920 × 1080 output and the Low preset (Performance internally). The world renders at 85% per dimension. The HUD renders at display resolution.

| District | Mode | Seed | Duration | Crates opened | Finish |
|---|---|---:|---:|---:|---|
| [Cinder Basin](final/CinderBasin-solo-28700/drive.jpg) | Solo | 28700 | 2:24 | 22 | [Replay](final/CinderBasin-solo-28700/replay.jpg) · [Results](final/CinderBasin-solo-28700/result.jpg) |
| [Whiteout Relay](final/WhiteoutRelay-duos-28801/drive.jpg) | Duos | 28801 | 1:54 | 23 | [Replay](final/WhiteoutRelay-duos-28801/replay.jpg) · [Results](final/WhiteoutRelay-duos-28801/result.jpg) |
| [Tidebreak Port](final/TidebreakPort-5v5-28902/drive.jpg) | 5v5 | 28902 | 2:15 | 24 | [Replay](final/TidebreakPort-5v5-28902/replay.jpg) · [Results](final/TidebreakPort-5v5-28902/result.jpg) |
| [Ember Caldera](final/EmberCaldera-solo-29000/drive.jpg) | Solo | 29000 | 4:07 | 18 | [Replay](final/EmberCaldera-solo-29000/replay.jpg) · [Results](final/EmberCaldera-solo-29000/result.jpg) |
| [Granite Pass](final/Terrain001-duos-29101/drive.jpg) | Duos | 29101 | 4:48 | 34 | [Replay](final/Terrain001-duos-29101/replay.jpg) · [Results](final/Terrain001-duos-29101/result.jpg) |
| [Slate Highlands](final/Terrain002-duos-29201/drive.jpg) | Duos | 29201 | 4:23 | 33 | [Replay](final/Terrain002-duos-29201/replay.jpg) · [Results](final/Terrain002-duos-29201/result.jpg) |
| [Osmic Rally](final/OsmicRally-duos-29301/drive.jpg) | Duos | 29301 | 1:49 | 34 | [Replay](final/OsmicRally-duos-29301/replay.jpg) · [Results](final/OsmicRally-duos-29301/result.jpg) |
| [Pavel Circuit](final/SmallCircuit-5v5-29402/drive.jpg) | 5v5 | 29402 | 1:08 | 34 | [Replay](final/SmallCircuit-5v5-29402/replay.jpg) · [Results](final/SmallCircuit-5v5-29402/result.jpg) |

The [initial regression run](matches/suite.json) covered all 24 district and mode combinations plus two additional mountain starts. After aligning crates on slopes, the [final run](final/suite.json) repeated one full match per district and an additional [Osmic Rally 5v5](checks/final-osmic.json). The two sets have separate build signatures. Each district run checked map selection, waypoints, road routing, the minimap, the winner, profile updates and replay controls.

### One test failed on the first attempt

One Osmic Rally 5v5 process crashed at startup while seven offscreen clients shared a GeForce RTX 4070. The crash report showed the NVIDIA user-mode graphics driver at zero seconds. The cause is unconfirmed. The same DirectX 12 case passed under lighter load on both builds. Concurrent test suites now share a limit of four rendered matches. A [seven-worker check](checks/parallelism.json) confirmed that limit. These accelerated runs at 3× simulation speed are functional checks. They do not measure real-time FPS or establish stability on other hardware.

## Other verification

- The [final host](checks/final-host.json) and [guest](checks/final-guest.json) completed a 144.4-second Tidebreak Port Duos match using two processes on one PC. The guest changed camera twice, received the squad rally and recorded 341 map frames with the same survivors as the host. Internet play on separate networks remains untested.
- [All five graphics presets](checks/tiers.json) cycled successfully. The initial build also passed [seven 30 Hz handling trials](checks/handling.json), [eight collision cases](checks/collisions.json), [Driving School](checks/school.json) after a wrong item selection, a [settings reload](checks/reload.json) and [controller driving](checks/drive.json). After installation the usual Windows launcher passed [Driving School again](checks/launcher-school.json).
- The [source audit](source-audit.json) indexed 209 files, checked Python, JavaScript and PowerShell syntax and found all 104 expected asset bindings. Unreal Editor, Development and Shipping targets built. Code review and automation cannot rule out every defect. The Unreal package inventory is available in the [asset index](../../docs/ASSET_INVENTORY.md).
- The companion game's storm and snow now follow the terrain. Same-frame eliminations use survival time. Its 39 automated tests passed and the [companion package](../../release/Dust-Circuit-Windows.zip) rebuilt.
- [Shipping](package.json) and [Development](development-package.json) ZIP verification compared each path and file hash against the extracted directories, checked credits and looked for the new meshes, terrain and crate materials in cooked content.
