# Dust Circuit

## Expanded districts

Each Unreal venue has a 2 km × 2 km driving area and a 900 m opening storm radius. The four-map Circuit edition uses the same landmark coordinates, routes and starting radius. Six outer yards form a paved or gravel loop. Cross-country roads lead to a seventh yard near the centre. Long stretches give the driver room to build speed, while the buildings and formations near a yard give the driver a choice of cover or a route around it.

| District | Landmarks and cover |
| --- | --- |
| Cinder Basin | Mine headframes, workshop yards, sandstone outcrops and desert scrub |
| Whiteout Relay | Antenna dishes, weather stations, spruce groves and snow-covered routes |
| Tidebreak Port | Freight cranes, container lanes, tank farms and paved loading yards |
| Ember Caldera | Cooling stacks, ash works, clusters of basalt columns and service roads |

The maps preserve buggy dimensions, weapon range and pickup reach at vehicle scale. Opponents start across the district and use a higher cruising speed on long transfers. Gun and missile pickups in Unreal remain available at the starting grid, at named yards, along roads and from defeated rivals. The tactical chart shows the roads and landmark names at the same coordinates as the collision terrain.

Release checks cover the declared driving area, access to all landmark and supply positions, loading each packaged map, movement across the new grid, combat, storm contraction and a single winner. The shared layout and prop library are in `src/districts.js` and `src/district-art.js`.

## Rally presentation and driving

All four circuits use a photographic panorama, a matching high-dynamic-range lighting probe and tiled ground scans. The playable terrain, wheel heights and uphill or downhill acceleration share the same elevation function. The chase camera follows suspension movement at a readable distance. C switches to a hood-mounted camera and saves the preference.

Quality rendering casts directional shadows near the driver. Performance rendering reduces pixel resolution and uses contact shadows. Visible rivals use the same buggy geometry and driving rules, with simpler wheel meshes at distance. Tire impressions, snow, wheelspin dust and water spray are pooled. The engine changes revs through five audible ratios. Sliding, gravel and floodwater change the tire sound.

Environment artwork and its source credits ship inside the offline distribution. The garage uses studio reflections to show the selected livery.


## Circuit edition design

The offline PC edition has two ways to play. Single Match opens on an arena selector and takes the player straight to a twelve-rig grid. Circuit Tour runs four events in order. Finishing an event banks its result and unlocks the next grid. Returning to the pit mid-event allows that event to be retried. Finishing the tour gives a medal based on total points. Both modes contribute to local driver records.

| Venue | Driving decision | Landmark |
| --- | --- | --- |
| Cinder Basin | Use sandstone cover and avoid losing momentum in soft sand | Layered desert mesas |
| Whiteout Relay | Steer early across low-grip ice and use snow for controlled turns | Satellite dishes, pines and alpine peaks |
| Tidebreak Port | Choose between dry lanes and slower flooded shortcuts | Dock cranes, cargo stacks and storage tanks |
| Ember Caldera | Cross hot ground briefly or take the longer route around it | Basalt columns and glowing thermal vents |

The arena layout owns obstacles, surface patches, supply positions and ring destinations. Physics, collision, opponent decisions, minimap and scenery read that same layout. Rivals weigh visibility and distance, anticipate the contracting ring, route to reachable repairs and reverse when contact pins them. Three difficulty levels change reaction time, aim and firing cadence. The minimap forecasts the next safe area and shows nearby visible rivals or recent pulse contacts. M pauses the match on a full tactical map for placing a waypoint via keyboard or mouse.

The collision solver preserves velocity along cover and transfers a blocked shove to the movable buggy. Rivals can leave the clearance margin around a rock. A rival needs continuous sight of its chosen opponent to fire. Sport and Ace drivers can hold a clear firing lane in reverse and break away under fire. Trips to the safe zone and nearby repairs take priority.

