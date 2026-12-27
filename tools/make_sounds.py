import argparse
import subprocess
import tempfile
import wave
from pathlib import Path

import numpy as np

RATE = 44100
SLEEP_LOUDNESS = -24.0
ALARM_LOUDNESS = -14.0
PEAK = 0.89


def shaped_noise(rng, count, gain):
    spectrum = np.fft.rfft(rng.standard_normal(count))
    frequency = np.fft.rfftfreq(count, 1 / RATE)
    spectrum *= gain(np.maximum(frequency, 1e-3))
    noise = np.fft.irfft(spectrum, count)
    return noise / np.sqrt(np.mean(noise ** 2))


def band(low, high, slope=2):
    return lambda f: 1 / np.sqrt((1 + (low / f) ** (2 * slope)) * (1 + (f / high) ** (2 * slope)))


def pink(low, high, slope=2):
    shape = band(low, high, slope)
    return lambda f: shape(f) / np.sqrt(f)


def brown(low, high, slope=2):
    shape = band(low, high, slope)
    return lambda f: shape(f) / f


def drift(rng, count, period, depth):
    slow = shaped_noise(rng, count // 512, lambda f: 1.0 * (f * period < 1))
    slow = np.clip(slow / 2.5, -1, 1)
    at = np.arange(count) / 512
    return 1 + depth * np.interp(at, np.arange(len(slow) + 1), np.append(slow, slow[0]))


def add_wrapped(track, start, piece):
    count = len(track)
    at = (int(start) + np.arange(len(piece))) % count
    np.add.at(track, at, piece)


def panned(track, start, piece, pan):
    add_wrapped(track[0], start, piece * np.cos((pan + 1) * np.pi / 4))
    add_wrapped(track[1], start, piece * np.sin((pan + 1) * np.pi / 4))


def ping(frequency, seconds, decay):
    t = np.arange(int(seconds * RATE)) / RATE
    attack = np.minimum(t / 0.0008, 1)
    return np.sin(2 * np.pi * frequency * t) * np.exp(-t / decay) * attack


def stereo_noise(rng, count, gain, width=0.7):
    middle = shaped_noise(rng, count, gain)
    sides = [shaped_noise(rng, count, gain) for _ in range(2)]
    return np.array([middle * (1 - width) + side * width for side in sides])


def rain(rng, seconds=180, brightness=1.0):
    count = seconds * RATE
    track = stereo_noise(rng, count, pink(250, 7000 * brightness)) * 0.8
    track += stereo_noise(rng, count, band(2500, 9000 * brightness)) * 0.22
    track += stereo_noise(rng, count, brown(60, 400)) * 0.25
    track *= drift(rng, count, 9, 0.18)
    for _ in range(int(seconds * 45)):
        size = rng.lognormal(-0.9, 0.8)
        frequency = rng.uniform(900, 4200) * brightness
        panned(track, rng.integers(count), ping(frequency, 0.03, rng.uniform(0.002, 0.007)) * size,
               rng.uniform(-1, 1))
    return track


def thunderstorm(rng, seconds=300):
    count = seconds * RATE
    track = rain(rng, seconds, 0.75) * 0.75
    at = 9.0
    while at < seconds - 6:
        length = rng.uniform(8, 15)
        t = np.arange(int(length * RATE)) / RATE
        near = rng.uniform(0.35, 1)
        envelope = np.zeros_like(t)
        for _ in range(rng.integers(4, 9)):
            begin, rise, fall = rng.uniform(0, length * 0.45), rng.uniform(0.05, 0.7), rng.uniform(0.8, 3)
            since = t - begin
            envelope += (since > 0) * (1 - np.exp(-np.maximum(since, 0) / rise)) * np.exp(
                -np.maximum(since, 0) / fall) * rng.uniform(0.4, 1)
        envelope *= np.minimum((length - t) / 2, 1)
        low = shaped_noise(rng, len(t), brown(28, 130))
        middle = shaped_noise(rng, len(t), pink(90, 420)) * np.exp(-t / 2.2)
        pan = rng.uniform(-0.6, 0.6)
        panned(track, at * RATE, (low * 2.0 + middle * 1.0 * near) * envelope * near, pan)
        at += length * 0.6 + rng.uniform(12, 32)
    return track


def waves(rng, seconds=240):
    count = seconds * RATE
    t = np.arange(count) / RATE
    track = stereo_noise(rng, count, brown(40, 260)) * 0.32
    hiss = stereo_noise(rng, count, pink(500, 6500))
    wash = stereo_noise(rng, count, pink(120, 1100))
    crest, foam = np.zeros((2, count)), np.zeros((2, count))
    starts = np.cumsum(rng.uniform(7.5, 12, 40))
    starts = starts[starts < seconds - 5]
    for start in starts:
        size, pan = rng.uniform(0.55, 1), rng.uniform(-0.5, 0.5)
        local = np.arange(int(15 * RATE)) / RATE
        rise = rng.uniform(2.4, 3.6)
        swell = np.where(local < rise, (local / rise) ** 2.4, np.exp(-(local - rise) / 2.1))
        fizz = np.where(local < rise, (local / rise) ** 6, np.exp(-(local - rise) / 1.7))
        ease = np.minimum((15 - local) / 3, 1)
        panned(crest, start * RATE, swell * ease * size, pan)
        panned(foam, start * RATE, fizz * ease * size, pan * 0.6)
    return track + wash * (0.12 + crest) + hiss * (0.05 + foam * 0.8)


def crickets(rng, seconds=180):
    count = seconds * RATE
    t = np.arange(count) / RATE
    track = stereo_noise(rng, count, brown(60, 500)) * 0.05 * drift(rng, count, 12, 0.3)
    for center, rate, level in ((4650, 38, 0.007), (4250, 31, 0.005)):
        chorus = stereo_noise(rng, count, band(center - 90, center + 90, 6), 1)
        cycles = round(rate * seconds) / seconds
        track += chorus * level * (0.6 + 0.4 * np.sin(2 * np.pi * cycles * t)) ** 2 \
            * drift(rng, count, 10, 0.5)
    singers = [(4380, 0.62, -0.7, 0.30, 3), (4720, 0.47, 0.55, 0.20, 3), (4110, 0.86, 0.1, 0.12, 4),
               (5080, 0.71, -0.25, 0.08, 2)]
    for frequency, gap, pan, level, pulses in singers:
        at, singing = rng.uniform(0, 2), True
        until = rng.uniform(15, 40)
        while at < seconds - 1:
            if at > until:
                singing = not singing
                until = at + (rng.uniform(18, 45) if singing else rng.uniform(4, 12))
            if singing:
                bend = frequency * rng.uniform(0.996, 1.004)
                for pulse in range(pulses):
                    local = np.arange(int(0.02 * RATE)) / RATE
                    shape = np.sin(np.pi * local / 0.02) ** 1.5 * (0.7 + 0.3 * pulse / pulses)
                    tone = np.sin(2 * np.pi * bend * local) + 0.12 * np.sin(4 * np.pi * bend * local)
                    panned(track, (at + pulse * 0.034) * RATE, tone * shape * level, pan)
            at += gap * rng.uniform(0.95, 1.06)
    return track


def fire(rng, seconds=180):
    count = seconds * RATE
    track = stereo_noise(rng, count, brown(35, 240)) * 0.34 * drift(rng, count, 1.2, 0.35)
    track += stereo_noise(rng, count, pink(400, 5000)) * 0.055 * drift(rng, count, 2.5, 0.5)
    busy = drift(rng, count, 4, 0.9)
    for _ in range(seconds * 26):
        at = rng.integers(count)
        if rng.uniform(0, 1.9) > busy[at]:
            continue
        size = rng.lognormal(-1.9, 0.85)
        length = rng.uniform(0.002, 0.012)
        t = np.arange(int(length * 5 * RATE)) / RATE
        snap = rng.standard_normal(len(t)) * np.exp(-t / (length * 0.6))
        snap = np.convolve(snap, np.ones(rng.integers(1, 7)), "same")
        panned(track, at, snap * min(size, 1.1) * 0.6, rng.uniform(-0.7, 0.7))
    for _ in range(seconds // 5):
        size = rng.uniform(0.4, 1)
        t = np.arange(int(0.12 * RATE)) / RATE
        thump = np.sin(2 * np.pi * rng.uniform(90, 190) * t) * np.exp(-t / 0.02)
        panned(track, rng.integers(count), thump * size * 0.7, rng.uniform(-0.5, 0.5))
    return track


def brown_noise(rng, seconds=180):
    return stereo_noise(rng, seconds * RATE, brown(24, 9000, 1), 0.45)


def bell(frequency, seconds, decay, partials):
    t = np.arange(int(seconds * RATE)) / RATE
    tone = sum(level * np.sin(2 * np.pi * frequency * ratio * t) * np.exp(-t * speed / decay)
               for ratio, level, speed in partials)
    return tone * np.minimum(t / 0.004, 1) * np.minimum((seconds - t) / 0.05, 1)


CHIME = ((1, 1, 1), (2.76, 0.45, 1.9), (5.4, 0.2, 3.5), (8.93, 0.07, 6))
SOFT = ((1, 1, 1), (2, 0.35, 1.6), (3, 0.12, 2.4), (4, 0.05, 3.2))
BOX = ((1, 1, 1), (3.0, 0.22, 2.2), (6.1, 0.12, 5))


def note(number):
    return 440 * 2 ** ((number - 69) / 12)


def space(track, rng, amount=0.3):
    count = track.shape[1]
    length = int(1.8 * RATE)
    t = np.arange(length) / RATE
    out = []
    for channel in track:
        echo = np.zeros(count)
        echo[:length] = rng.standard_normal(length) * np.exp(-t / 0.42) * np.minimum(t / 0.02, 1)
        echo /= np.sqrt(np.sum(echo ** 2))
        out.append(channel + amount * np.fft.irfft(np.fft.rfft(channel) * np.fft.rfft(echo), count))
    return np.array(out)


def sunrise(rng, seconds=32):
    count = seconds * RATE
    t = np.arange(count) / RATE
    track = np.zeros((2, count))
    chords = ((50, 57, 62, 66, 69), (55, 59, 62, 66, 71), (47, 54, 62, 66, 69), (45, 57, 61, 64, 69))
    for index, chord in enumerate(chords):
        local = np.arange(12 * RATE) / RATE
        swell = np.sin(np.pi * local / 12) ** 1.6
        for place, number in enumerate(chord):
            for detune in (-0.0016, 0.0016):
                phase = rng.uniform(0, 6.28)
                frequency = note(number) * (1 + detune)
                tone = sum(np.sin(2 * np.pi * frequency * k * local + phase * k) / k ** 2.2 for k in (1, 2, 3, 4))
                panned(track, index * 8 * RATE, tone * swell * 0.2, (place / 2 - 1) * 0.6)
    for index, number in enumerate((78, 81, 83, 81, 78, 74, 76, 69)):
        panned(track, (index * 4 + 2.5) * RATE, bell(note(number), 4, 1.3, SOFT) * 0.35, 0.3)
    return space(track, rng, 0.35)


def chimes(rng, seconds=30):
    track = np.zeros((2, seconds * RATE))
    scale = (74, 76, 79, 81, 83, 86, 88)
    at = 0.2
    while at < seconds - 0.4:
        for _ in range(rng.integers(1, 5)):
            panned(track, at * RATE, bell(note(rng.choice(scale)), 5, 1.4, CHIME) * rng.uniform(0.35, 1),
                   rng.uniform(-0.8, 0.8))
            at += rng.uniform(0.12, 0.38)
        at += rng.uniform(0.6, 1.5)
    return space(track, rng, 0.3)


def harp(rng, seconds=32):
    track = np.zeros((2, seconds * RATE))
    chords = ((48, 55, 60, 64, 67, 72, 76, 79), (45, 52, 57, 60, 64, 69, 72, 76),
              (41, 48, 57, 60, 65, 69, 72, 77), (43, 50, 55, 59, 62, 67, 71, 74))
    for index in range(8):
        chord = chords[index % 4]
        order = chord + tuple(reversed(chord[1:-1]))
        for step, number in enumerate(order):
            level = 0.55 + 0.45 * (step == 0) + rng.uniform(-0.06, 0.06)
            panned(track, (index * 4 + step * 4 / len(order)) * RATE, bell(note(number), 3, 0.7, SOFT) * level,
                   (step % 8 / 4 - 1) * 0.5)
    return space(track, rng, 0.25)


def music_box(rng, seconds=32):
    track = np.zeros((2, seconds * RATE))
    tune = (84, 0, 88, 91, 89, 0, 86, 0, 88, 84, 81, 0, 83, 86, 84, 0,
            81, 0, 84, 88, 86, 0, 83, 0, 84, 79, 81, 83, 84, 0, 0, 0)
    low = (60, 67, 65, 62, 57, 64, 67, 60)
    step = seconds / 64
    for half in range(2):
        for index, number in enumerate(tune):
            if number:
                panned(track, (half * 32 + index) * step * RATE, bell(note(number), 2.5, 0.55, BOX), 0.2)
        for index, number in enumerate(low):
            for place, offset in enumerate((0, 7, 12)):
                panned(track, (half * 32 + index * 4 + place) * step * RATE,
                       bell(note(number + offset), 2.5, 0.6, BOX) * 0.4, -0.3)
    return space(track, rng, 0.18)


def beeps(rng, seconds=30):
    track = np.zeros((2, seconds * RATE))
    t = np.arange(int(0.09 * RATE)) / RATE
    tone = np.sign(np.sin(2 * np.pi * 2048 * t)) * 0.3 + np.sin(2 * np.pi * 2048 * t) * 0.5
    tone *= np.minimum(np.minimum(t / 0.003, (0.09 - t) / 0.003), 1)
    for second in range(seconds):
        for place in range(4):
            panned(track, (second + place * 0.14) * RATE, tone, 0)
    return track


def bells(rng, seconds=30):
    track = np.zeros((2, seconds * RATE))
    partials = ((1, 1, 1), (1.51, 0.6, 1.3), (2.31, 0.5, 1.8), (3.7, 0.4, 2.5), (5.2, 0.25, 4))
    strikes = 22
    for second in range(seconds):
        if second % 3 == 2:
            continue
        for strike in range(strikes):
            left = strike % 2 == 0
            tone = bell(1480 if left else 1660, 0.7, 0.2, partials) * rng.uniform(0.8, 1)
            panned(track, (second + strike / strikes) * RATE, tone, -0.4 if left else 0.4)
    return track


def buzzer(rng, seconds=30):
    count = seconds * RATE
    t = np.arange(count) / RATE
    saw = sum(np.sin(2 * np.pi * 110 * k * t) / k ** 0.7 for k in range(1, 40))
    since = t % 1.0
    gate = np.clip(np.minimum(since, 0.62 - since) / 0.006, 0, 1)
    return np.array([saw * gate, saw * gate])


def siren(rng, seconds=30):
    count = seconds * RATE
    t = np.arange(count) / RATE
    frequency = 880 + 330 * np.sin(2 * np.pi * 0.5 * t)
    phase = 2 * np.pi * np.cumsum(frequency - frequency.mean() + round(frequency.mean() * seconds) / seconds) / RATE
    tone = np.sin(phase) + 0.35 * np.sin(2 * phase) + 0.2 * np.sin(3 * phase)
    return np.array([tone, tone])


SLEEP = {"rain": rain, "thunderstorm": thunderstorm, "waves": waves, "crickets": crickets,
         "fire": fire, "brown-noise": brown_noise}
ALARMS = {"sunrise": sunrise, "chimes": chimes, "harp": harp, "music-box": music_box,
          "beeps": beeps, "bells": bells, "buzzer": buzzer, "siren": siren}


def write_wav(path, track):
    samples = np.clip(track.T * 32767 + np.random.default_rng(1).uniform(-0.5, 0.5, track.T.shape),
                      -32768, 32767)
    with wave.open(str(path), "wb") as out:
        out.setnchannels(2)
        out.setsampwidth(2)
        out.setframerate(RATE)
        out.writeframes(np.round(samples).astype("<i2").tobytes())


def loudness(path):
    report = subprocess.run(["ffmpeg", "-hide_banner", "-nostats", "-i", str(path), "-af", "ebur128", "-f",
                             "null", "-"], capture_output=True, text=True, check=True).stderr
    return float(report.rsplit("I:", 1)[1].split("LUFS")[0])


def make(name, folder):
    sleeping = name in SLEEP
    track = (SLEEP if sleeping else ALARMS)[name](np.random.default_rng(sum(name.encode())))
    track -= track.mean(axis=1, keepdims=True)
    track *= 0.1 / np.sqrt(np.mean(track ** 2))
    with tempfile.TemporaryDirectory() as work:
        raw = Path(work) / "sound.wav"
        write_wav(raw, track * min(1, 0.95 / np.abs(track).max()))
        scale = min(1, 0.95 / np.abs(track).max())
        wanted = SLEEP_LOUDNESS if sleeping else ALARM_LOUDNESS
        track *= scale * 10 ** ((wanted - loudness(raw)) / 20)
        track = np.where(np.abs(track) > PEAK / 2,
                         np.sign(track) * (PEAK / 2 + PEAK / 2 * np.tanh((np.abs(track) - PEAK / 2) / (PEAK / 2))),
                         track)
        write_wav(raw, track)
        target = folder / f"{name}.flac"
        subprocess.run(["ffmpeg", "-hide_banner", "-loglevel", "error", "-y", "-i", str(raw), "-map_metadata",
                        "-1", "-compression_level", "8", str(target)], check=True)
        print(f"{name}: {track.shape[1] / RATE:.0f} s, {loudness(raw):.1f} LUFS, "
              f"peak {np.abs(track).max():.2f}, {target.stat().st_size / 1e6:.1f} MB")


def main():
    parser = argparse.ArgumentParser(
        description="Make the sleep sounds and alarm tones for /.echo/sounds on the card.")
    parser.add_argument("folder", type=Path)
    parser.add_argument("names", nargs="*", help="only these sounds")
    options = parser.parse_args()
    options.folder.mkdir(parents=True, exist_ok=True)
    for name in options.names or [*SLEEP, *ALARMS]:
        make(name, options.folder)


if __name__ == "__main__":
    main()
