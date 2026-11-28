# Dust Circuit 0.12.0 Windows playtest

## Engine and tires

The player buggy started at rest, accelerated through its automatic changes, coasted off throttle and braked. The same physics-driven audio runs in races and Driving School. Isolated drives used the stereo master with music at zero in private test profiles. [Hear the three drives in order](driving-audio/Sand-Snow-Pavement.ogg) · [Telemetry and mixer levels](driving-audio/summary.json)

| Surface | District | Idle RPM | Peak measured RPM | Highest gear | Peak speed |
| --- | --- | ---: | ---: | ---: | ---: |
| Sand | Cinder Basin | 915 | 4,283 | 2 | 115.6 km/h |
| Snow | Whiteout Relay | 918 | 4,283 | 2 | 111.6 km/h |
| Pavement | Tidebreak Port | 917 | 4,300 | 3 | 117.5 km/h |

The previous automatic upshift threshold was 6,000 RPM, above this buggy’s 5,000 RPM redline. The revised threshold is 4,300 RPM. In the sand recording the dominant engine firing frequency falls from 138 Hz to 107 Hz on the first upshift. A separate gearbox engagement sound also matched its source in the snow recording.

The recorded engine pitch follows the measured RPM. The tire analysis matched each surface’s original rolling and sliding samples. The stereo masters for these three drives contained zero clipped samples. [Engine analysis](driving-audio/engine-mix.json) · [Rolling contact](driving-audio/tire-roll-verification.json) · [Sliding contact](driving-audio/tire-slide-verification.json)

The normal Cinder Basin mix was also captured with default music and effects. [See and hear the Windows capture](full-mix/take.mp4) · [Full-mix measurements](full-mix/mix-verification.json)

## Match and multiplayer checks

Eight full matches ran at 1920 × 1080 in the Windows Shipping game on the Performance preset, using accelerated simulation. All reached the results screen. [Match reports and screenshots](matches/suite.json)

| District | Mode | Winner recorded |
| --- | --- | --- |
| Cinder Basin | Solo | Dust Devil |
| Whiteout Relay | Duos | Dust Devil |
| Tidebreak Port | 5 vs 5 | Rig 07 |
| Ember Caldera | Solo | Drifter |
| Granite Pass | Duos | Dust Devil |
| Slate Highlands | Duos | Scorch |
| Osmic Rally | Duos | Rig 07 |
| Pavel Circuit | 5 vs 5 | Rig 07 |

In a host-and-guest Duos match on this PC, the guest played both engine and tire voices on its own buggy. The first match exercised standard gunfire. A second round also exercised looted weapons and passed the squad and weapon checks. [Second guest report](network/weapons-guest.json) · [Second host results](network/weapons-match.json)

Driving School passed the drive, loot, weapon and return-to-briefing sequence. [Guest telemetry](network/guest.json) · [Host results](network/match.json) · [Driving School](practice/check.json)

The ZIPs matched every file in their extracted builds. Both contained all nine driving SoundWaves and all eight maps. [Shipping manifest](package.json) · [Development manifest](development-package.json)
