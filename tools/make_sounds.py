import argparse
import subprocess
import tempfile
import wave
from pathlib import Path
from typing import NamedTuple

import numpy as np

RATE = 44100
SLEEP_LOUDNESS = -24.0
ALARM_LOUDNESS = -14.0
PEAK = 0.89
JOIN_SECONDS = 8


class Recording(NamedTuple):
    item: str
    start: float
    seconds: float
    low_cut: float = 50
    calm: float = 0.25


def shaped_noise(rng, count, gain):
    spectrum = np.fft.rfft(rng.standard_normal(count))
    frequency = np.fft.rfftfreq(count, 1 / RATE)
    spectrum *= gain(np.maximum(frequency, 1e-3))
    noise = np.fft.irfft(spectrum, count)
    return noise / np.sqrt(np.mean(noise ** 2))


def band(low, high, slope=2):
    return lambda f: 1 / np.sqrt((1 + (low / f) ** (2 * slope)) * (1 + (f / high) ** (2 * slope)))


def brown(low, high, slope=2):
    shape = band(low, high, slope)
    return lambda f: shape(f) / f


def add_wrapped(track, start, piece):
    count = len(track)
    at = (int(start) + np.arange(len(piece))) % count
    np.add.at(track, at, piece)


def panned(track, start, piece, pan):
    add_wrapped(track[0], start, piece * np.cos((pan + 1) * np.pi / 4))
    add_wrapped(track[1], start, piece * np.sin((pan + 1) * np.pi / 4))


def stereo_noise(rng, count, gain, width=0.7):
    middle = shaped_noise(rng, count, gain)
    sides = [shaped_noise(rng, count, gain) for _ in range(2)]
    return np.array([middle * (1 - width) + side * width for side in sides])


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


RECORDINGS = {
    "rain": Recording("aporee_52865_60398", 330, 300),
    "thunderstorm": Recording("aporee_57167_65431", 2905, 250, calm=0.4),
    "waves": Recording("aporee_69842_81323", 4, 100),
    "crickets": Recording("aporee_70552_82256", 12, 290, low_cut=180, calm=0.7),
    "fire": Recording("soundica-fs-729396-campfire-02", 4, 250),
}
ALARMS = {"sunrise": sunrise, "chimes": chimes, "harp": harp, "music-box": music_box,
          "beeps": beeps, "bells": bells, "buzzer": buzzer, "siren": siren}


def calmed(track, amount):
    block = RATE // 4
    count = track.shape[1] // block
    level = np.sqrt((track[:, :count * block].reshape(2, count, block) ** 2).mean(axis=(0, 2)))
    width = 9
    weights = np.hanning(width + 2)[1:-1]
    level = np.sqrt(np.convolve(np.pad(level ** 2, width // 2, "edge"), weights / weights.sum(), "valid"))
    gain = (np.maximum(level, 1e-6) / np.median(level)) ** -amount
    at = (np.arange(count) + 0.5) * block
    return track * np.interp(np.arange(track.shape[1]), at, gain)


def looped(track):
    join = JOIN_SECONDS * RATE
    turn = np.linspace(0, np.pi / 2, join)
    body = track[:, :-join].copy()
    body[:, :join] = body[:, :join] * np.sin(turn) + track[:, -join:] * np.cos(turn)
    return body


def recorded(name, folder):
    recording = RECORDINGS[name]
    found = sorted((folder / recording.item).glob("source.*"))
    if not found:
        raise SystemExit(f"{name}: save the audio file from https://archive.org/details/{recording.item} "
                         f"as {folder / recording.item}/source.<its extension>")
    sound = subprocess.run(["ffmpeg", "-loglevel", "error", "-ss", str(recording.start), "-t",
                            str(recording.seconds + JOIN_SECONDS), "-i", str(found[0]), "-af",
                            f"highpass=f={recording.low_cut}", "-ar", str(RATE), "-ac", "2", "-f", "f32le",
                            "-"], capture_output=True, check=True).stdout
    return looped(calmed(np.frombuffer(sound, "<f4").reshape(-1, 2).T.astype(float), recording.calm))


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


def softened(track):
    knee = PEAK / 2
    size = np.abs(track)
    return np.where(size > knee, np.sign(track) * knee * (1 + np.tanh(size / knee - 1)), track)


def make(name, folder, recordings):
    sleeping = name not in ALARMS
    rng = np.random.default_rng(sum(name.encode()))
    if name in RECORDINGS:
        track = recorded(name, recordings)
    else:
        track = ALARMS[name](rng) if name in ALARMS else brown_noise(rng)
    track -= track.mean(axis=1, keepdims=True)
    track *= 0.1 / np.sqrt(np.mean(track ** 2))
    wanted = SLEEP_LOUDNESS if sleeping else ALARM_LOUDNESS
    with tempfile.TemporaryDirectory() as work:
        raw = Path(work) / "sound.wav"
        for _ in range(4):
            track = softened(track)
            write_wav(raw, track)
            missing = wanted - loudness(raw)
            if abs(missing) < 0.2:
                break
            track *= 10 ** (missing / 20)
        target = folder / f"{name}.flac"
        subprocess.run(["ffmpeg", "-hide_banner", "-loglevel", "error", "-y", "-i", str(raw), "-map_metadata",
                        "-1", "-compression_level", "8", str(target)], check=True)
        print(f"{name}: {track.shape[1] / RATE:.0f} s, {loudness(raw):.1f} LUFS, "
              f"peak {np.abs(track).max():.2f}, {target.stat().st_size / 1e6:.1f} MB")


def main():
    parser = argparse.ArgumentParser(
        description="Make the sleep sounds and alarm tones for /.echo/sounds on the card.")
    parser.add_argument("folder", type=Path)
    parser.add_argument("--recordings", type=Path, default=Path("sound-sources"),
                        help="where the recordings are, in a folder each")
    parser.add_argument("names", nargs="*", help="only these sounds")
    options = parser.parse_args()
    options.folder.mkdir(parents=True, exist_ok=True)
    for name in options.names or [*RECORDINGS, "brown-noise", *ALARMS]:
        make(name, options.folder, options.recordings)


if __name__ == "__main__":
    main()
