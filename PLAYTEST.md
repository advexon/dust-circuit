# Dust Circuit 1.0.1 Windows playtest

18 November 2026 · Windows x64 · 12-buggy solo battle royale

## Driving the Windows build

I played one complete Sport match on each map from both the original and rebuilt ZIPs. Playwright sent keyboard input to the native WebView2 game window. The driver read the speedometer, compass, surface indicator, hull, charge and rendered minimap. It steered, fired, sought supplies and responded to rivals under the normal game rules. Each round ran through elimination or victory, saved a result and returned to the pit.

The eight matches used seed 982314451, the same opening surface route on each build and an identical driver. The simulation clock advanced in controlled increments for repeatability. Four additional drives in the rebuilt executable used the ordinary real-time clock and default rendering quality to check boost, turning, braking, pause and return to pit. Each build used a separate temporary save profile.

| Map | Original Sport finish | Rebuilt Sport finish | Rebuilt eliminations | Rebuilt time | Marked surface encountered |
| --- | ---: | ---: | ---: | ---: | ---: |
| Cinder Basin | 1st | 1st | 7 | 72 s | 7.6 s of soft sand |
| Whiteout Relay | 1st | 5th | 3 | 46 s | 7.4 s of sheet ice |
| Tidebreak Port | 1st | 1st | 6 | 51 s | 6.0 s of floodwater |
| Ember Caldera | 6th | 9th | 0 | 13 s | 1.2 s of thermal vents |

## How each buggy handles

The following controlled drills applied the same inputs to the Scout on each surface. The acceleration run started from rest. The brake run started at 64.8 km/h and held the brake/reverse input until forward movement stopped. The handbrake turn started at the same speed and measured the angle between the nose and direction of travel after half a second.

| Surface | Speed after 1.5 s of throttle | Braking distance | Handbrake slide angle |
| --- | ---: | ---: | ---: |
| Dry ground | 75.6 km/h | 4.6 m | 30° |
| Cinder sand | 58.3 km/h | 4.7 m | 36° |
| Whiteout ice | 58.9 km/h | 9.2 m | 56° |
| Tidebreak floodwater | 45.8 km/h | 5.1 m | 44° |
| Ember vents | 69.9 km/h | 4.8 m | 34° |

Whiteout rewards braking early. Tidebreak water takes the most speed off an acceleration run. Cinder sand slows the launch while retaining more steering grip. Ember pays for a shortcut across a vent in hull, at 4.8 points per second of exposure.

## Defects and fixes

- **Glancing contact.** A shallow scrape at 90 km/h cut drive speed to 69.6 km/h even though the buggy was still moving along the rock at 89.8 km/h. The contact now removes the inward motion. The repeat drill kept 90.1 km/h of drive speed and 89.8 km/h of actual motion.
- **Head-on perimeter impacts.** The buggy stopped translating while its velocity still registered 90 km/h. Both speed readings now reach zero on impact, and reverse immediately moves the buggy away.
- **Rivals trapped against cover.** The route planner penalized every path when a rival started inside its obstacle clearance margin. It now recognizes departing paths. Collision resolution also transfers a blocked shove to the free buggy and resolves adjoining rock faces.
- **Difficulty progression.** On the original build the fixed player won 133 of 192 Rookie matches and 138 of 192 Sport matches. Rivals now need continuous sight before shooting. Difficulty controls acquisition time, aim error, lead and firing cadence. Experienced rivals ease off to hold firing lanes and can reverse to keep an approaching opponent in view when their rear lane is clear. Storm rotation and repairs take priority. Those rules apply to rivals fighting each other as well as to rivals fighting the player.

## Winning against the rebuilt AI

The benchmark driver ran 96 seeds on each map at each difficulty, for 1,152 complete matches on the rebuilt simulation. It made driving decisions five times per second with digital controls, sought repairs and fired at visible or recently transmitting rivals. The first 48 seeds per venue and difficulty were also run on the original release. The second 48 formed a separate validation set. The percentages describe this automated driver's performance. Human win rates were not measured.

| Map | Rookie wins | Sport wins | Ace wins |
| --- | ---: | ---: | ---: |
| Cinder Basin | 83 / 96 | 58 / 96 | 47 / 96 |
| Whiteout Relay | 86 / 96 | 66 / 96 | 60 / 96 |
| Tidebreak Port | 79 / 96 | 67 / 96 | 43 / 96 |
| Ember Caldera | 76 / 96 | 61 / 96 | 52 / 96 |
| **All four** | **324 / 384 (84.4%)** | **252 / 384 (65.6%)** | **202 / 384 (52.6%)** |

On the 48 matched seeds per map, the original build produced 133/192 Rookie wins, 138/192 Sport wins and 91/192 Ace wins. The release produced 164/192, 123/192 and 105/192 respectively. Across the full 96 seeds, Whiteout had the smallest gap between Sport and Ace. Tidebreak had the lowest Ace win rate for this driver.

An intermediate Ace build produced a median match of just 17.0 seconds on the matched seeds. Experienced rivals now make a timed evasive turn under incoming fire, then re-engage. The release median on those seeds was 60.6 seconds. Across the full release benchmark, median time to the player's result was 119.7 seconds on Rookie, 72.1 seconds on Sport and 60.4 seconds on Ace.

The benchmark sampled each living rival twice a second after the fourth second. The original produced 687 samples in which a rival near cover moved less than 0.8 m in each half-second interval for at least three seconds. It also produced 43 samples more than 5 cm inside legal rock clearance. On the same seeds, the release produced zero for both conditions across 553,162 samples.

Across both release sets, 1,102,131 rival samples produced zero rock intrusions and two slow-driving flags. Both flags came from the same Rookie buggy at Ember Caldera. A replay of seed 68311842 showed Jackal drive 8.6 m clear within 4.5 seconds of the first flag.

## Reproduce the checks

From the project directory, run the two seed sets and the gameplay regression suite. The benchmark prints the wins, mean placement, median match duration, cover contacts and sample count for each difficulty and venue.

```powershell
node scripts/playtest.mjs 48 101
node scripts/playtest.mjs 48 5017
npm test
```

The local Windows keyboard scripts, match records, screenshots and handling measurements are in `output/playwright/handling-review/`. The release passed 31 automated gameplay tests. All 22 extracted files matched the rebuilt release folder byte for byte. The launcher reports version 1.0.1.0.

Windows ZIP SHA-256 `D69D5A55D8801F25ECAEC9E4120BAD81E03497DDCC2F006F2FB5A58C3B796EA0`.
