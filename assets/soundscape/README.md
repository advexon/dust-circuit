# Dust Circuit music and ambience

The six waves in `Waves` were synthesized for Dust Circuit from seeded noise, envelopes, filters and oscillators. Source masters are 44,100 Hz, 16-bit PCM. Run `python author_soundscape.py` with NumPy and SciPy to rebuild the district and interface masters. Run `Tools/import_soundscape.py` through the Unreal Python commandlet with `-AllowCommandletAudio -AudioMixer` to rebuild the UE assets in `/Game/DustCircuit/Soundscape`.

| Source | Channels | Length | Game use |
| --- | ---: | ---: | --- |
| S_CinderAir | 2 | 18.00 s | Quarry and open-road wind with a distant working-yard hum |
| S_RelayWind | 2 | 18.00 s | Wind across a snow or highland route |
| S_PortAir | 2 | 18.00 s | Low distant plant, steel resonance and coastal air |
| S_Select | 1 | 0.17 s | District, format and difficulty changes |
| S_Confirm | 1 | 0.61 s | Confirming deployment or entering the driving school |
| S_DispatchTheme | 2 | 21.82 s | Original eight-bar electric tine and bass motif at 88 BPM, composed for the district briefing. Fades as the driver deploys. |

The combat cues are synthesized too. `unreal/DustCircuit/Tools/Production/author_combat_cues.py` writes S_HitConfirm, S_Elimination, S_HullLow and S_LevelUp and imports them when run in the Unreal Python commandlet with `-AllowCommandletAudio -AudioMixer`.

Run `python author_dispatch.py` to generate the briefing score. The score wraps its note tails and stereo delays across the loop boundary.

The in-match track is MintoDog's 128-second *Darkness Road*, licensed under CC0. Its lossless source lives in `Music`. Run `Tools/import_race_music.py` through the Unreal Python commandlet to import it as a looping SoundWave. Options → Music volume controls both the briefing and the in-match score. [Source and license](MUSIC-CREDITS.txt)

Gameplay effects for collisions, crates, loot and missile launches have their own source files and credits. [Race sound effects](../race-audio/CREDITS.txt)
