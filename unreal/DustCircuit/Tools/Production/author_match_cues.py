"""Author Dust Circuit's grid, storm and results sounds without external samples.

Run in Unreal's PythonScript commandlet with -AllowCommandletAudio and -AudioMixer
to generate and import. Running with regular Python regenerates the WAVs only.
"""
from array import array
from math import cos, exp, pi, sin, tanh, tau
from pathlib import Path
from random import Random
import sys
import wave

RATE = 48000
DEST = "/Game/DustCircuit/Soundscape"
NAMES = ("S_GridTick", "S_GridGo", "S_StormWarning", "S_Victory", "S_Finish")


class Cue:
    def __init__(self, length):
        self.frames = int(length * RATE)
        self.channels = [[0.0] * self.frames for _ in range(2)]

    def note(self, start, key, length, gain, pan=0., attack=.004, bend=.035):
        """A soft strike with a fast metallic octave and a sustained, warmer core."""
        hz = 440. * 2 ** ((key - 69) / 12.)
        left, right = cos((pan + 1) * pi / 4), sin((pan + 1) * pi / 4)
        offset = round(start * RATE)
        for i in range(min(round(length * RATE), self.frames - offset)):
            t = i / RATE
            phase = tau * hz * (t + bend * .024 * (1 - exp(-t / .024)))
            envelope = (1 - exp(-t / attack)) * exp(-4.7 * t / length)
            envelope *= min(1., (length - t) / .025)
            body = sin(phase + .38 * exp(-t / .03) * sin(phase * 2.01))
            metal = .28 * sin(2.005 * phase) + .12 * sin(3.002 * phase)
            sample = gain * envelope * (body + metal * exp(-t / .065))
            self.channels[0][offset + i] += sample * left
            self.channels[1][offset + i] += sample * right

    def tap(self, start, gain):
        """Short filtered noise impulse and a pitch-dropping mechanical click."""
        noise = Random(710)
        low = 0.
        offset = round(start * RATE)
        for i in range(min(round(.12 * RATE), self.frames - offset)):
            t = i / RATE
            low += .29 * (noise.uniform(-1., 1.) - low)
            kick = sin(tau * (104 * t + 3.2 * (1 - exp(-t / .009))))
            hit = gain * (1 - exp(-t / .0007)) * (low * exp(-t / .008) + .66 * kick * exp(-t / .021))
            for channel in self.channels:
                channel[offset + i] += hit

    def save(self, path):
        # Low-level asymmetrical early reflections keep the center image stable.
        dry = self.channels
        out = [array("f", channel) for channel in dry]
        for side, milliseconds in enumerate((39, 53)):
            lag = round(milliseconds * RATE / 1000)
            for i in range(lag, self.frames):
                out[side][i] += .105 * out[1-side][i - lag]
        peak = max(max(map(abs, channel)) for channel in out)
        pcm = array("h")
        for i, frame in enumerate(zip(*out)):
            fade = min(1., (self.frames - 1 - i) / (.055 * RATE))
            for sample in frame:
                pcm.append(round(24500 * fade * tanh(1.2 * sample / peak)))
        if sys.byteorder != "little":
            pcm.byteswap()
        with wave.open(str(path), "wb") as wav:
            wav.setparams((2, 2, RATE, 0, "NONE", "Uncompressed"))
            wav.writeframes(pcm.tobytes())


def render(folder):
    folder.mkdir(exist_ok=True, parents=True)
    tick = Cue(.19)
    tick.tap(0, .48)
    tick.note(0, 74, .145, .82)
    tick.note(.003, 81, .095, .29, -.1)
    go = Cue(.59)
    go.tap(0, .76)
    go.note(0, 50, .42, .58)
    go.note(0, 81, .30, .52, -.17)
    go.note(.052, 86, .43, .72, .12, bend=-.07)
    warning = Cue(.62)
    warning.note(0, 76, .26, .64, -.14, attack=.009, bend=-.05)
    warning.note(.135, 69, .37, .78, .14, attack=.008)
    warning.note(.139, 57, .41, .31)
    victory = Cue(1.73)
    victory.tap(0, .33)
    victory.note(0, 50, .84, .54)
    for start, key, pan in ((0., 69, -.15), (.12, 74, .25), (.24, 78, -.28), (.44, 81, .18)):
        victory.note(start, key, .83, .65, pan)
    victory.note(.44, 62, 1.2, .62, attack=.012)
    victory.note(.45, 74, 1.16, .34, -.2)
    finish = Cue(1.28)
    finish.tap(0, .23)
    finish.note(0, 69, .65, .66, -.12, attack=.009)
    finish.note(.17, 64, .69, .56, .18, attack=.011)
    finish.note(.36, 59, .86, .65, attack=.011)
    finish.note(.36, 62, .86, .24, -.27, attack=.012)
    for name, cue in zip(NAMES, (tick, go, warning, victory, finish)):
        cue.save(folder / (name + ".wav"))


def import_waves(folder, unreal):
    for name in NAMES:
        task = unreal.AssetImportTask()
        task.filename = str(folder / (name + ".wav"))
        task.destination_path = DEST
        task.automated = task.save = task.replace_existing = True
        unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
        asset = unreal.EditorAssetLibrary.load_asset(DEST + "/" + name)
        assert task.imported_object_paths and isinstance(asset, unreal.SoundWave), name
        asset.set_editor_property("looping", False)
        assert asset.get_editor_property("duration") > .1, name
        assert unreal.EditorAssetLibrary.save_loaded_asset(asset, only_if_is_dirty=False), name
        unreal.log(f"RACE_CUE {name} {asset.get_editor_property('duration'):.3f}s")


if __name__ == "__main__":
    try:
        import unreal
    except ImportError:
        unreal = None
    project = Path(__file__).resolve().parents[2]
    source = project.parents[1] / "assets/soundscape/Waves"
    render(source)
    if unreal:
        import_waves(source, unreal)
