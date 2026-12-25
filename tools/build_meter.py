"""Work out the spectrum meter's band table for src/neodial/meter.c."""

import math

BANDS = 24
LOWEST_HZ = 60
HIGHEST_HZ = 15000
STREAMS = ((2756, 7), (11025, 8), (44100, 8))
HIGHEST_FRACTION = 0.225
LEAST_WINDOW_BITS = 4
WINDOW_FACTOR = 5.4


def band_row(index):
    hertz = LOWEST_HZ * (HIGHEST_HZ / LOWEST_HZ) ** (index / (BANDS - 1))
    stream = next((number for number, (rate, _) in enumerate(STREAMS)
                   if hertz <= rate * HIGHEST_FRACTION), len(STREAMS) - 1)
    rate, sample_bits = STREAMS[stream]
    bits = round(math.log2(WINDOW_FACTOR * rate / hertz))
    bits = max(LEAST_WINDOW_BITS, min(bits, sample_bits))
    turn = round(2 * math.cos(2 * math.pi * hertz / rate) * (1 << 14))
    return max(-32768, min(turn, 32767)), stream, bits


if __name__ == "__main__":
    for number in range(BANDS):
        print("    {%d, %d, %d}," % band_row(number))
