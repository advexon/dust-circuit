"""Author circular mono tire contact beds for Dust Circuit using NumPy.

All textures are synthesized from filtered noise and oscillators. Bands and
grain tails wrap across the seam; no third-party recording is embedded.
"""
from pathlib import Path
import wave

import numpy as np

RATE = 44100
SECONDS = 5
SAMPLES = RATE * SECONDS
TIME = np.arange(SAMPLES) / RATE
FREQ = np.fft.rfftfreq(SAMPLES, 1 / RATE)
TAU = 2 * np.pi
ROOT = Path(__file__).resolve().parent


def unit(x):
    return x / np.sqrt(np.mean(x * x))


def band(rng, low, high):
    """Smooth spectral edges prevent ringing. The inverse FFT is circular."""
    spectrum = np.fft.rfft(rng.normal(size=SAMPLES))
    high_pass = 1 / np.sqrt(1 + (low / np.maximum(FREQ, .01)) ** 8)
    low_pass = 1 / np.sqrt(1 + (FREQ / high) ** 10)
    spectrum *= high_pass * low_pass
    spectrum[0] = 0
    return unit(np.fft.irfft(spectrum, n=SAMPLES))


def motion(rng, rate):
    return .5 + .5 * np.tanh(band(rng, .24, rate))


def grains(rng, density, decay, low, high):
    """Scatter short, differently weighted grain bursts through the full ring."""
    impulses = np.zeros(SAMPLES)
    count = int(density * SECONDS)
    np.add.at(impulses, rng.integers(SAMPLES, size=count), rng.uniform(.22, 1, count) ** 2)
    kernel_time = np.arange(round(decay * 8 * RATE)) / RATE
    kernel = (1 - np.exp(-kernel_time / .00055)) * np.exp(-kernel_time / decay)
    envelope = np.fft.irfft(np.fft.rfft(impulses) * np.fft.rfft(kernel, n=SAMPLES), n=SAMPLES)
    return unit(envelope * band(rng, low, high))


def sand(rng, slide):
    # Sand sprays across the tread in short uneven bursts over a continuous rasp.
    scrape = band(rng, 560, 4700) * (.30 + .70 * motion(rng, 14))
    base = band(rng, 94, 570)
    grit = grains(rng, 175 if slide else 92, .0032, 570, 5700)
    if slide:
        return .61 * scrape + .28 * grit + .23 * base + .26 * band(rng, 2100, 7800)
    return .38 * scrape + .24 * grit + .46 * base


def snow(rng, slide):
    # Packed snow has a yielding, low crunch; dry crystals creak under side load.
    compression = band(rng, 76, 300) * (.44 + .56 * motion(rng, 7))
    crunch = grains(rng, 120 if slide else 75, .009, 230, 1250)
    brushing = band(rng, 570, 1900) * (.4 + .6 * motion(rng, 28))
    if slide:
        squeak = np.sin(TAU * 610 * TIME + 4.0 * np.sin(TAU * 5.6 * TIME)
                       + 12 * np.sin(TAU * .8 * TIME))
        crystal = squeak * motion(rng, 5) ** 3 * (.4 + .6 * motion(rng, 27))
        return .28 * compression + .47 * crunch + .37 * brushing + .36 * crystal
    soft = band(rng, 114, 530)
    return .42 * compression + .39 * crunch + .25 * soft + .13 * brushing


def pavement(rng, slide):
    # Tire-block hum on asphalt gives way to stick-slip resonances in a skid.
    phase = TAU * 98 * TIME + .6 * np.sin(TAU * 1.6 * TIME)
    tread = .73 * np.sin(phase) + .28 * np.sin(2 * phase) + .15 * np.sin(3 * phase)
    smooth = band(rng, 105, 710)
    if not slide:
        return .42 * smooth + .34 * tread + .16 * band(rng, 960, 4100)
    sq_phase = TAU * 822 * TIME + 4.0 * np.sin(TAU * 6 * TIME) + 13 * np.sin(TAU * 1.4 * TIME)
    second = TAU * 1271.2 * TIME + 5 * np.sin(TAU * 6.8 * TIME + .45)
    rubber = .57 * np.sin(sq_phase) + .18 * np.sin(2 * sq_phase) + .21 * np.sin(second)
    return .52 * rubber * (.52 + .48 * motion(rng, 6)) + .35 * band(rng, 450, 4200) + .16 * smooth


def write(name, mix, target_db):
    mix -= np.mean(mix)
    mix = unit(np.tanh(.74 * unit(mix))) * 10 ** (target_db / 20)
    # Put the file boundary in a natural, quiet section of the circular waveform.
    difference = np.abs(mix - np.roll(mix, 1))
    seam = int(np.argmin(difference + np.abs(mix) * .2))
    mix = np.roll(mix, -seam)
    assert np.max(np.abs(mix)) <= .94
    pcm = np.round(mix * 32767).astype("<i2")
    result = ROOT / (name + ".wav")
    with wave.open(str(result), "wb") as wav:
        wav.setparams((1, 2, RATE, len(pcm), "NONE", "not compressed"))
        wav.writeframes(pcm.tobytes())
    energy = np.abs(np.fft.rfft(mix)) ** 2
    center = np.dot(energy, FREQ) / energy.sum()
    print(f"{name:22} {SECONDS}s rms={target_db:.1f}dBFS centroid={center:.0f}Hz "
          f"seam={abs(int(pcm[0])-int(pcm[-1]))}LSB")
    return center


if __name__ == "__main__":
    bands = {}
    for index, factory in enumerate((sand, snow, pavement)):
        for slide in (False, True):
            rng = np.random.default_rng(35208 + index * 10 + int(slide))
            name = f"S_Tire{factory.__name__.title()}{'Slide' if slide else 'Roll'}"
            bands[name] = write(name, factory(rng, slide), -16 if slide else -18)
    assert bands["S_TireSnowRoll"] < bands["S_TireSandRoll"]