The pit includes Play, Circuit Tour, Garage, Records, Settings and the Field Guide. Match results show placement, eliminations, accuracy and points. Settings cover opponents, audio volume and rendering quality. A tour keeps its starting difficulty throughout all four events.

Release checks cover every map, surface effects, safe starts, ring containment, obstacle occlusion, opponent recovery, completed matches, tour scoring, persistence after reload and the extracted Windows launch path.

## Original single-arena design

## Game design and development script

**Format** — Single-player, third-person vehicle battle royale for Windows PC. The first playable edition runs offline with a keyboard and optional mouse. Every competitor is a driverless off-road buggy.

**Player promise** — Twelve rigs enter Cinder Basin. Read the dust ring, pick your fights and bring the last working buggy home. The tension comes from choosing when to chase, when to repair and when to leave cover for the safe zone.

### 1. Creative direction

Build an original desert motorsport world. A charcoal pit terminal, vermilion race markings, warm ivory headlines and small monospaced instrument labels establish the visual language. The marquee depicts a battered orange buggy crossing a sunlit basin. In the arena, oversized wheels, exposed roll cages, high-contrast liveries and roof lights make vehicles legible at distance. Use original vehicles, interface, arena, names and audio. PUBG supplies the reference for the last-survivor loop.

The camera sits behind and above the rear axle. Keep the horizon, the next turn and the reticle visible at speed. Boost should change the pitch of the motor and widen the view. Give hits a flash and eliminations a burst of debris. Reserve teal for energy, green for repairs and orange for the ring and deployment controls. Pair color with a shape, label or sound.

### 2. Match script

| Beat | What the player sees | What the game does |
| --- | --- | --- |
| Pit | Play, Garage, Field Guide, deploy button | Load local preferences and show the arena and grid size. |
| Grid | Chase view, twelve rigs, full hull and charge | Place rivals around the basin with clear starting space. Begin the ring timer. |
| Opening | A visible rival, supply beacons and open driving lanes | Give rivals the same basic vehicle resources and collision rules. Let them fight one another. |
| First contact | A front-mounted pulse emitter, visible impacts and hull feedback | Allow rapid fire and modest forward aim assistance. Rocks stop pulses. Disabled rigs leave the live count. |
| Rotation | Ring countdown, boundary and minimap | Alternate hold and contraction intervals. Damage rigs remaining outside the current radius. |
| Final circle | A small playable pocket and few rivals | Force a decision by escalating storm pressure and ultimately closing the ring. |
| Finish | Placement, eliminations, survival time and restart | Resolve a single result, stop the simulation, then allow another independent match or a return to the pit. |

### 3. Vehicle and combat specification

- **Driving.** W or Up accelerates. S or Down brakes and then reverses. A/D or Left/Right steer relative to the buggy. Steering follows travel direction in reverse. Lateral grip and a limited turn rate give the chassis weight. Space is the handbrake for tighter turns.
- **Boost.** Hold Shift while accelerating to spend charge for extra speed. Charge recovers off boost. A charged supply can restore it immediately.
- **Pulse.** Hold F or the left mouse button to emit visible energy bolts down the nose. Limit the firing rate. Hull reaches zero once and removes the rig from competition. The player's elimination total counts final hits.
- **Supplies.** Green cross beacons repair damaged hull. Teal lightning beacons refill missing boost. Driving over a supply collects it when applicable. Respawn each used beacon after a cooldown.
- **Contact.** Buggies collide with rocks and one another. Preserve steering control after contact and confine every rig to the basin. Leave gaps wider than two rigs between major cover formations.
- **Pause.** Escape pauses or resumes. Losing window focus pauses an active match and clears held inputs. Pausing freezes the clock, AI, supplies and projectiles.

### 4. Arena and opponents

Cinder Basin is a roughly circular desert bowl. The open center allows long sightlines. Rock clusters on the approaches interrupt fire and reward flanking. A ring of mesas and distant ridgelines frames the arena. Mark the navigable ground with gravel, track marks and patches of hardpan. Start the player facing inward, with space to accelerate before contact.

