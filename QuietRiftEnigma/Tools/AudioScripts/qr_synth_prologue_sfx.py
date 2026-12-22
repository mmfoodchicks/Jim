"""Quiet Rift: Enigma -- synthesised placeholder sound for the prologue.

Writes 48 kHz, 24-bit mono WAVs into Saved/QRPrologueAudio/{SFX,Amb,Music}
(PROLOGUE_DESIGN.md 10.5, 10.6). Needs numpy only. No speech is made
here. Every run gives the same files (fixed seed).

    python Tools/AudioScripts/qr_synth_prologue_sfx.py            # write everything
    python Tools/AudioScripts/qr_synth_prologue_sfx.py --check    # write, then verify
    python Tools/AudioScripts/qr_synth_prologue_sfx.py --only SFX_Tinnitus AMB_RingHum
    python Tools/AudioScripts/qr_synth_prologue_sfx.py --out some/dir

Then import in the editor with qr_import_prologue_audio.run().
"""
import argparse
import os
import sys
import wave

import numpy as np

SR = 48000
ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
DEFAULT_OUT = os.path.join(ROOT, "Saved", "QRPrologueAudio")
TAU = 2.0 * np.pi


def rng(name):
    return np.random.default_rng(abs(hash_name(name)) % (2 ** 32))


def hash_name(name):
    value = 2166136261
    for ch in name.encode():
        value = ((value ^ ch) * 16777619) & 0xFFFFFFFF
    return value


def t_axis(seconds):
    return np.arange(int(round(seconds * SR))) / SR


def db(value):
    return 10.0 ** (value / 20.0)


def normalise(x, peak_db):
    peak = np.max(np.abs(x))
    return x if peak <= 0 else x * (db(peak_db) / peak)


def fade(x, fade_in=0.005, fade_out=0.02):
    x = x.copy()
    a, b = int(fade_in * SR), int(fade_out * SR)
    if a > 0:
        x[:a] *= np.linspace(0.0, 1.0, a)
    if b > 0:
        x[-b:] *= np.linspace(1.0, 0.0, b)
    return x


def whole(freq, seconds):
    """Nearest frequency with a whole number of cycles in the loop."""
    return max(1.0, round(freq * seconds)) / seconds


def fft_band(x, low, high, edge=0.15):
    """Band-pass by a smooth mask in the frequency domain (circular, so a
    noise loop filtered this way still loops)."""
    spectrum = np.fft.rfft(x)
    freqs = np.fft.rfftfreq(len(x), 1.0 / SR)
    mask = np.ones_like(freqs)
    if low > 0:
        mask *= 1.0 / (1.0 + (low / np.maximum(freqs, 1e-6)) ** (2.0 / edge))
    if high > 0:
        mask *= 1.0 / (1.0 + (freqs / high) ** (2.0 / edge))
    return np.fft.irfft(spectrum * mask, len(x))


def coloured(name, seconds, slope):
    """Noise with a 1/f^slope power spectrum: 1 = pink, 2 = brown. Periodic."""
    n = int(round(seconds * SR))
    spectrum = np.fft.rfft(rng(name).standard_normal(n))
    freqs = np.fft.rfftfreq(n, 1.0 / SR)
    freqs[0] = freqs[1]
    spectrum = spectrum / freqs ** (slope / 2.0)
    # Nothing below 20 Hz: it is inaudible and reads as a DC offset.
    spectrum[freqs < 20.0] = 0.0
    return np.fft.irfft(spectrum, n)


def swept_lowpass(x, cutoff_hz):
    """One-pole low-pass, twice, with a per-sample cutoff."""
    coeff = 1.0 - np.exp(-TAU * np.clip(cutoff_hz, 5.0, SR * 0.45) / SR)
    out = np.empty_like(x)
    a = b = 0.0
    for i in range(len(x)):
        a += coeff[i] * (x[i] - a)
        b += coeff[i] * (a - b)
        out[i] = b
    return out


def resonator(x, freq, q):
    """Two-pole resonant band-pass."""
    w = TAU * freq / SR
    r = 1.0 - w / (2.0 * q)
    b1, b2 = 2.0 * r * np.cos(w), -r * r
    out = np.zeros_like(x)
    y1 = y2 = 0.0
    for i in range(len(x)):
        y = x[i] + b1 * y1 + b2 * y2
        out[i] = y
        y2, y1 = y1, y
    return out * (1.0 - r)


