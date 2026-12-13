# District vegetation

Dust Circuit's original 2048 × 2048 RGBA atlas contains four variations of twig and needle growth including winter foliage. The generator uses Node's standard library and a fixed seed. From the Unreal project directory run `node Tools/Production/grow_sprays.mjs`. Use the [district guide](../../docs/PRODUCTION_GUIDE.md) to regenerate the corresponding Unreal assets.

The two-sided foliage material uses the project's existing credited bark image from the field scans. Each tree is a single material section with four authored distance levels. The surrounding plants in Osmic Rally reuse the game's brush and grass meshes. New vegetation is decorative and leaves the course collision unchanged.

## Mixed groves and meadow patches

The original broadleaf and meadow texture sheets are generated locally with the Node standard library. The scripts are `Tools/Production/grow_broadleaf.mjs` and `Tools/Production/grow_meadow.mjs`. Their fixed seeds generate leaf clusters, tall stems and small flower heads. The four grass meshes share one sheet and three distance levels. Aspen and acacia use a separate sheet, four distance levels and the existing bark scan. The broadleaf material keeps the trunk fixed and applies a small wind displacement to the leaf tips.

The game stores instances in the district level. A native component builds a spatial hierarchy so Unreal can cull groups outside the view. The original game collision, loot and AI routes are unchanged.
