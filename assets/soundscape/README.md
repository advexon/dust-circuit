# Dust Circuit original sound sources

All eight sound waves were synthesized for Dust Circuit from seeded noise, envelopes, filters and oscillators. Source masters are 44,100 Hz, 16-bit PCM. Run `python author_soundscape.py` with NumPy and SciPy to rebuild the masters. Run `Tools/import_soundscape.py` through the Unreal Python commandlet with `-AllowCommandletAudio -AudioMixer` to rebuild the UE assets in `/Game/DustCircuit/Soundscape`.

| Source | Channels | Length | Game use |
| --- | ---: | ---: | --- |
| S_CinderAir | 2 | 18.00 s | Quarry and open-road wind with a distant working-yard hum |
| S_RelayWind | 2 | 18.00 s | Wind across a snow or highland route |
| S_PortAir | 2 | 18.00 s | Low distant plant, steel resonance and coastal air |
| S_CoachEngine | 1 | 8.00 s | Layered combustion pulses and mechanical resonance. Local playback follows the coach with speed and cabin filtering |
| S_DoorOpen | 1 | 1.55 s | Air valve, relaxed panel movement and open-stop contact |
| S_DoorClose | 1 | 1.55 s | Return pressure and earlier, heavier latch contact |
| S_Select | 1 | 0.17 s | District, format and difficulty changes |
| S_Confirm | 1 | 0.61 s | Confirming deployment, driving school or the transit shift |

| S_DispatchTheme | 2 | 21.82 s | Original eight-bar electric tine and bass motif at 88 BPM, composed for the district briefing. Fades as the driver deploys. |
| S_BootLeft / S_BootRight | 1 | 0.29 s each | Alternating boot contacts on the transit apron, triggered by grounded travel distance. |

Run `python author_dispatch.py` to generate the composition and boot contacts. The score wraps its note tails and stereo delays across the loop boundary.

Creation date 2026-11-27. These original sound sources have no external samples or third-party attribution requirements.
