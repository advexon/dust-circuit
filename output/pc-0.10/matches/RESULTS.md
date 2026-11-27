# Windows match verification

8/8 matches passed on the validated gameplay cook. The subsequent package refresh changes the garage portrait displayed in the briefing. Each launched from its own driver profile, started ten buggies and played until one team survived. The suite checked the menu, grid reveal, live map, weapons, loot accounting, zone progression, finishing order and saved career record. The simulations ran at triple speed on the Performance preset, with Direct3D 12 and 1920 × 1080 output. The isolated [real-time benchmark](../after/match.json) supplies frame times.

| District | Mode | Check | Winning driver | Match time | Driver / storm eliminations |
| --- | --- | --- | --- | ---: | ---: |
| Cinder Basin | Solo | [Pass](CinderBasin-solo-28700/match.json) | Copperhead | 3:14 | 9 / 0 |
| Whiteout Relay | Duos | [Pass](WhiteoutRelay-duos-28801/match.json) | Copperhead | 3:37 | 8 / 1 |
| Tidebreak Port | 5v5 | [Pass](TidebreakPort-5v5-28902/match.json) | Redline | 1:47 | 7 / 0 |
| Ember Caldera | Solo | [Pass](EmberCaldera-solo-29000/match.json) | Copperhead | 3:39 | 7 / 2 |
| Granite Pass | Duos | [Pass](Terrain001-duos-29101/match.json) | Dust Devil | 4:48 | 8 / 0 |
| Slate Highlands | Duos | [Pass](Terrain002-duos-29201/match.json) | Redline | 3:27 | 8 / 0 |
| Osmic Rally | Duos | [Pass](OsmicRally-duos-29301/match.json) | Dust Devil | 2:02 | 8 / 1 |
| Pavel Circuit | 5v5 | [Pass](SmallCircuit-5v5-29402/match.json) | Rig 07 | 1:12 | 6 / 0 |

A team-mode winner is one driver from the surviving team. The individual reports include teammates, standings, evidence screenshots and the seed for each match. [Seeded suite index](suite.json)

## Vehicle physics

All seven handling trials passed at 30 Hz and 60 Hz. The eight collision trials passed, including zero hull damage from a 9 km/h nudge. At 64.8 km/h a square wall strike cost the driver 35.5 hull points. Ramming another buggy at the same closing speed cost the driver 16.9 points and the other buggy 29.5. The fixture also verified visible wear, repair and a wreck. [30 Hz handling](../vehicle-qa/handling-30/handling.json) · [60 Hz handling](../vehicle-qa/handling-60/handling.json) · [Collision evidence](../vehicle-qa/collisions/collisions.json)

## Build identity

Tested native Shipping executable SHA-256 `b9b3bbb23ec6853c2ea2a9c855cbde51ecc09fd1cc688061a76da971defbe9d9`. Tested cooked content archive SHA-256 `e03e21ac506c460c2c6b37dd66faaaa35e2deb7bda826c0788f18423484f192e`. The eight-match harness signature is `41883aeaf6858af79c8e2b56bd05f7e67ceed89989e84d22f591db45a54d40f1`. [Executable and content fingerprints](BUILD.json)

The vehicle fixtures used the same native Shipping executable before the last surface-material content recook.