def phase_of(freq_hz):
    return TAU * np.cumsum(freq_hz) / SR


def saw(freq, t, harmonics=14, rolloff=1.6):
    """Band-limited saw: harmonics fall away faster than a raw saw, which
    stands in for the low-pass."""
    out = np.zeros_like(t)
    for h in range(1, harmonics + 1):
        if freq * h > SR * 0.45:
            break
        out += np.sin(TAU * freq * h * t) / h ** rolloff
    return out


# ── Recipes ───────────────────────────────────────────────────────

def general_alarm():
    # Seven short blasts and one long: the maritime general emergency signal.
    pattern = [(0.9, 0.5)] * 7 + [(3.5, 0.0)]
    total = sum(on + off for on, off in pattern)
    t = t_axis(total)
    vibrato = 1.0 + 0.01 * np.sin(TAU * 6.0 * t)
    ph = phase_of(440.0 * vibrato)
    tone = np.sin(ph) + 0.25 * np.sin(2 * ph) + 0.5 * np.sin(3 * ph)
    gate = np.zeros_like(t)
    clock = 0.0
    for on, off in pattern:
        a, b = int(clock * SR), int((clock + on) * SR)
        gate[a:b] = fade(np.ones(b - a), 0.015, 0.03)
        clock += on + off
    return normalise(np.tanh(1.6 * tone) * gate, -3.0)


def tinnitus():
    seconds = 12.0
    t = t_axis(seconds)
    drift = 1.0 + 0.25 * np.sin(TAU * whole(0.2, seconds) * t)
    x = np.sin(TAU * whole(6800.0, seconds) * t) + 0.3 * np.sin(TAU * whole(7100.0, seconds) * t)
    return normalise(x * drift, -26.0)


def sub_thump():
    seconds = 1.9
    t = t_axis(seconds)
    freq = 55.0 * (24.0 / 55.0) ** np.clip(t / 1.4, 0.0, 1.0)
    body = np.sin(phase_of(freq)) * np.exp(-t / 0.45)
    click = rng("thump").standard_normal(len(t)) * np.exp(-t / 0.006) * (t < 0.02)
    return normalise(fade(np.tanh(2.2 * body + 0.8 * click), 0.001, 0.2), -1.0)


def hull_groan():
    seconds = 4.0
    t = t_axis(seconds)
    noise = coloured("groan", seconds, 2.0)
    noise /= np.max(np.abs(noise))
    out = np.zeros_like(t)
    # The +-8 % drift is done by reading the resonated noise at a wandering rate.
    for freq, gain in ((62.0, 1.0), (91.0, 0.8), (138.0, 0.6)):
        out += gain * resonator(noise, freq, 12.0)
    rate = 1.0 + 0.08 * np.sin(TAU * t / 4.0 + 0.7)
    read = np.cumsum(rate)
    read = read / read[-1] * (len(t) - 1)
    out = np.interp(read, np.arange(len(t)), out)
    swell = 0.55 + 0.45 * np.sin(TAU * 0.4 * t) ** 2
    return normalise(fade(out * swell, 0.3, 0.9), -4.0)


def decompression():
    # Sound dying with the air: the filter closes while the level falls to nothing.
    seconds = 3.4
    t = t_axis(seconds)
    noise = coloured("decomp", seconds, 1.0)
    cutoff = 9000.0 * (150.0 / 9000.0) ** np.clip(t / 3.2, 0.0, 1.0)
    level = db(-60.0 * t / seconds)
    return normalise(fade(swept_lowpass(noise, cutoff) * level, 0.004, 0.3), -2.0)


def heartbeat(bpm):
    beats = max(1, int(round(8.0 * bpm / 60.0)))
    period = 60.0 / bpm
    t = t_axis(beats * period)
    out = np.zeros_like(t)

    def thud(at, freq, gain):
        local = t - at
        live = (local >= 0) & (local < 0.22)
        out[live] += gain * np.sin(TAU * freq * local[live]) * np.exp(-local[live] / 0.045) * np.minimum(local[live] / 0.004, 1.0)

    for beat in range(beats):
        thud(beat * period + 0.02, 45.0, 1.0)                              # lub
        thud(beat * period + 0.02 + min(0.30, period * 0.34), 60.0, 0.7)   # dub
    return normalise(out, -6.0)


