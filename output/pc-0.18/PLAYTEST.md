# Dust Circuit 0.18.0 for Windows

[Compare 0.17 with 0.18](compare.html) · [Osmic Rally hood view](look/6-hood.png) · [Placement counts](landscape.json) · [Windows matches](matches/suite.json)

## What changed

The new planting pass added 30,273 trees, 32,451 boulders and scree clusters, 138,852 grass and flower patches, 13,731 bushes and fallen limbs, and 822 course markers. Unreal stores the 216,129 placements in 76 hierarchical groups across the eight districts. It can cull distant clusters together. Each district also has two new mountain meshes outside the driving area.

- **Osmic Rally** mixes aspen and conifers among rock outcrops, meadow flowers and lower grass. The road follows a gravel wear mask. The inner slopes are lower so distant peaks show through.
- **Pavel Circuit** has worn tarmac, trackside planting, wooded banks and low coastal hills.
- **Granite Pass and Slate Highlands** have layered stone, slope-dependent grass, scree, trees and worn routes. The original terrain geometry still controls the drive.
- **Cinder Basin and Ember Caldera** have dry thorn trees, broken stone, stunted shrubs and warm quarry or volcanic surfaces.
- **Whiteout Relay and Tidebreak Port** use snow-covered woodland or sparse coastal groves, different rock clusters and their own weathered surfaces.

The added scenery is decorative. A buggy can pass through the new plants, rocks and signs. Original barriers and obstacles keep their collision. No new third-party asset downloads were needed. The source art combines new local mesh generators and procedural plant atlases with the project's existing scans and imported courses.

## Full matches in the packaged game

The automated driver ran one ten-buggy match per map at 1920 × 1080 output in DirectX 12 on the Performance preset. Each scenario uses the prior release's map, mode and seed. Actual positions and times vary with physics and AI. The full-resolution Driving comparison uses the original PNG captures. The other comparisons use scaled previews. Concurrent matches at 3× simulation speed are functional tests and cannot be used as a normal frame-rate benchmark.

| Map | Format | Game time | Trees | Rock groups | Grass patches | Route checks | Finish |
|---|---|---:|---:|---:|---:|---:|---|
| [Cinder Basin](driving/CinderBasin-solo-28700-after.png) | Solo | 1:50 | 579 | 4,207 | 8,733 | 49 | [Results](matches/CinderBasin-solo-28700/result.jpg) |
| [Whiteout Relay](driving/WhiteoutRelay-duos-28801-after.png) | Duos | 1:43 | 6,250 | 3,720 | 11,291 | 49 | [Results](matches/WhiteoutRelay-duos-28801/result.jpg) |
| [Tidebreak Port](driving/TidebreakPort-5v5-28902-after.png) | 5v5 | 1:23 | 432 | 1,827 | 3,163 | 49 | [Results](matches/TidebreakPort-5v5-28902/result.jpg) |
| [Ember Caldera](driving/EmberCaldera-solo-29000-after.png) | Solo | 3:09 | 520 | 4,698 | 7,412 | 49 | [Results](matches/EmberCaldera-solo-29000/result.jpg) |
| [Granite Pass](driving/Terrain001-duos-29101-after.png) | Duos | 4:09 | 8,608 | 8,049 | 36,326 | 49 | [Results](matches/Terrain001-duos-29101/result.jpg) |
| [Slate Highlands](driving/Terrain002-duos-29201-after.png) | Duos | 4:14 | 11,608 | 8,232 | 52,277 | 49 | [Results](matches/Terrain002-duos-29201/result.jpg) |
| [Osmic Rally](driving/OsmicRally-duos-29301-after.png) | Duos | 1:52 | 912 | 928 | 10,242 | 49 | [Results](matches/OsmicRally-duos-29301/result.jpg) |
| [Pavel Circuit](driving/SmallCircuit-5v5-29402-after.png) | 5v5 | 1:46 | 1,364 | 790 | 9,408 | 49 | [Results](matches/SmallCircuit-5v5-29402/result.jpg) |

The counts include only new instances. Each grass placement is a patch of multiple tufts. The mountain matches recorded 21,589 chase-camera frames with no measured ground clearance or sightline failures. Additional hood and chase input checks passed on [Osmic Rally](look/6.json), [Cinder Basin](look/0.json), [Whiteout Relay](look/1.json) and [Slate Highlands](look/5.json).

## Release checks

- The editor reopened all eight maps and compared saved instance and ridge counts, culling settings and collision flags. During authoring Unreal flagged differences in the mesh bounds for some grass patches and acacia trees across detail levels. Grass perimeter widths were adjusted. Close examination during a distance transition can still reveal changes in shape. The final Windows cook completed without warnings or errors.
- The [source audit](source-audit.json) resolved every checked game asset binding. [Windows ZIP verification](package.json) compared all 47 files against the release directory and checked the packaged district and verge assets. [Development build verification](development-package.json) covers the separate debugging build.
