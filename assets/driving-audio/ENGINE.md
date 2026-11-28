# Buggy powertrain audio

The two engine beds model a four-stroke, four-cylinder off-road engine. Each cylinder opens its exhaust valve once every two crank revolutions. The idle model varies crank timing and firing pressure between cylinders. The loaded model adds a shorter pressure rise, brighter exhaust harmonics and more intake air. Both waves include delayed exhaust reflections and mechanical valve closures.

| SoundWave | Reference | Duration | Master RMS |
| --- | --- | ---: | ---: |
| S_EngineIdle | 1,200 RPM, 40 Hz firing order | 4.000 s | −13.8 dBFS |
| S_EngineLoad | 3,600 RPM, 120 Hz firing order | 4.000 s | −12.6 dBFS |
| S_EngineShift | Short gear engagement and clutch take-up | 0.205 s | −18.7 dBFS |

All three mono masters are original, procedurally authored 48 kHz, 16-bit PCM. Rebuild them with `python author_engine.py` using NumPy and SciPy, then run the Unreal Python commandlet on `Tools/import_engine_audio.py`. The idle and loaded SoundWaves loop continuously. Their loop joins differ by 3 and 43 signed 16-bit sample counts respectively, within their normal adjacent-sample variation.

The OffroadCar pawn shifts automatically at 4,300 RPM and downshifts at 2,000 RPM. Its 5,000 RPM redline and forward gear ratios came from the existing buggy blueprint. `Tools/configure_buggy_gearbox.py` applies and validates the upshift setting on that pawn alone.
