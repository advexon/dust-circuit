# Dust Circuit 0.11.0 Windows playtest

Both Shipping and Development archives contain eight districts, six downloaded-audio SoundWaves, the six existing district and briefing sounds, and the buggy-only garage portrait. The cooked containers include zero retired transit packages or sound cues. Every archived file matched its extracted copy. [Shipping manifest](package.json) · [Development manifest](development-package.json)

## In-game audio

The Cinder Basin recording came from the Shipping executable's stereo master at 48 kHz. Three time-aligned windows match MintoDog’s *Darkness Road*. The inventory pickup and missile ignition also match their source effects. Neither audio channel reached digital full scale. [Listen to the gameplay mix](audio/Cinder-Basin-mix.ogg) · [Waveform verification](audio/mix-verification.json)

Two more Shipping captures distinguish the two metal collision sounds, the breaking crate and the pickup that follows it. Together the three captures identify all five downloaded effects in gameplay. [Collision audio](audio/collision-mix-verification.json) · [Crate audio](audio/loot-mix-verification.json)

The music slider was adjusted with a controller. The game retained music at 60% and master volume at 90% across a restart. [Applied settings](preferences/apply.json) · [Reloaded settings](preferences/reload.json)

## Gameplay

Eight automated matches ran in the packaged Windows game at 1920 × 1080, using accelerated simulation and the Performance preset. Each match reached the results screen. The named winner is the driver recorded by the match.

| District | Mode | Winning driver | Match clock |
| --- | --- | --- | ---: |
| Cinder Basin | Solo | Drifter | 2:52 |
| Whiteout Relay | Duos | Copperhead | 2:41 |
| Tidebreak Port | 5 vs 5 | Redline | 2:12 |
| Ember Caldera | Solo | Grit | 2:57 |
| Granite Pass | Duos | Copperhead | 3:55 |
| Slate Highlands | Duos | Redline | 4:17 |
| Osmic Rally | Duos | Drifter | 1:54 |
| Pavel Circuit | 5 vs 5 | Rig 07 | 1:08 |

[Full match evidence](matches/suite.json) · [Slate Highlands briefing](briefing/slate-duos-1080p.jpg)

Eight controlled vehicle contacts covered light and heavy hits, a glancing blow, a convoy and a teammate. In Driving School a buggy broke two crates, fired a standard shot and a missile, and returned to the briefing. The armory test exercised all four vehicle weapons. [Collisions](collisions/collisions.json) · [Driving School](practice/check.json) · [Armory](armory/armory.json)

A packaged host and guest on this PC completed Cinder Basin Duos over loopback. The test verified squad rally replication and firing both standard and looted weapons. [Host match](network/match.json) · [Guest report](network/guest.json)
