# Dust Circuit map library

Open **Content Browser → DownloadedMaps** in the Dust Circuit Unreal project and open the level with the same name as its folder. Each review level has an overview camera, lighting and collision on its surfaces. The Windows district menu also offers playable adaptations of these levels. Select 5 for Granite Pass, 6 for Slate Highlands, 7 for Osmic Rally, or 8 for Pavel Circuit. The playable levels are in `/Game/DustCircuit/Districts/Royale`. Each has ten starting positions, seven landmarks, connected AI routes, breakable loot and a district-sized storm.

| Unreal level | Source | Contents and credit |
| --- | --- | --- |
| [Terrain001](../../unreal/DustCircuit/Content/DownloadedMaps/Terrain001/Terrain001.umap) | [ambientCG Terrain 001](https://ambientcg.com/a/Terrain001) | Mountain landscape, approximately 5 × 5 km. CC0. |
| [Terrain002](../../unreal/DustCircuit/Content/DownloadedMaps/Terrain002/Terrain002.umap) | [ambientCG Terrain 002](https://ambientcg.com/a/Terrain002) | A second 5 × 5 km mountain landscape with a distinct elevation field and color map. CC0. |
| [OsmicRally](../../unreal/DustCircuit/Content/DownloadedMaps/OsmicRally/OsmicRally.umap) | [Race Track by Osmic](https://opengameart.org/content/race-track) | Hilly rally circuit with kerbs and tree-line geometry. Credit **Ville Seppanen** in the game and wherever contributors are listed if using this work. [CC BY 3.0](https://creativecommons.org/licenses/by/3.0/) · [Author’s notice](Osmic-Rally/readme-license.txt) |
| [SmallCircuit](../../unreal/DustCircuit/Content/DownloadedMaps/SmallCircuit/SmallCircuit.umap) | [Small Race Track by Lucian Pavel](https://opengameart.org/content/small-race-track) | Compact circuit with road and wall meshes and 1K texture sets. CC0. |

The rally conversion preserves the authored geometry and uses simple preview materials. The small circuit uses the creator’s road and wall color and normal textures. The original track files and archives are in [Osmic-Rally](Osmic-Rally/) and [Pavel-Small-Circuit](Pavel-Small-Circuit/).

## Terrain sources

The 2K EXRs are the original height fields. Each terrain download also includes the creator’s color, details, flow, protrusion and soil images. The Unreal review levels use a 253 × 253 mesh for a lighter editor overview. For sculptable terrain, import the supplied **2017 × 2017 16-bit grayscale PNG** in Landscape mode. XY scale **248.016** covers 5 km. Z scale **390.625** gives a 2 km elevation range. [Terrain 001 files](Terrain001/) · [Terrain 002 files](Terrain002/) · [ambientCG license](https://docs.ambientcg.com/license/)

## Modular track pieces

DemonioPuerto’s source scene lays out individual straights, corners, bridge and ramp pieces. The FBX copy includes the evaluated mesh modifiers for Unreal import. [Source Blender scene](Demonio-Circuit/track.blend) · [Unreal-importable FBX](Demonio-Circuit/TrackPieces.fbx) · [Creator and CC0 license](https://opengameart.org/content/race-track-0)

