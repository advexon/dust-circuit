"""Render the buggy powertrain masters using NumPy and SciPy. No sampled recordings."""
from pathlib import Path
import wave

import numpy as np
from scipy.signal import butter, sosfreqz

OUTPUT = Path(__file__).resolve().parent / "Waves"
RATE = 48000
SECONDS = 4


def band(signal, low, high):
    """Filter in the periodic domain so resonator tails continue through a loop."""
    frequencies = np.fft.rfftfreq(len(signal), 1 / RATE)
    sos = butter(2, (low, high), btype="bandpass", fs=RATE, output="sos")
    _, response = sosfreqz(sos, worN=frequencies, fs=RATE)
    return np.fft.irfft(np.fft.rfft(signal) * response, n=len(signal))


def circular_add(destination, start, burst):
    indices = (start + np.arange(len(burst))) % len(destination)
    destination[indices] += burst


def engine(rpm, loaded, seed):
    """Four cylinders fire once each across two crank revolutions."""
    rng = np.random.default_rng(seed)
    frames = RATE * SECONDS
    firings = int(rpm * 2 / 60 * SECONDS)
    spacing = frames / firings
    combustion = np.zeros(frames)
    lifters = np.zeros(frames)
    air_gate = np.zeros(frames)
    t = np.arange(round(.043 * RATE)) / RATE
    trim = (1.02, .97, 1.07, .94) if loaded else (1.03, .86, 1.1, 1.01)
    for event in range(firings):
        cycle = event / firings
        # Slow changes of crank speed and cylinder-to-cylinder compression.
        wander = np.sin(6*np.pi*cycle) + .4*np.sin(10*np.pi*cycle + .61)
        start = round(spacing * (event + .31 + (.035 if loaded else .10)*wander
                                 + rng.normal(0, .004 if loaded else .012)))
        pressure = trim[event % 4] * rng.normal(1, .035 if loaded else .075)
        tail = (.00235 if loaded else .0038) * rng.uniform(.90, 1.11)
        opening = .00028 if loaded else .00062
        wavefront = (1 - np.exp(-t / opening)) * np.exp(-t / tail)
        reflection = .19 * (1 - np.exp(-t / .0017)) * np.exp(-t / .006)
        circular_add(combustion, start, pressure * (wavefront - reflection))
        circular_add(air_gate, start, pressure * np.exp(-t / (.0020 if loaded else .0034)))
        # Tappet closes after the exhaust event with two small block resonances.
        tap = (np.sin(2*np.pi*2190*t) + .63*np.sin(2*np.pi*3040*t)) * np.exp(-t/.00105)
        circular_add(lifters, start + round(spacing*.46), pressure * tap * rng.uniform(.7, 1.2))

    # Unequal header lengths and the reflected wave in the silencer.
    header = combustion + .38*np.roll(combustion, round(.0026*RATE)) - .22*np.roll(combustion, round(.0052*RATE))
    body = band(header, 32, 850 if loaded else 590)
    outlet = band(np.tanh(header*(2.35 if loaded else 1.65)), 95, 2800 if loaded else 1200)
    intake = band(rng.normal(0, 1, frames), 460 if loaded else 275, 2650 if loaded else 1440)
    airflow = intake * (.14 + air_gate)
    chassis = band(header, 120, 350)
    sample = .93*body + (.65 if loaded else .35)*outlet + .23*chassis
    sample += (.14 if loaded else .077)*airflow + (.026 if loaded else .018)*lifters
    sample = band(sample, 28, 6500)
    # Zero crossing with a gentle slope makes even players that start mid-mix unobtrusive.
    middle = np.arange(frames // 4, frames // 2)
    crossings = middle[(sample[middle-1] <= 0) & (sample[middle] > 0)]
    seam = crossings[np.argmin(np.abs(sample[crossings]) + np.abs(sample[crossings] - sample[crossings-1]))]
    return np.roll(sample, -int(seam))


def gear_engagement():
    rng = np.random.default_rng(91277)
    t = np.arange(round(.205*RATE)) / RATE
    sample = np.zeros_like(t)
    for onset, strength, pitch in ((.011, 1, 1.0), (.036, .47, .79), (.061, .19, .68)):
        u = np.maximum(t-onset, 0)
        env = (1 - np.exp(-u/.0015)) * np.exp(-u/.021)
        gear = .55*np.sin(2*np.pi*pitch*214*u) + .32*np.sin(2*np.pi*pitch*448*u)
        gear += .17*np.sin(2*np.pi*pitch*1050*u)
        grit = band(rng.normal(0, 1, len(t)), 720, 3600)
        sample += strength * env * (gear + .61*np.exp(-u/.0048)*grit)
    return sample * np.minimum(1, (t[-1]-t)/.018)


def save(name, sample, target_db, loop=False):
    sample -= sample.mean()
    sample *= min(10**(target_db/20) / np.sqrt(np.mean(sample**2)), .83/np.abs(sample).max())
    pcm = np.rint(sample*32767).astype("<i2")
    if loop:
        assert abs(int(pcm[0])-int(pcm[-1])) < np.percentile(np.abs(np.diff(pcm.astype(float))), 90)
    OUTPUT.mkdir(parents=True, exist_ok=True)
    with wave.open(str(OUTPUT/(name+".wav")), "wb") as wav:
        wav.setparams((1, 2, RATE, 0, "NONE", "not compressed"))
        wav.writeframes(pcm.tobytes())


if __name__ == "__main__":
    save("S_EngineIdle", engine(1200, False, 18832), -13.8, True)
    save("S_EngineLoad", engine(3600, True, 77063), -12.6, True)
    save("S_EngineShift", gear_engagement(), -18.5)