def ring_hum_raw(seconds=21.2):
    # Whole cycles in 21.2 s, so the ship breathes exactly once a rotation.
    t = t_axis(seconds)
    hum = np.sin(TAU * whole(48.0, seconds) * t) + 0.5 * np.sin(TAU * whole(96.0, seconds) * t + 0.4)
    breath = 0.6 + 0.4 * np.sin(TAU * t / seconds)
    rumble = np.sin(TAU * whole(33.0, seconds) * t) * breath
    return hum * 0.6 + rumble * 0.8


def ring_hum():
    return normalise(ring_hum_raw(), -9.0)


def despin():
    # The hum read back at a falling rate: 100 % to 40 % over six seconds.
    seconds = 6.0
    source = ring_hum_raw(21.2)
    rate = np.linspace(1.0, 0.4, int(seconds * SR))
    read = np.cumsum(rate)
    out = np.interp(read, np.arange(len(source)), source)
    return normalise(fade(out * np.linspace(1.0, 0.0, len(out)) ** 0.6, 0.01, 0.5), -6.0)


def servo():
    seconds = 1.6
    t = t_axis(seconds)
    freq = np.linspace(220.0, 330.0, len(t))
    ph = phase_of(freq)
    out = sum(np.sin(h * ph) / h ** 1.8 for h in range(1, 9))
    return normalise(fade(out * (0.85 + 0.15 * np.sin(TAU * 31.0 * t)), 0.05, 0.12), -8.0)


def seal_hiss():
    seconds = 1.2
    t = t_axis(seconds)
    out = fft_band(rng("hiss").standard_normal(len(t)), 3000.0, 8000.0) * np.exp(-t / 0.35)
    return normalise(fade(out, 0.01, 0.2), -8.0)


def iv_pump():
    seconds = 1.2
    t = t_axis(seconds)
    out = np.zeros_like(t)
    for at in (0.05, 0.45, 0.85):
        local = t - at
        live = (local >= 0) & (local < 0.06)
        out[live] += np.sin(TAU * 1900.0 * local[live]) * np.exp(-local[live] / 0.008)
    return normalise(out, -14.0)


def pyro_bang():
    seconds = 0.6
    t = t_axis(seconds)
    burst = rng("pyro").standard_normal(len(t)) * np.exp(-t / 0.012) * (t < 0.03)
    thump = np.sin(TAU * 80.0 * t) * np.exp(-t / 0.09)
    return normalise(fade(np.tanh(2.5 * burst + 1.6 * thump), 0.0005, 0.1), -1.0)


SONG_NOTES = {"D3": 146.83, "F3": 174.61, "A3": 220.0, "C4": 261.63, "D4": 293.66, "F#3": 185.0}
# Thirteen pulses, irregular but repeating. The first four notes are the
# motif MUS_FirstLight opens with.
SONG = [("D3", 0.00), ("A3", 0.52), ("F3", 0.93), ("D4", 1.47), ("C4", 2.08), ("A3", 2.36), ("D3", 2.95),
        ("F3", 3.31), ("A3", 3.74), ("D4", 4.20), ("C4", 4.61), ("F3", 4.98), ("D3", 5.30)]


def pulse_note(t, at, freq, attack, decay):
    local = t - at
    live = local >= 0
    env = np.zeros_like(t)
    env[live] = np.minimum(local[live] / attack, 1.0) * np.exp(-np.maximum(local[live] - attack, 0.0) / decay)
    return env * (np.sin(TAU * freq * t) + 0.3 * np.sin(TAU * 2.0 * freq * t) + 0.12 * np.sin(TAU * 3.01 * freq * t))


def the_song():
    seconds = 6.0
    t = t_axis(seconds)
    out = np.zeros_like(t)
    for note, at in SONG:
        out += pulse_note(t, at, SONG_NOTES[note], 0.09, 0.28)
    return normalise(fade(out, 0.01, 0.4), -6.0)


