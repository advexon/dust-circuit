# Dust Circuit 0.17.0 for Windows

[Before and after](compare.html) · [Mounted equipment](armory/roof-hardware.png) · [Osmic Rally](look/6-hood.png) · [High preset workshop](garage/inspection.png) · [Five paint finishes](liveries/buggy-liveries.jpg)

## Art and camera changes

- The buggy has vented panels, racing nets, mirrors, a grille, projector lights, skid plates and twin rear cooling fans. Wear and dust break up the paint. The trim now uses 12,768 triangles in a single material section for each of four states covering intact, front, rear and combined damage. The underlying Chaos vehicle, physics bodies and wheel rig are unchanged.
- All four fictional roof items have new housings, panel edges, paint details and metal finishes. They retain the project's [credited Fab and Kenney art](../../assets/weapon-art/CREDITS.txt), existing animations and gameplay. No new marketplace downloads were needed.
- Six evergreen forms range from open pines to snow-covered firs and spruces. They use a [new 2048 × 2048 needle atlas](../../assets/forest/README.md), existing bark artwork and four authored levels of detail. Close trees contain 1,894–2,286 triangles and distant trees contain 284–344. Reloading the five wooded courses verified 6,469 tree placements. Osmic Rally adds 152 saplings, 356 bushes and 409 grass clumps clear of the route. The decorative additions have no collision. [Placement and geometry counts](conifers.json)
- **Tab** changes to a hood view ahead of the roll cage. The nose stays at the bottom of the frame. The new garage portraits are 1920 × 1056 renders from the game.

## Windows playtests

Automated drivers ran one full ten-buggy match per district across Solo, Duos and 5v5. [Match results](matches/suite.json) include the build signature, mode and seed. The gallery compares the previous Windows build using the same mode and seed. Positions and outcomes can vary.

| District | Mode | Match time | Main trees | Routes checked | Captures |
|---|---|---:|---:|---:|---|
| [Cinder Basin](matches/CinderBasin-solo-28700/drive.jpg) | Solo | 2:59 | 0 | 49 | [Start](matches/CinderBasin-solo-28700/grid-reveal.jpg) · [Replay](matches/CinderBasin-solo-28700/replay.jpg) · [Result](matches/CinderBasin-solo-28700/result.jpg) |
| [Whiteout Relay](matches/WhiteoutRelay-duos-28801/drive.jpg) | Duos | 2:58 | 492 | 49 | [Start](matches/WhiteoutRelay-duos-28801/grid-reveal.jpg) · [Replay](matches/WhiteoutRelay-duos-28801/replay.jpg) · [Result](matches/WhiteoutRelay-duos-28801/result.jpg) |
| [Tidebreak Port](matches/TidebreakPort-5v5-28902/drive.jpg) | 5V5 | 2:02 | 0 | 49 | [Start](matches/TidebreakPort-5v5-28902/grid-reveal.jpg) · [Replay](matches/TidebreakPort-5v5-28902/replay.jpg) · [Result](matches/TidebreakPort-5v5-28902/result.jpg) |
| [Ember Caldera](matches/EmberCaldera-solo-29000/drive.jpg) | Solo | 2:14 | 0 | 49 | [Start](matches/EmberCaldera-solo-29000/grid-reveal.jpg) · [Replay](matches/EmberCaldera-solo-29000/replay.jpg) · [Result](matches/EmberCaldera-solo-29000/result.jpg) |
| [Granite Pass](matches/Terrain001-duos-29101/drive.jpg) | Duos | 5:02 | 2,409 | 49 | [Start](matches/Terrain001-duos-29101/grid-reveal.jpg) · [Replay](matches/Terrain001-duos-29101/replay.jpg) · [Result](matches/Terrain001-duos-29101/result.jpg) |
| [Slate Highlands](matches/Terrain002-duos-29201/drive.jpg) | Duos | 4:37 | 2,442 | 49 | [Start](matches/Terrain002-duos-29201/grid-reveal.jpg) · [Replay](matches/Terrain002-duos-29201/replay.jpg) · [Result](matches/Terrain002-duos-29201/result.jpg) |
| [Osmic Rally](matches/OsmicRally-duos-29301/drive.jpg) | Duos | 1:52 | 821 | 49 | [Start](matches/OsmicRally-duos-29301/grid-reveal.jpg) · [Replay](matches/OsmicRally-duos-29301/replay.jpg) · [Result](matches/OsmicRally-duos-29301/result.jpg) |
| [Pavel Circuit](matches/SmallCircuit-5v5-29402/drive.jpg) | 5V5 | 1:34 | 305 | 49 | [Start](matches/SmallCircuit-5v5-29402/grid-reveal.jpg) · [Replay](matches/SmallCircuit-5v5-29402/replay.jpg) · [Result](matches/SmallCircuit-5v5-29402/result.jpg) |

The two mountain runs recorded 19,753 chase-camera frames with zero measured clearance or sightline violations. The matches used DirectX 12, 1920 × 1080 output, the Performance preset, an RTX 4070 and 3× simulation speed. Concurrent accelerated tests check gameplay. They do not measure normal frame rates or predict performance on other GPUs.

## Additional checks

- [Mounted gear](armory/armory.json) passed the 1080p pickup, selection, discard, animation and depletion checks. The first concurrent test produced its results but timed out on exit. The repeat passed and exited normally.
- Vertical mouse control, recentering, camera switching and map input passed on [Cinder Basin](look/0.json), [Whiteout Relay](look/1.json), [Slate Highlands](look/5.json) and [Osmic Rally](look/6.json).
- [Five DirectX 11 paint tests](liveries/liveries.json) checked selection, persistence, driving, damage and repair at 1280 × 720. The [High preset garage](garage/menu.json) also passed live rotation at 1920 × 1080 in DirectX 12.
- The [source audit](source-audit.json) resolved all 111 bindings it checked. Both the [Shipping ZIP](package.json) and [Development ZIP](development-package.json) matched their Windows folders. The verifier checked all eight districts, the five portraits and the armory, vehicle and verge packages.
- Unreal reported some near-zero tangents while authoring the four trim meshes. These meshes store surface finish values in their UVs and use no tangent-space normal map. The Windows cooks reported zero errors and warnings. The vehicle interior and some close-up equipment shapes retain the original game's stylized proportions.
