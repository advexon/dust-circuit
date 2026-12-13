# Conifer art

Dust Circuit's original 2048 × 2048 RGBA atlas contains four variations of twig and needle growth including winter foliage. The generator uses Node's standard library and a fixed seed. From the Unreal project directory run `node Tools/Production/grow_sprays.mjs`. Use the [district guide](../../docs/PRODUCTION_GUIDE.md) to regenerate the corresponding Unreal assets.

The two-sided foliage material uses the project's existing credited bark image from the field scans. Each tree is a single material section with four authored distance levels. The surrounding plants in Osmic Rally reuse the game's brush and grass meshes. New vegetation is decorative and leaves the course collision unchanged.