def breath_bursts(times, seconds, name):
    """Inhale 0.35 s, exhale 0.30 s; times are the inhale starts."""
    t = t_axis(seconds)
    noise = rng(name).standard_normal(len(t))
    env = np.zeros_like(t)
    for at, scale in times:
        for start, length, gain in ((at, 0.35 * scale, 1.0), (at + 0.40 * scale, 0.30 * scale, 0.7)):
            local = (t - start) / max(length, 1e-3)
            live = (local >= 0) & (local <= 1)
            env[live] += gain * np.sin(np.pi * local[live]) ** 2
    return fft_band(noise, 600.0, 2500.0, 0.3) * env


def breath_placeholder():
    # Twelve seconds, speeding from about 0.5 to 1.6 breaths a second.
    seconds, clock, times = 12.0, 0.2, []
    while clock < seconds - 0.7:
        rate = 0.5 + 1.1 * (clock / seconds)
        times.append((clock, min(1.0, 0.85 / (rate * 0.75 + 0.2))))
        clock += 1.0 / rate
    return normalise(breath_bursts(times, seconds, "breath"), -10.0)


def gasp_placeholder():
    seconds = 0.8
    t = t_axis(seconds)
    noise = fft_band(rng("gasp").standard_normal(len(t)), 700.0, 3200.0, 0.3)
    env = np.minimum(t / 0.05, 1.0) * np.exp(-np.maximum(t - 0.3, 0.0) / 0.12)
    return normalise(fade(noise * env, 0.002, 0.1), -6.0)


def engine_rumble():
    seconds = 8.0
    t = t_axis(seconds)
    noise = fft_band(coloured("engine", seconds, 2.0), 22.0, 160.0, 0.3)
    return normalise(fade(noise * (0.75 + 0.25 * np.sin(TAU * 0.9 * t)), 0.25, 1.2), -4.0)


def entry_roar():
    seconds = 12.0
    t = t_axis(seconds)
    noise = coloured("entry", seconds, 1.4)
    cutoff = 300.0 + 3200.0 * np.sin(np.pi * np.clip(t / seconds, 0, 1)) ** 2
    swell = np.sin(np.pi * np.clip(t / seconds, 0, 1)) ** 1.5
    return normalise(fade(swept_lowpass(noise, cutoff) * swell, 0.3, 1.5), -3.0)


def retro_roar():
    seconds = 0.4
    t = t_axis(seconds)
    noise = fft_band(rng("retro").standard_normal(len(t)), 80.0, 5000.0, 0.3)
    return normalise(fade(np.tanh(3.0 * noise / np.max(np.abs(noise))), 0.01, 0.05), -2.0)


def wind_howl():
    seconds = 10.0
    t = t_axis(seconds)
    noise = coloured("wind", seconds, 1.0)
    cutoff = 700.0 + 500.0 * np.sin(TAU * 0.23 * t) + 250.0 * np.sin(TAU * 0.61 * t + 1.0)
    out = swept_lowpass(noise, cutoff) * (0.7 + 0.3 * np.sin(TAU * 0.17 * t + 2.0))
    return normalise(fade(out, 0.8, 1.5), -6.0)


def pad(freqs, seconds, detune=0.004, loop=False):
    t = t_axis(seconds)
    out = np.zeros_like(t)
    for freq in freqs:
        for shift in (-detune, detune):
            f = freq * (1.0 + shift)
            out += saw(whole(f, seconds) if loop else f, t)
    return out


D_MINOR = (73.42, 110.0, 146.83, 174.61, 220.0)


def music_ship():
    # Warm, slightly too calm. Whole cycles throughout, so it loops.
    seconds = 90.0
    t = t_axis(seconds)
    low = pad(D_MINOR[:3], seconds, loop=True) * (0.7 + 0.3 * np.sin(TAU * t / 30.0))
    high = pad(D_MINOR[3:], seconds, loop=True) * (0.5 + 0.5 * np.sin(TAU * t / 45.0 + 1.3)) ** 2
    return normalise(low + 0.6 * high, -12.0)


def music_fall():
    # One held note to the full pad by the first blue sky (30 s in), then
    # it stops dead: the table cuts it at F11, the file ends with no tail.
    seconds = 66.0
    t = t_axis(seconds)
    grow = np.clip(t / 30.0, 0.0, 1.0)
    out = pad((73.42,), seconds) + grow * pad((110.0, 146.83), seconds) + grow ** 2 * pad((174.61, 220.0, 293.66), seconds) * 0.8
    out *= 0.35 + 0.65 * np.clip(t / 38.0, 0.0, 1.0)
    return normalise(fade(out, 1.5, 0.004), -6.0)