Opponents select a nearby live rival, steer toward engagement distance and fire when aligned. At close range they turn across the target. Threatened rigs inside the storm prioritize moving to safety. Use staggered decisions, imperfect aim and obstacle avoidance. All eliminations arise from the match simulation. A minimap shows live vehicles, supplies, safe bounds and the player's heading.

### 5. Screen and sound direction

| Screen | Primary action | Required information |
| --- | --- | --- |
| Play | Deploy to arena | Solo format, grid count, Cinder Basin, controls access |
| Garage | Select a livery | Buggy preview, color name and current selection |
| Field Guide | Learn controls | Driving, boost, pulse, supplies and storm behavior |
| Match | Drive and survive | Hull, charge, speed, survivors, eliminations, ring status, heading, map and aim cue |
| Pause | Resume | Return to pit, control reminder |
| Result | Redeploy | Final rank, eliminations, time and return to pit |

Use a synthesized motor loop, boost modulation, pulse chirps, impact bursts, supply tones and a result cue. Provide a persistent mute control. Keep the primary actions keyboard accessible and make every menu usable at 1280 × 720. Support a smaller window by allowing menus to scroll.

### 6. Implementation sequence

1. **Design lock.** Write this document first. Establish the title, match script, control map, visual identity, arena scope and acceptance checks.
2. **Build the pit.** Produce the key art and local typography. Build Play, Garage and Field Guide with a shared navigation shell. Persist the chosen livery and audio state when storage is available.
3. **Build the driving range.** Isolate a fixed-step planar simulation from a WebGL renderer. Track position, velocity, yaw, hull, energy and cooldowns explicitly. Build the buggy from reusable geometry. Add chase camera, arena mesh, perimeter and cover.
4. **Make a match.** Spawn eleven AI opponents, add rival targeting, pulses, pickups, collision resolution and elimination attribution. Give the ring timed phases and outside damage. Resolve wins and losses through the same match state.
5. **Instrument the experience.** Add HUD, minimap, visual feedback, audio, pause, focus loss, results and replay. Use a seedable world for repeatable simulation checks and fresh combat starts for normal play.
6. **Deliver on Windows.** Bundle the runtime assets locally, supply a double-click launch path, package a portable build and verify the extracted target. Provide rebuild instructions alongside the source.

### 7. Technical plan

Use JavaScript modules for the simulation and UI, Three.js for 3D and Web Audio for synthesis. Advance the simulation in fixed time steps and cap catch-up after stalls. Share obstacle positions across drawing, movement and projectile collision. Render static scenery in batches and cap pixel density on high-resolution screens. Keep rendering optional for automated rules checks. A desktop browser supplies the runtime for the lightweight Windows distribution. Bundle all dependencies, images and fonts needed to play.

### 8. Acceptance script

- Launch the extracted Windows build offline. Open the guide, select a livery, toggle audio and deploy. Verify that the selected color appears on the player vehicle and survives a reload when local storage is available.
- Accelerate, brake, reverse, steer, handbrake, boost and fire. Check charge spend/recovery, projectile damage, rock cover and repairs. Verify live count and elimination credit with rivals fighting each other.
- Check that the HUD and minimap agree with the simulation. Cross the ring, take damage and return to safety. Pause and resume with keys held, then switch windows and verify the game pauses.
- Run complete matches with different seeds. Verify both result paths, consistent placement, a single winner and a clean restart. Verify a clear message if 3D graphics are unavailable.
- Inspect the pit, arena and results at desktop and compact sizes. Report which checks ran and which still need a human driving or device test.

### 9. Later development

After the offline slice is playable, tune handling and opponent pressure with human playtests. Additional arenas could introduce salt flats and a quarry with different cover patterns. Online squads would require a separate authoritative server, input synchronization, matchmaking, reconnect handling and latency tests. Keep those as future milestones.
