# Dust Circuit asset inventory

Unreal Engine resolved all 583 source packages under the project Content directory. The [package-by-package index](ASSET_INVENTORY.csv) records native class, review action, reason and available runtime geometry or image metrics. Source package bytes are editor file sizes. The cook column reflects the local cook at the time of inventory. Mesh bounds are local centimetres before component scaling. The transit operator has 1.676 local cm of mesh height and uses component scale 100 for 167.6 cm in the game. Static LOD columns use Unreal render data. Findings combine authored-source inspection, sampled playtest views and technical asset queries.

The [source-media index](ASSET_SOURCE_FILES.csv) covers 209 authoring files and available loose art, texture, lighting, sound and DCC sources from the repository. Generated output, packaged mirrors, caches, dependencies and editor intermediates are excluded. Each source row includes size and SHA-256 identity. The [license registry](ASSET_REGISTRY.csv) records collections and permissions.

## Disposition

| Action | Source packages |
| --- | ---: |
| KEEP | 413 |
| IMPROVE | 141 |
| REPLACE | 4 |
| REMOVE | 25 |

CREATE applies to missing assets and has no source package count. REMOVE flags a candidate for a dependency-checked cleanup. The source set is preserved.

## Production priorities

| Area | Action | Evidence and next use |
| --- | --- | --- |
| Training and repair yards | KEEP | The brick, garage opening, window glazing, scanned asphalt and electrical service define a physical workplace. All active districts reuse workshops, and local daylight varies by district. |
| Headframes, conveyors, gantry cranes and signal dishes | IMPROVE | Good navigation silhouettes. Broad undecorated spans, repeated colors and simplified bays are visible in chase view. Keep player sight blockers and wheel contacts while remodeling the render shell. |
| Conifer silhouettes and simple scrub | REPLACE | Repeated polygonal crowns are visible against the snow skyline. Sampled shrub and rock assets already suit Cinder and can serve as scale references. Use a licensed conifer with graded crown density and verified LODs. |
| Original buggy | IMPROVE | Chaos skeleton, wheel bodies and steering are functional. Stock shell and simplified cockpit remain recognizable. Verify wheel contact and roof clearances on every new shell. |
| Roof equipment | IMPROVE | The primary and special weapons have readable individual silhouettes. Bright faceted blasters have a different finish from photographic industrial assets. |
| Characters and buses | IMPROVE | The transit slice introduces a separate asset family. Full roster, animation breadth, cabin wear, and crowd variation need character- and vehicle-specific review. |
| Briefing, navigation and effects | KEEP / IMPROVE | Preserve surveyed minimap and HUD contrast. Compare illustrated district key art and photographic gameplay, and record spatial audio across cockpit and exterior cameras. |
| Weather, foliage succession and interior props | CREATE | Rain exposure, layered local flora and crew-specific interiors require separately authored sets and lighting tests. |
| Source maps, sports-car template and historic atlases | KEEP / REMOVE | Legacy authoring maps underpin imports. Check referencers before pruning unused template and navigation data. |

## Geometry and streaming audit

125 of 150 static meshes expose a single native render LOD. 71 textures expose a native width of at least 4,096 pixels. Mip residency depends on the view and texture pool. These source counts help select assets for device profiling.

| Large source mesh | LOD 0 triangles | Native render LODs |
| --- | ---: | ---: |
| /Game/DownloadedMaps/Terrain001/SM_Terrain001 | 127,008 | 1 |
| /Game/DownloadedMaps/Terrain002/SM_Terrain002 | 127,008 | 1 |
| /Game/DustCircuit/Districts/Art/Ground_CinderBasin | 115,200 | 1 |
| /Game/DustCircuit/Districts/Art/Ground_EmberCaldera | 115,200 | 1 |
| /Game/DustCircuit/Districts/Art/Ground_TidebreakPort | 115,200 | 1 |
| /Game/DustCircuit/Districts/Art/Ground_WhiteoutRelay | 115,200 | 1 |
| /Game/DustCircuit/Districts/Art/SM_Relief_caldera | 81,918 | 1 |
| /Game/DustCircuit/Districts/Art/SM_Relief_cinder | 81,918 | 1 |

Terrain, mountain backdrops and the active buggy are priorities for measured distance LODs. Reducing landscape source triangles would require a second pass over collision, route placement and horizon continuity.

## Native classes

| Native class | Packages |
| --- | ---: |
| AnimBlueprint | 2 |
| AnimSequence | 7 |
| Blueprint | 11 |
| ControlRigBlueprint | 2 |
| CurveFloat | 2 |
| InputAction | 7 |
| InputMappingContext | 2 |
| Material | 107 |
| MaterialFunction | 2 |
| MaterialInstanceConstant | 18 |
| MaterialParameterCollection | 1 |
| ObjectRedirector | 1 |
| PhysicalMaterial | 2 |
| PhysicsAsset | 2 |
| SkeletalMesh | 3 |
| Skeleton | 3 |
| SoundWave | 23 |
| StaticMesh | 150 |
| Texture2D | 215 |
| TextureCube | 5 |
| WidgetBlueprint | 1 |
| World | 17 |