def music_first_light():
    # The Song's first four notes, then D minor resolving to D major.
    seconds = 14.0
    t = t_axis(seconds)
    out = np.zeros_like(t)
    for (note, _), at in zip(SONG[:4], (0.0, 0.9, 1.7, 2.6)):
        out += pulse_note(t, at, SONG_NOTES[note] * 2.0, 0.12, 0.9)
    minor = pad((73.42, 146.83, 174.61, 220.0), seconds) * np.clip((t - 2.6) / 2.0, 0, 1) * np.clip((8.5 - t) / 2.5, 0, 1)
    major = pad((73.42, 146.83, 185.0, 220.0, 293.66), seconds) * np.clip((t - 6.5) / 2.5, 0, 1)
    out = out * 0.9 + 0.35 * minor + 0.4 * major
    return normalise(fade(out, 0.01, 3.5), -6.0)


# name -> (folder, recipe, loops)
SOUNDS = {
    "SFX_GeneralAlarm": ("SFX", general_alarm, False),
    "SFX_Tinnitus": ("SFX", tinnitus, True),
    "SFX_SubThump": ("SFX", sub_thump, False),
    "SFX_HullGroan": ("SFX", hull_groan, False),
    "SFX_Decompression": ("SFX", decompression, False),
    "SFX_Heartbeat_60": ("SFX", lambda: heartbeat(60), True),
    "SFX_Heartbeat_90": ("SFX", lambda: heartbeat(90), True),
    "SFX_Heartbeat_120": ("SFX", lambda: heartbeat(120), True),
    "SFX_Heartbeat_140": ("SFX", lambda: heartbeat(140), True),
    "SFX_Despin": ("SFX", despin, False),
    "SFX_Servo": ("SFX", servo, False),
    "SFX_SealHiss": ("SFX", seal_hiss, False),
    "SFX_IVPump": ("SFX", iv_pump, False),
    "SFX_PyroBang": ("SFX", pyro_bang, False),
    "SFX_TheSong": ("SFX", the_song, False),
    "SFX_BreathPlaceholder": ("SFX", breath_placeholder, True),
    "SFX_GaspPlaceholder": ("SFX", gasp_placeholder, False),
    "SFX_EngineRumble": ("SFX", engine_rumble, False),
    "SFX_EntryRoar": ("SFX", entry_roar, False),
    "SFX_RetroRoar": ("SFX", retro_roar, False),
    "SFX_WindHowl": ("SFX", wind_howl, False),
    "AMB_RingHum": ("Amb", ring_hum, True),
    "MUS_Prologue_Ship": ("Music", music_ship, True),
    "MUS_Prologue_Fall": ("Music", music_fall, False),
    "MUS_FirstLight": ("Music", music_first_light, False),
}

# name -> (seconds, tolerance) the design asks for.
EXPECTED_SECONDS = {
    "SFX_GeneralAlarm": (13.3, 0.05), "SFX_Tinnitus": (12.0, 0.001), "SFX_SubThump": (1.9, 0.01),
    "SFX_HullGroan": (4.0, 0.01), "SFX_Decompression": (3.4, 0.01), "SFX_Heartbeat_60": (8.0, 0.001),
    "SFX_Heartbeat_90": (8.0, 0.001), "SFX_Heartbeat_120": (8.0, 0.001), "SFX_Heartbeat_140": (8.0, 0.3),
    "SFX_Despin": (6.0, 0.01), "SFX_Servo": (1.6, 0.01), "SFX_SealHiss": (1.2, 0.01), "SFX_IVPump": (1.2, 0.01),
    "SFX_PyroBang": (0.6, 0.01), "SFX_TheSong": (6.0, 0.01), "SFX_BreathPlaceholder": (12.0, 0.01),
    "SFX_GaspPlaceholder": (0.8, 0.01), "SFX_EngineRumble": (8.0, 0.01), "SFX_EntryRoar": (12.0, 0.01),
    "SFX_RetroRoar": (0.4, 0.01), "SFX_WindHowl": (10.0, 0.01), "AMB_RingHum": (21.2, 0.0001),
    "MUS_Prologue_Ship": (90.0, 0.001), "MUS_Prologue_Fall": (66.0, 0.01), "MUS_FirstLight": (14.0, 0.01),
}


