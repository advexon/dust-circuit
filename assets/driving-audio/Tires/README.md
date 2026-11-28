# Buggy tire recordings

The six 44.1 kHz, 16-bit mono masters are original procedural audio for Dust Circuit. Each file is five seconds long. Regenerate them with `python author_tires.py` and NumPy. The Unreal importer is `unreal/DustCircuit/Tools/import_tire_audio.py`.

| Surface | Rolling contact | Sliding contact |
| --- | --- | --- |
| Sand | An uneven bed of low drag and grains hitting the tread | A wider spray of grit and a brighter scrape |
| Snow | Soft, grouped crunches under a muffled low rumble | Compacted snow brushing sideways with brief icy creaks |
| Pavement | Smooth road hiss and a tire-block hum | Modulated rubber squeal with two resonant bands |

The source generator forms circular noise and wraps grain decays across the seam. Unreal stores the loops as inline PCM. Run `Tools/Production/verify_tire_mix.py` against the three packaged driving captures to match the sounds in the renderer’s stereo master to these sources. Add `--contact slide` to check lateral slip.
