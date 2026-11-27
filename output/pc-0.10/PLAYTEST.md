# Dust Circuit 0.10.0 Windows acceptance

The Windows shipping game runs eight competitive districts and a separate three-stop civilian coach service. The checks below use private player profiles and the normal game executable. The Studio recording and the comparison frames come from Unreal's actual render output.

| Test | What was checked | Evidence |
| --- | --- | --- |
| Level geometry | All 46 workshop collision actors match the original transforms, profiles and enabled flags. The 46 shells and 46 ground overlays are noncolliding. All 126 vessel material substitutions were resolved. | [Fresh editor verification](environment/verification.json) · [Baseline geometry](environment/reference-colliders.json) |
| Districts and rules | Ten starters, AI movement, real loot and combat, storm, elimination order, winning side, career and return path across Solo, Duos and 5 vs 5. The repeated Cinder case also checks chassis and terrain visibility before countdown. | [Eight-district results](matches/RESULTS.md) · [Raw match index](matches/suite.json) |
| Civilian driving shift | Selected Bus route from the briefing, walked to the door, took the driver's seat, used cockpit and chase views, drove to all three stops, dismounted and returned to the briefing. The route uses a separate game mode. | [Completed route](transit/transit.json) · [Cockpit](transit/03-cockpit.png) · [Contact-shading comparison](transit/contact-comparison.png) |
| Physics | Seven handling cases at each of 30 and 60 simulated Hz. Eight controlled contacts cover glancing, head-on and side strikes, damage, wrecks and repair. Terrain-to-tread distances at rest were within one centimetre on the surveyed coach route. | [Handling and collisions](vehicle-qa/index.json) · [Coach tire survey](transit/wheel-contact.json) |
| Equipment | Mounted all four weapon types, fired six times, checked seven visual recoil events including a restored late shot, discarded and depleted selected packs, then verified that all cosmetic events resolved. | [Armory report](after/armory.json) · [Matched close-ups](compare-armory.jpg) |
| Practice and compatibility | Drove the training lane under DirectX 11, broke two boxes, used the normal gun, selected and launched the missile, and tested both the completed and early return-to-briefing paths. | [Driving-school check](practice/check.json) · [Practice capture](practice/complete.png) |
| Menu and graphics | Compared the Low and Medium briefing with the actual studio image and checked the private saved settings. Cycled all five presets through the normal options input and read back four engine quality groups at each step. | [Briefing check](briefing/verification.json) · [Options cycle](quality/tiers.json) |
| Network | A real host and guest on loopback played Duos. Checks included the shared winner, assigned seats, squad rally and resolved standard and looted equipment on both peers. | [Host match](network/match.json) · [Guest](network/guest.json) |
| Builds | Native Win64 Shipping and Development targets, real UAT cooks, UE bootstrap, packaged prerequisites, ZIP/extracted file hash equality, required content inside IoStore, bundled credits, and all 16 project Blueprints. | [Shipping archive](package.json) · [Development archive](development-package.json) · [Blueprint compilation](build/blueprints.txt) |

The district matrix and network match used the gameplay cook with the corrected weapon materials. A final content-only cook refreshed the static briefing portrait. Both cooks contain the same native Shipping executable. The Low and Medium menu checks and isolated full-match benchmark use the portrait refresh. See the raw build signatures in the match results and archive reports.

## Visual acceptance

The Cinder grid pair uses the same map, seed, countdown capture, chase camera, output resolution and Low profile. The armory pair uses the same dedicated camera relative to the loaded buggy and identical weapon slots. The menu pair compares the same initial briefing at 1920×1080. Changes in shadows, state of the countdown, transient HUD and opponent movement are expected in real simulation.

[Starting grid](compare-horizon.jpg) · [District briefing](compare-menu.jpg) · [Mounted weapons](compare-armory.jpg) · [Windows gameplay video](Dust-Circuit-Depot.mp4)

Development testing caught a missing persisted operator skeleton, a route-widget crash, ground markings projected onto vehicles, flat mesh normals on the roof weapons, insufficient visible tire contact shading, and a portrait that rendered dark in the packaged menu. The fixed versions were checked in Unreal or the packaged game. A run with 11 concurrent GPU sessions exhausted the host's available graphics headroom and triggered the Cinder readiness timeout. The subsequent low-contention run passed. The sustained performance measurements ran on their own. [First candidate report](candidate/GAMEPLAY.md) · [Sustained Shipping measurements](../../docs/PERFORMANCE_BASELINE.md)

The project targets Windows. The tested GPU was a 12 GB RTX 4070. Two physical PCs on different internet connections, RTX 3060/2070 hardware qualification, Android, and an extended public-player soak remain open.

[Windows quickstart](../../unreal/DustCircuit/Tools/WINDOWS-QUICKSTART.txt) · [Quality scorecard](../../docs/QUALITY_SCORECARD.md) · [Production guide](../../docs/PRODUCTION_GUIDE.md)