def write_wav(path, samples):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    clipped = np.clip(samples, -1.0, 1.0)
    ints = np.round(clipped * 8388607.0).astype("<i4")
    frames = ints.view(np.uint8).reshape(-1, 4)[:, :3].tobytes()
    with wave.open(path, "wb") as out:
        out.setnchannels(1)
        out.setsampwidth(3)
        out.setframerate(SR)
        out.writeframes(frames)


def read_wav(path):
    with wave.open(path, "rb") as src:
        assert src.getnchannels() == 1 and src.getsampwidth() == 3 and src.getframerate() == SR, path
        raw = np.frombuffer(src.readframes(src.getnframes()), dtype=np.uint8).reshape(-1, 3)
    ints = raw[:, 0].astype(np.int32) | (raw[:, 1].astype(np.int32) << 8) | (raw[:, 2].astype(np.int8).astype(np.int32) << 16)
    return ints / 8388607.0


def check(out_dir, names):
    """Reads each file back and tests length, level and loop seam."""
    problems = 0
    print("%-24s %8s %8s %8s  %s" % ("file", "seconds", "peak dB", "rms dB", "loop seam / notes"))
    for name in names:
        folder, _, loops = SOUNDS[name]
        x = read_wav(os.path.join(out_dir, folder, name + ".wav"))
        seconds = len(x) / SR
        peak = float(np.max(np.abs(x)))
        rms = float(np.sqrt(np.mean(x * x)))
        notes = []
        want, tolerance = EXPECTED_SECONDS[name]
        if abs(seconds - want) > tolerance:
            notes.append("LENGTH (want %.3f)" % want)
        if not np.all(np.isfinite(x)) or peak >= 0.9999:
            notes.append("CLIPPED")
        if peak < db(-40.0) or rms < db(-70.0):
            notes.append("NEAR SILENT")
        if abs(float(np.mean(x))) > 0.01:
            notes.append("DC OFFSET")
        if loops:
            # Wrapping from the last sample to the first must be no bigger a
            # step than the sound makes anywhere else, in value and in slope.
            step = np.abs(np.diff(x))
            seam = abs(x[0] - x[-1])
            bend = abs((x[1] - x[0]) - (x[0] - x[-1]))
            worst_bend = float(np.max(np.abs(np.diff(x, 2)))) if len(x) > 2 else 0.0
            ok = seam <= float(np.max(step)) * 1.05 + 1e-6 and bend <= worst_bend * 1.05 + 1e-6
            notes.append("seam %.5f (largest step inside %.5f)%s" % (seam, float(np.max(step)), "" if ok else " CLICK"))
        else:
            # A one-shot must start and end at rest.
            if abs(x[0]) > 0.02 or abs(x[-1]) > 0.02:
                notes.append("STARTS OR ENDS OFF ZERO (%.3f, %.3f)" % (x[0], x[-1]))
        bad = any(n.isupper() or "CLICK" in n or n.split(" ")[0].isupper() for n in notes)
        problems += 1 if bad else 0
        print("%-24s %8.3f %8.1f %8.1f  %s" % (name, seconds, 20 * np.log10(max(peak, 1e-9)), 20 * np.log10(max(rms, 1e-9)), "; ".join(notes)))
    print("%d file(s) checked, %d with problems" % (len(names), problems))
    return problems


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--out", default=DEFAULT_OUT)
    parser.add_argument("--only", nargs="*", default=None, help="sound names to build")
    parser.add_argument("--check", action="store_true", help="read the files back and verify them")
    args = parser.parse_args()
    names = list(SOUNDS) if not args.only else args.only
    unknown = [n for n in names if n not in SOUNDS]
    if unknown:
        print("unknown sound(s): " + " ".join(unknown))
        return 2
    for name in names:
        folder, recipe, _ = SOUNDS[name]
        path = os.path.join(args.out, folder, name + ".wav")
        write_wav(path, recipe())
        print("wrote " + os.path.relpath(path, ROOT))
    return 1 if args.check and check(args.out, names) else 0


if __name__ == "__main__":
    sys.exit(main())
