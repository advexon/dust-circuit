# Dust Circuit 0.16.0 for Windows

[Compare builds using the slider](compare.html) · [High preset workshop](garage/inspection.png) · [All five finishes](liveries/buggy-liveries.jpg) · [Match results](matches/suite.json)

## What changed

The lighting, haze and surfaces vary by district. Look for the conveyors in Cinder Basin, the remodeled radio dishes at Whiteout Relay and the grandstands beyond the outside wall of Pavel Circuit. The new scenery follows the ground mesh. The placement check reloaded all eight levels. It confirmed that all 15,004 scenery additions, including the replacement trees, have collision disabled. Existing collision still governs the roads and obstacles.

The buggy carries a grille, skid plates, lights and mudflaps on a single trim mesh. Four versions match front, rear and combined damage or an undamaged chassis. The brake and reverse lamps use emissive materials. They do not cast extra dynamic lights.

The workshop shows five paint schemes. Drag to turn the live model on High or above. Performance and Medium use full-size rendered portraits. The revised dashboard groups engine speed, gear, hull condition and inventory to the left and navigation to the right.

## Packaged matches

Eight complete matches ran on the Shipping build with ten buggies each. The automated driver used game inputs, selected a waypoint, drove, tested navigation and viewed the finish. Route and results checks ran for each district. The gallery pairs these captures with the 0.15 test using the same district, format and seed. Vehicle positions and timing can differ.

| District | Mode | Match time | Scenery pieces | Route checks | Capture |
|---|---|---:|---:|---:|---|
| [Cinder Basin](matches/CinderBasin-solo-28700/drive.jpg) | Solo | 1:54 | 1,204 | 49 | [Grid](matches/CinderBasin-solo-28700/grid-reveal.jpg) · [Map](matches/CinderBasin-solo-28700/atlas.jpg) · [Replay](matches/CinderBasin-solo-28700/replay.jpg) · [Result](matches/CinderBasin-solo-28700/result.jpg) |
| [Whiteout Relay](matches/WhiteoutRelay-duos-28801/drive.jpg) | Duos | 2:40 | 1,224 | 49 | [Grid](matches/WhiteoutRelay-duos-28801/grid-reveal.jpg) · [Map](matches/WhiteoutRelay-duos-28801/atlas.jpg) · [Replay](matches/WhiteoutRelay-duos-28801/replay.jpg) · [Result](matches/WhiteoutRelay-duos-28801/result.jpg) |
| [Tidebreak Port](matches/TidebreakPort-5v5-28902/drive.jpg) | 5v5 | 1:56 | 294 | 49 | [Grid](matches/TidebreakPort-5v5-28902/grid-reveal.jpg) · [Map](matches/TidebreakPort-5v5-28902/atlas.jpg) · [Replay](matches/TidebreakPort-5v5-28902/replay.jpg) · [Result](matches/TidebreakPort-5v5-28902/result.jpg) |
| [Ember Caldera](matches/EmberCaldera-solo-29000/drive.jpg) | Solo | 2:57 | 728 | 49 | [Grid](matches/EmberCaldera-solo-29000/grid-reveal.jpg) · [Map](matches/EmberCaldera-solo-29000/atlas.jpg) · [Replay](matches/EmberCaldera-solo-29000/replay.jpg) · [Result](matches/EmberCaldera-solo-29000/result.jpg) |
| [Granite Pass](matches/Terrain001-duos-29101/drive.jpg) | Duos | 3:28 | 4,758 | 49 | [Grid](matches/Terrain001-duos-29101/grid-reveal.jpg) · [Map](matches/Terrain001-duos-29101/atlas.jpg) · [Replay](matches/Terrain001-duos-29101/replay.jpg) · [Result](matches/Terrain001-duos-29101/result.jpg) |
| [Slate Highlands](matches/Terrain002-duos-29201/drive.jpg) | Duos | 3:44 | 4,846 | 49 | [Grid](matches/Terrain002-duos-29201/grid-reveal.jpg) · [Map](matches/Terrain002-duos-29201/atlas.jpg) · [Replay](matches/Terrain002-duos-29201/replay.jpg) · [Result](matches/Terrain002-duos-29201/result.jpg) |
| [Osmic Rally](matches/OsmicRally-duos-29301/drive.jpg) | Duos | 1:37 | 1,305 | 49 | [Grid](matches/OsmicRally-duos-29301/grid-reveal.jpg) · [Map](matches/OsmicRally-duos-29301/atlas.jpg) · [Replay](matches/OsmicRally-duos-29301/replay.jpg) · [Result](matches/OsmicRally-duos-29301/result.jpg) |
| [Pavel Circuit](matches/SmallCircuit-5v5-29402/drive.jpg) | 5v5 | 1:42 | 645 | 49 | [Grid](matches/SmallCircuit-5v5-29402/grid-reveal.jpg) · [Map](matches/SmallCircuit-5v5-29402/atlas.jpg) · [Replay](matches/SmallCircuit-5v5-29402/replay.jpg) · [Result](matches/SmallCircuit-5v5-29402/result.jpg) |

The runs used DirectX 12, 1920 × 1080 output, the Performance preset and 3× simulation speed on an RTX 4070. The world renders at 85% resolution with a native-resolution interface. The gallery uses 960 × 540 previews. Concurrent accelerated matches measure functionality and cannot establish typical frame rates on this PC or other GPUs.

The two mountain matches logged 14,882 chase-camera frames. Both reported zero ground clearance or sightline violations.

## Additional checks

- The [High preset garage](garage/menu.json) passed a 1080p live rotation test. The [five paint tests](liveries/liveries.json) checked menu input, saved selection, driving, damage and repair in DirectX 11 at 1280 × 720. These and the camera checks ran on the extracted Shipping build before the last two distant ridgelines were smoothed. The executable and the tested garage, vehicle and camera assets are unchanged.
- [Cinder Basin](look/0.json) and [Slate Highlands](look/5.json) passed the vertical mouse check in chase and hood views, including recentering, angle limits and opening the map.
- The [asset check](source-audit.json) found no missing references among the bindings it scanned. The [scenery report](scenery.json) counts the placed components for each district.
- The [Shipping](package.json) and [Development](development-package.json) archives matched their corresponding Windows folders byte for byte. Both include the eight maps and five workshop portraits.

The original chassis, roof equipment and some vegetation silhouettes remain stylized. The checks do not cover every camera angle, graphics preset or an internet match between two PCs.
