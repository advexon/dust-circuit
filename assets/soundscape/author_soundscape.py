"""Build Dust Circuit's original mechanical and atmosphere sounds. No source recordings are used."""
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


def door(opening):
    t = np.arange(round(RATE * 1.55)) / RATE
    n = np.random.default_rng(9051 if opening else 1724).standard_normal(len(t))
    vent = filtered(n, 620 if opening else 340, 6000 if opening else 4100)
    panel = filtered(n, 90, 730)
    valve = burst(t, .014, .006, .14) + .43 * burst(t, .20, .09, .23)
    end = .73 if opening else .60
    body = .72 * panel * burst(t, end, .002, .052)
    contact = np.zeros_like(t)
    for start, force in [(end, .64), (end + .043, .35), (.026, .2)]:
        age = t - start
        for freq, decay, gain in [(83, .064, .62),(193, .043, .24),(568, .036, .14)]:
            contact += gain * force * np.sin(TAU * freq * age) * burst(t, start, .0017, decay)
    signal = vent * valve * .6 + body + contact
    write("S_DoorOpen" if opening else "S_DoorClose", signal, .80)


def diesel():
    # Six firing impulses per two crank revolutions. The resonators model the
    # low exhaust voice and upper casting vibration independently.
    rate_hz = 12.5
    seconds = 8
    overlap = round(.16*RATE)
    t = np.arange(seconds * RATE + overlap) / RATE
    rng = np.random.default_rng(6354)
    engine = np.zeros(len(t))
    rng_cylinder = [.99,.91,1.025,.96,.94,1.04]
    for i in range(-12,int((seconds+.16)*rate_hz*3)+1):
        at = i/(rate_hz*3) + .00039*np.sin(TAU*(i%6)/6)
        start = max(0, int(np.floor(at*RATE)))
        end = min(len(t), start+int(.14*RATE))
        a = t[start:end]-at
        env = np.where(a>0, (1-np.exp(-np.maximum(0,a)*960))*np.exp(-np.maximum(0,a)*65),0)
        pulse = np.sin(TAU*(83*a+1.9*(1-np.exp(-np.maximum(0,a)*78))))
        pulse += .36*np.sin(TAU*166*a) + .17*np.sin(TAU*305*a)
        engine[start:end] += rng_cylinder[i%6]*env*pulse
    n = rng.standard_normal(len(t))
    engine += .055*filtered(n,380,1950)*(.7+.3*np.sin(TAU*37.5*t)**4)
    engine += .035*filtered(n,49,165)
    blend = np.linspace(0,1,overlap)
    engine[:overlap] = engine[seconds*RATE:]*(1-blend)+engine[:overlap]*blend
    write("S_CoachEngine", engine[:seconds*RATE], .72)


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
    diesel()
    door(True)
    door(False)
    interface("S_Select", False)
    interface("S_Confirm", True)
    for name, seed, area in [("S_CinderAir", 55, "yard"),("S_RelayWind", 887, "snow"),("S_PortAir", 330, "harbor")]:
        atmosphere(name, seed, area)
