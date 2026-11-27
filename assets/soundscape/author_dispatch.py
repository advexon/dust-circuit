"""Compose the original 8-bar depot theme and make two boot steps from resonators and seeded noise."""
from pathlib import Path
import wave

import numpy as np
from scipy.signal import butter, sosfilt

RATE = 44100
OUTPUT = Path(__file__).resolve().parent / "Waves"
RNG = np.random.default_rng(71281)


def save(name, samples, peak):
    channels = 1 if samples.ndim == 1 else samples.shape[1]
    pcm = np.round(samples * (peak * 32767 / np.max(np.abs(samples)))).astype("<i2")
    with wave.open(str(OUTPUT / (name + ".wav")), "wb") as file:
        file.setparams((channels, 2, RATE, len(pcm), "NONE", "not compressed"))
        file.writeframes(pcm.tobytes())


def theme():
    beat = 60 / 88
    length = round(32 * beat * RATE)
    track = np.zeros((length, 2))
    # An eight-bar phrase. Dry electric tine, muted octave bass, brushed rim.
    def place(signal, start, pan):
        index = (np.arange(len(signal)) + round(start * beat * RATE)) % length
        track[index, 0] += signal * np.sqrt(1 - pan)
        track[index, 1] += signal * np.sqrt(pan)

    def tine(note, duration, decay):
        t = np.arange(round(duration * RATE)) / RATE
        freq = 440 * 2 ** ((note - 69) / 12)
        phase = 2 * np.pi * freq * t
        struck = np.sin(phase + 1.1 * np.exp(-t * 7) * np.sin(phase * 2)) + .13 * np.sin(phase * 3.002)
        return struck * (1 - np.exp(-t * 210)) * np.exp(-t * decay) * np.minimum(1, (duration - t) * 12)

    for bar, (bass, third, fifth) in enumerate([(38, 53, 57), (38, 53, 60), (34, 53, 58), (34, 50, 57),
                                               (41, 53, 57), (41, 52, 60), (36, 52, 55), (33, 52, 55)]):
        start = bar * 4
        place(tine(bass, 2.25, 1.9) * .43, start, .48)
        for off, note, gain, pan in ((.5, fifth, .22, .62), (1.75, third, .29, .34), (3, fifth+7, .19, .60)):
            signal = tine(note, 2.4, 2.5)
            place(signal * gain, start + off, pan)
            place(signal * gain * .19, start + off + .75, 1-pan)
        for off in (1., 3.):
            t = np.arange(int(.25 * RATE)) / RATE
            brush = sosfilt(butter(2, [1200, 5100], fs=RATE, btype="bandpass", output="sos"), RNG.normal(size=len(t)))
            place(brush * np.exp(-t * 39) * .045, start + off, .55)
    save("S_DispatchTheme", track, .68)


def foot(name, pitch):
    t = np.arange(round(.29 * RATE)) / RATE
    noise = RNG.normal(size=len(t))
    grit = sosfilt(butter(2, [800, 3800], fs=RATE, btype="bandpass", output="sos"), noise)
    contact = np.maximum(0, t-.055)
    heel = np.sin(2*np.pi*(pitch*t + .22*(1-np.exp(-t*35)))) * np.exp(-t*38)
    sole = np.exp(-contact*24) * (1-np.exp(-contact*140))
    save(name, (1-np.exp(-t*320)) * (heel + grit*(.47*np.exp(-t*72) + .55*sole)), .68)


if __name__ == "__main__":
    theme()
    foot("S_BootLeft", 87)
    foot("S_BootRight", 100)
