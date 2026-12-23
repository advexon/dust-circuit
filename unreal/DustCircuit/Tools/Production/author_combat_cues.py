"""Author Dust Circuit's hit, elimination, low-hull and level-up sounds without samples.

Uses the same strike voice as author_match_cues.py. Run in Unreal's PythonScript
commandlet with -AllowCommandletAudio and -AudioMixer to generate and import, or
with regular Python to regenerate the WAVs only.
"""
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import author_match_cues as match

NAMES = ("S_HitConfirm", "S_Elimination", "S_HullLow", "S_LevelUp")


def render(folder):
    folder.mkdir(exist_ok=True, parents=True)
    # A dry tick that stays readable under the repeater's five shots a second.
    hit = match.Cue(.11)
    hit.tap(0, .30)
    hit.note(0, 86, .075, .62, attack=.0015, bend=.02)
    # A weighty knock with a rising fifth, distinct from the race-end cues.
    knockout = match.Cue(.62)
    knockout.tap(0, .95)
    knockout.note(0, 45, .34, .70, attack=.002)
    knockout.note(.018, 69, .30, .50, -.2)
    knockout.note(.085, 76, .46, .64, .2)
    # Two flat pulses. Lower and shorter than the storm warning.
    hull = match.Cue(.66)
    for start in (0., .21):
        hull.note(start, 58, .19, .74, -.08, attack=.007, bend=0)
        hull.note(start, 59, .17, .30, .12, attack=.007, bend=0)
    level = match.Cue(1.32)
    for start, key, pan in ((0., 62, -.2), (.09, 69, .2), (.18, 74, -.1), (.27, 78, .15), (.27, 86, 0.)):
        level.note(start, key, .92, .52, pan, attack=.006)
    for name, cue in zip(NAMES, (hit, knockout, hull, level)):
        cue.save(folder / (name + ".wav"))


if __name__ == "__main__":
    try:
        import unreal
    except ImportError:
        unreal = None
    source = Path(__file__).resolve().parents[4] / "assets/soundscape/Waves"
    render(source)
    if unreal:
        match.NAMES = NAMES
        match.import_waves(source, unreal)
