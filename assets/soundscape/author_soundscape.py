"""Build Dust Circuit's original interface and atmosphere sounds. No source recordings are used."""
from pathlib import Path
import wave

import numpy as np
from scipy.signal import butter, sosfilt

RATE = 44100
TAU = 2 * np.pi
OUT = Path(__file__).resolve().parent / "Waves"
OUT.mkdir(exist_ok=True)


def write(name, audio, peak):
    audio = audio - audio.mean(axis=0)
    audio *= peak / max(abs(audio).max(), 1e-8)
    pcm = (np.clip(audio, -1, 1) * 32767).astype("<i2")
    with wave.open(str(OUT / (name + ".wav")), "wb") as dest:
        dest.setparams((1 if pcm.ndim == 1 else pcm.shape[1], 2, RATE, 0, "NONE", "PCM"))
        dest.writeframes(pcm.tobytes())


def filtered(noise, low, high):
    return sosfilt(butter(2, [low, high], btype="bandpass", fs=RATE, output="sos"), noise)


def burst(t, at, rise, release):
    age = np.maximum(0, t - at)
    return (1 - np.exp(-age / rise)) * np.exp(-age / release) * (t >= at)


def interface(name, deploy):
    t = np.arange(int(RATE * (.61 if deploy else .17))) / RATE
    n = np.random.default_rng(51).standard_normal(len(t))
    click = filtered(n, 850, 3600) * burst(t, .002, .001, .014)
    a = .44 * click + .24 * np.sin(TAU * 590 * t) * burst(t, .005, .005, .027)
    if deploy:
        for start, note in [(.035, 329.63), (.115, 493.88)]:
            a += .16 * np.sin(TAU * note * (t - start)) * burst(t, start, .009, .075)
    write(name, a, .60)


def atmosphere(name, seed, weather):
    # Use a periodic equal-power crossfade so a looping bed has no identifiable seam.
    rng = np.random.default_rng(seed)
    span = 18
    fade = 2
    samples = (span + fade) * RATE
    t = np.arange(samples) / RATE
    slow = .48 + .24 * np.sin(TAU * .102 * t + .7) + .13 * np.sin(TAU * .176 * t)
    base = rng.standard_normal(samples)
    gust = filtered(base, 95, 1350 if weather == "snow" else 960) * slow
    channels = []
    for i in range(2):
        n = rng.standard_normal(samples)
        air = filtered(n, 1100, 4500 if weather == "snow" else 3200)
        bed = .44 * gust + (.055 + .035 * slow) * air
        if weather == "harbor":
            # A distant, slow electric drive and a pair of separated steel resonances.
            bed += .014 * slow * np.sin(TAU*96*t + i*.42) + .007 * np.sin(TAU*144*t)
            for start, pitch in [(4.1, 318),(11.6, 244)]:
                bed += .026*np.sin(TAU*(pitch+i*.8)*t)*burst(t,start,.008,.65)
        elif weather == "yard":
            bed += .009 * np.sin(TAU*73.4*t+i*.4) * (.62+.21*np.sin(TAU*.12*t))
        else:
            bed += .025*np.sin(TAU*(570*t+17*np.sin(TAU*.14*t))) * slow**3
        tail = fade * RATE
        angle = np.linspace(0,np.pi/2,tail)
        bed[:tail] = bed[span*RATE:]*np.cos(angle) + bed[:tail]*np.sin(angle)
        channels.append(bed[:span*RATE])
    write(name, np.column_stack(channels), .46)


if __name__ == "__main__":
    interface("S_Select", False)
    interface("S_Confirm", True)
    for name, seed, area in [("S_CinderAir", 55, "yard"),("S_RelayWind", 887, "snow"),("S_PortAir", 330, "harbor")]:
        atmosphere(name, seed, area)
