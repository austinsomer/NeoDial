#include "neodial/meter.h"

#include "hal/audio.h"
#include "neodial/draw.h"

enum {
    STREAMS = 3,
    MOST_SAMPLES = 256,
    TURN_BITS = 14,
    WEIGHT_BITS = 7,
    ROW_BITS = 4,
    FLOOR_ROWS = 8,
    TILT = 3,
    FALL = 14,
    PEAK_FALL = 8,
    PEAK_HOLD = 14,
    LEFT = 13,
    TOP = 40,
    PITCH = 9,
    SEGMENT = 7,
    UNLIT_ALPHA = 110,
    PROGRESS_PITCH = 6,
    PROGRESS_SEGMENT = 4,
    PROGRESS_HEIGHT = 7
};

typedef struct Stream {
    uint16_t rate;
    uint8_t sample_bits;
} Stream;

typedef struct Band {
    int16_t turn;
    uint8_t stream;
    uint8_t window_bits;
} Band;

static const Stream STREAM_LIST[STREAMS] = {{2756, 7}, {11025, 8}, {44100, 8}};

static const Band BAND_LIST[METER_BANDS] = {
    {32462, 0, 7}, {32274, 0, 7}, {31970, 0, 7}, {31482, 0, 7}, {30698, 0, 7}, {29444, 0, 6},
    {27453, 0, 6}, {24324, 0, 6}, {19498, 0, 5}, {12276, 0, 5}, {30465, 1, 6}, {29073, 1, 6},
    {26866, 1, 6}, {23410, 1, 5}, {18108, 1, 5}, {10250, 1, 5}, {30205, 2, 6}, {28659, 2, 6},
    {26215, 2, 6}, {22401, 2, 5}, {16586, 2, 5}, {8061, 2, 5},  {-3605, 2, 4}, {-17582, 2, 4},
};

static uint64_t window_power(const int16_t *samples, Band band)
{
    int32_t length = 1 << band.window_bits;
    int32_t before = 0;
    int32_t last = 0;
    for (int32_t index = 0; index < length; index++) {
        int32_t edge = index < length / 2 ? index : length - index;
        int32_t weight = (edge << (WEIGHT_BITS + 1)) >> band.window_bits;
        int32_t turned = (int32_t)((int64_t)band.turn * last >> TURN_BITS);
        int32_t next = (samples[index] * weight >> WEIGHT_BITS) + turned - before;
        before = last;
        last = next;
    }
    int64_t cross = ((int64_t)band.turn * last >> TURN_BITS) * before;
    int64_t power = (int64_t)last * last + (int64_t)before * before - cross;
    return power > 0 ? (uint64_t)power : 0;
}

static int log_rows(uint64_t power)
{
    if (power < METER_ROW_ONE) {
        return 0;
    }
    int whole = 63 - __builtin_clzll(power);
    int part = (int)(power >> (whole - ROW_BITS)) & (METER_ROW_ONE - 1);
    return whole * METER_ROW_ONE + part;
}

static uint16_t band_level(const int16_t *samples, int index)
{
    Band band = BAND_LIST[index];
    int spare_bits = STREAM_LIST[band.stream].sample_bits - band.window_bits;
    uint64_t power = 0;
    for (int window = 0; window < 1 << spare_bits; window++) {
        power += window_power(samples + (window << band.window_bits), band);
    }
    int scale = spare_bits + 2 * band.window_bits + FLOOR_ROWS;
    int rows = log_rows(power) - scale * METER_ROW_ONE + index * TILT;
    int most = METER_ROWS * METER_ROW_ONE;
    return (uint16_t)(rows < 0 ? 0 : (rows > most ? most : rows));
}

static bool listen(uint16_t *levels)
{
    static int16_t samples[MOST_SAMPLES];
    int stream = -1;
    for (int index = 0; index < METER_BANDS; index++) {
        if (BAND_LIST[index].stream != stream) {
            stream = BAND_LIST[index].stream;
            uint32_t count = 1u << STREAM_LIST[stream].sample_bits;
            if (!hal_audio_listen(samples, count, STREAM_LIST[stream].rate)) {
                return false;
            }
        }
        levels[index] = band_level(samples, index);
    }
    return true;
}

static uint16_t fallen(uint16_t from, uint16_t to, int step)
{
    return (uint16_t)(from > to + step ? from - step : to);
}

bool meter_step(Meter *meter, bool playing, uint32_t now_ms)
{
    if (now_ms - meter->stepped_ms < METER_PERIOD_MS || (!playing && !meter->lit)) {
        return false;
    }
    meter->stepped_ms = now_ms;
    uint16_t heard[METER_BANDS] = {0};
    if (playing && !listen(heard)) {
        return false;
    }
    meter->lit = false;
    for (int index = 0; index < METER_BANDS; index++) {
        meter->level[index] = fallen(meter->level[index], heard[index], FALL);
        if (meter->level[index] >= meter->peak[index]) {
            meter->peak[index] = meter->level[index];
            meter->hold[index] = PEAK_HOLD;
        } else if (meter->hold[index] > 0) {
            meter->hold[index]--;
        } else {
            meter->peak[index] = fallen(meter->peak[index], meter->level[index], PEAK_FALL);
        }
        meter->lit = meter->lit || meter->peak[index] > 0;
    }
    return true;
}

void meter_draw(Canvas *canvas, const Meter *meter, const Palette *palette)
{
    Color unlit = draw_fade(palette->bg, palette->faint, UNLIT_ALPHA);
    for (int row = 0; row < METER_ROWS; row++) {
        int y = TOP + (METER_ROWS - 1 - row) * PITCH;
        if (y >= canvas->clip.y + canvas->clip.height || y + SEGMENT <= canvas->clip.y) {
            continue;
        }
        for (int index = 0; index < METER_BANDS; index++) {
            int lit = meter->level[index] / METER_ROW_ONE;
            int peak = meter->peak[index] / METER_ROW_ONE - 1;
            Color color = row < lit ? palette->meter : unlit;
            color = row == peak ? palette->acc : color;
            canvas_fill_rect(canvas, (Rect){LEFT + index * PITCH, y, SEGMENT, SEGMENT}, color);
        }
    }
}

void meter_draw_progress(Canvas *canvas, Rect area, int played, const Palette *palette)
{
    int y = area.y + area.height / 2 - PROGRESS_HEIGHT / 2;
    for (int x = area.x; x < area.x + area.width; x += PROGRESS_PITCH) {
        canvas_fill_rect(canvas, (Rect){x, y, PROGRESS_SEGMENT, PROGRESS_HEIGHT},
                         x < played ? palette->ink : palette->faint);
    }
}
