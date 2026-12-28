#include "neodial/now_playing.h"

#include <stddef.h>

#include "core/string_builder.h"
#include "neodial/chrome.h"
#include "neodial/draw.h"
#include "neodial/fonts.h"
#include "neodial/home_playing.h"
#include "neodial/icons.h"
#include "neodial/motion.h"

enum {
    SCREEN_WIDTH = 240,
    SCREEN_HEIGHT = 320,
    CENTRE_X = 120,
    COVER_SIDE = 240,
    FADE_TOP = 176,
    FADE_BOTTOM = 240,
    FADE_LIFT = 20,
    STATUS_TRAVEL = 20,
    METER_TOP = 40,
    BAR_LEFT = 14,
    BAR_WIDTH = 212,
    BAR_Y = 244,
    BAR_LIFT = 23,
    BAR_HEIGHT = 3,
    TEXT_WIDTH = 222,
    TITLE_Y = 268,
    DETAIL_Y = 285,
    TIMES_Y = 310,
    TIMES_GONE = 4,
    PANEL_Y = 234,
    ARC_TRAVEL = 92,
    ARC_CY = 672,
    ARC_RADIUS = 400,
    POSITION_DOT = 2 * DRAW_PIXEL + DRAW_PIXEL / 2,
    ICON_RADIUS = 378,
    LABEL_RADIUS = 376,
    POINTER_Y = 269,
    POINTER_HALF = 5,
    NAME_Y = 253,
    NAME_WIDTH = 222,
    HINT_Y = 316,
    ARC_REACH = 2400,
    STOP_SPACING = 900,
    MINOR_SPACING = 300,
    VOLUME_SPACING = 300,
    POSITION_SPACING = 320,
    MODE_SPACING = 1200,
    QUEUE_SPACING = 900,
    ICON_BIG = 18,
    ICON_SMALL = 13,
    QUEUE_BIG = 18,
    QUEUE_SMALL = 12,
    LOW_BATTERY = 10,
    FADE_START = 357,
    FADE_SPAN = 90,
    DISABLED_PERCENT = 35,
    VOLUME_MOST = 50,
    LINE_BYTES = CATALOG_TEXT_BYTES + 40
};

typedef struct Arc {
    Canvas *canvas;
    DrawPolar circle;
    const Palette *palette;
    uint8_t alpha;
} Arc;

static const char *const MODE_NAMES[DIAL_MODES] = {"OFF", "SHUFFLE SONGS", "SHUFFLE ALBUMS",
                                                   "REPEAT ALL", "REPEAT ONE"};
static const char DOT[] = " \xC2\xB7 ";

void now_playing_open(NowPlaying *screen)
{
    dial_drop(&screen->dial);
    screen->dial.rise = 0;
    screen->dial.stop_shown = screen->dial.stop * MOTION_ONE;
    screen->dial.queue = 0;
    screen->dial.queue_shown = 0;
    screen->drift = 0;
}

void now_playing_skip(NowPlaying *screen, int direction)
{
    screen->drift -= direction * MOTION_ONE;
}

bool now_playing_drift(NowPlaying *screen, int nudge, uint32_t fraction)
{
    int32_t before = screen->drift;
    screen->drift = motion_approach(before, nudge * NOW_PLAYING_NUDGE, fraction);
    return before != 0 && screen->drift == 0;
}

NowPlayingEntry *now_playing_entry(NowPlaying *screen, int offset)
{
    int slot = offset - screen->centre + NOW_PLAYING_REACH;
    return slot >= 0 && slot < NOW_PLAYING_WINDOW ? &screen->window[slot] : NULL;
}

static const NowPlayingEntry *entry_at(const NowPlaying *screen, int offset)
{
    int slot = offset - screen->centre + NOW_PLAYING_REACH;
    return slot >= 0 && slot < NOW_PLAYING_WINDOW && screen->window[slot].valid
               ? &screen->window[slot]
               : NULL;
}

bool now_playing_sliding(const NowPlaying *screen, bool single_album)
{
    const Dial *dial = &screen->dial;
    return !single_album &&
           (dial->grab == DIAL_GRAB_QUEUE || dial->queue_shown != 0 || screen->drift != 0);
}

static int between(int from, int to, int32_t part)
{
    return from + (int)((int64_t)(to - from) * part / MOTION_ONE);
}

static int magnitude(int value)
{
    return value < 0 ? -value : value;
}

static int angle_of(int index, int32_t shown, int spacing)
{
    return (int)(((int64_t)index * MOTION_ONE - shown) * spacing / MOTION_ONE);
}

static Point at_radius(const Arc *arc, int radius, int angle)
{
    DrawPolar polar = arc->circle;
    polar.radius = radius;
    return draw_polar_point(polar, angle);
}

static Color faded(const Arc *arc, Color color, int angle)
{
    int away = magnitude(at_radius(arc, ARC_RADIUS, angle).x - CENTRE_X);
    int alpha = FADE_START - away * DRAW_OPAQUE / FADE_SPAN;
    alpha = alpha < 0 ? 0 : (alpha > DRAW_OPAQUE ? DRAW_OPAQUE : alpha);
    alpha = alpha * arc->alpha / 255;
    return draw_fade(arc->palette->bg, color, (uint8_t)alpha);
}

static int closeness(int angle, int spacing)
{
    int away = magnitude(angle);
    return away >= spacing ? 0 : spacing - away;
}

static void tick(const Arc *arc, int angle, int length, Color color)
{
    draw_tick(arc->canvas, arc->circle, (DrawTick){angle, length, DRAW_FINE},
              faded(arc, color, angle));
}

static void label(const Arc *arc, int angle, Color color, const char *text)
{
    Point point = at_radius(arc, LABEL_RADIUS, angle);
    DrawText style = {
        .font = &FONT_NEODIAL_REGULAR_11, .color = faded(arc, color, angle), .align = DRAW_CENTER};
    draw_text(arc->canvas, style, (Point){point.x, point.y + 4}, text);
}

static int icon_side(int angle, int spacing)
{
    int near = closeness(angle, spacing);
    return (ICON_SMALL * spacing + (ICON_BIG - ICON_SMALL) * near) * DRAW_PIXEL / spacing;
}

static const Icon MODE_ICONS[DIAL_MODES] = {
    [DIAL_MODE_OFF] = ICON_ORDER,
    [DIAL_MODE_SHUFFLE_SONGS] = ICON_SHUFFLE,
    [DIAL_MODE_SHUFFLE_ALBUMS] = ICON_SHUFFLE_ALBUMS,
    [DIAL_MODE_REPEAT_ALL] = ICON_REPEAT,
    [DIAL_MODE_REPEAT_ONE] = ICON_REPEAT_ONE,
};

static void draw_icon(const Arc *arc, Icon icon, int angle, int spacing, Color color)
{
    DrawPolar ring = {arc->circle.cx, arc->circle.cy, ICON_RADIUS};
    icon_draw(arc->canvas, icon, draw_polar_fine(ring, angle), icon_side(angle, spacing), color);
}

static Color pick(const Arc *arc, int angle, int spacing)
{
    int lit = closeness(angle, spacing) * 2 - spacing / 2;
    lit = lit < 0 ? 0 : (lit > spacing ? spacing : lit);
    return draw_fade(arc->palette->mute, arc->palette->ink, (uint8_t)(lit * DRAW_OPAQUE / spacing));
}

static int floor_units(int32_t shown)
{
    return (shown >= 0 ? shown + MOTION_ONE / 2 : shown - MOTION_ONE / 2) / MOTION_ONE;
}

static void draw_stop_ticks(const Arc *arc, int32_t shown)
{
    int travel = (int)((int64_t)shown * STOP_SPACING / MOTION_ONE);
    int phase = ((travel % MINOR_SPACING) + MINOR_SPACING) % MINOR_SPACING;
    for (int angle = -phase - 3 * STOP_SPACING; angle <= ARC_REACH; angle += MINOR_SPACING) {
        if (angle < -ARC_REACH) {
            continue;
        }
        bool major = ((angle + travel) % STOP_SPACING + STOP_SPACING) % STOP_SPACING == 0;
        tick(arc, angle, major ? 6 : 3, major ? arc->palette->mute : arc->palette->faint);
    }
}

static void draw_stops(const Arc *arc, const Dial *dial, NowPlayingState state)
{
    draw_stop_ticks(arc, dial->stop_shown);
    int nearest = floor_units(dial->stop_shown);
    for (int index = nearest - 3; index <= nearest + 3; index++) {
        int angle = angle_of(index, dial->stop_shown, STOP_SPACING);
        if (magnitude(angle) > ARC_REACH) {
            continue;
        }
        int stop = ((index % DIAL_STOPS) + DIAL_STOPS) % DIAL_STOPS;
        Color color = faded(arc, pick(arc, angle, STOP_SPACING), angle);
        if (stop == DIAL_STOP_MODE && state.station) {
            color = draw_fade(arc->palette->bg, color, DRAW_OPAQUE * DISABLED_PERCENT / 100);
        }
        static const Icon ICONS[DIAL_STOPS] = {ICON_PLAY,  ICON_POSITION, ICON_QUEUE,
                                               ICON_ORDER, ICON_BARS,     ICON_HEART};
        Icon icon = ICONS[stop];
        if (stop == DIAL_STOP_PLAY && state.playing) {
            icon = ICON_PAUSE;
        } else if (stop == DIAL_STOP_FAVOURITE && state.favourite) {
            icon = ICON_HEART_FULL;
        } else if (stop == DIAL_STOP_MODE) {
            icon = MODE_ICONS[state.mode];
        }
        draw_icon(arc, icon, angle, STOP_SPACING, color);
    }
}

static void draw_volume(const Arc *arc, const Dial *dial)
{
    int nearest = floor_units(dial->volume_shown);
    for (int step = nearest - 9; step <= nearest + 9; step++) {
        int angle = angle_of(step, dial->volume_shown, VOLUME_SPACING);
        if (step < -1 || step > VOLUME_MOST + 1 || magnitude(angle) > ARC_REACH) {
            continue;
        }
        if (step < 0 || step > VOLUME_MOST) {
            tick(arc, angle, 12, arc->palette->ink);
            continue;
        }
        Color color = step <= dial->volume ? arc->palette->ink : arc->palette->mute;
        tick(arc, angle, step % 5 == 0 ? 9 : 5, color);
        if (step % 10 == 0) {
            char number[4];
            StringBuilder builder = string_builder_make(number, sizeof number);
            string_builder_append_unsigned(&builder, (uint32_t)step);
            label(arc, angle, arc->palette->mute, number);
        }
    }
}

static void draw_position(const Arc *arc, const Dial *dial, NowPlayingState state)
{
    int nearest = floor_units(dial->marker_shown);
    int first = nearest - 8 < dial->marker_low ? dial->marker_low : nearest - 8;
    int last = nearest + 8 > dial->marker_high ? dial->marker_high : nearest + 8;
    for (int step = first; step <= last; step++) {
        int angle = angle_of(step, dial->marker_shown, POSITION_SPACING);
        if (magnitude(angle) > ARC_REACH) {
            continue;
        }
        Color color = step == 0 ? arc->palette->acc : arc->palette->mute;
        if (step == dial->marker_low || step == dial->marker_high) {
            tick(arc, angle, 13, arc->palette->ink);
        } else if (step % 3 == 0) {
            tick(arc, angle, 9, color);
            char time[12];
            chrome_minutes_seconds(time, dial_marker_ms(dial, step));
            label(arc, angle, arc->palette->mute, time);
        } else {
            tick(arc, angle, 5, color);
        }
    }
    int64_t playing = ((int64_t)state.position_ms - dial->marker_start_ms) * MOTION_ONE /
                      (dial->step_ms > 0 ? dial->step_ms : 1);
    int angle = (int)((playing - dial->marker_shown) * POSITION_SPACING / MOTION_ONE);
    if (magnitude(angle) <= ARC_REACH) {
        draw_dot(arc->canvas, at_radius(arc, ARC_RADIUS, angle), POSITION_DOT, arc->palette->ink);
    }
}

static void draw_queue(const Arc *arc, const NowPlaying *screen, NowPlayingState state)
{
    const Dial *dial = &screen->dial;
    for (int offset = screen->centre - NOW_PLAYING_REACH;
         offset <= screen->centre + NOW_PLAYING_REACH; offset++) {
        const NowPlayingEntry *entry = entry_at(screen, offset);
        int angle = angle_of(offset, dial->queue_shown, QUEUE_SPACING);
        if (entry == NULL || magnitude(angle) > ARC_REACH) {
            continue;
        }
        if (state.single_album) {
            char number[4] = {(char)('0' + entry->number / 10 % 10),
                              (char)('0' + entry->number % 10), '\0', '\0'};
            label(arc, angle, offset == dial->queue ? arc->palette->ink : arc->palette->mute,
                  number);
            continue;
        }
        int side = QUEUE_SMALL +
                   (QUEUE_BIG - QUEUE_SMALL) * closeness(angle, QUEUE_SPACING) / QUEUE_SPACING;
        cover_draw(arc->canvas, entry->art, at_radius(arc, ICON_RADIUS, angle), side);
    }
}

static void draw_modes(const Arc *arc, const Dial *dial)
{
    for (int index = 0; index < dial->mode_count; index++) {
        int angle = angle_of(index, dial->mode_shown, MODE_SPACING);
        if (magnitude(angle) <= ARC_REACH) {
            draw_icon(arc, MODE_ICONS[dial->modes[index]], angle, MODE_SPACING,
                      faded(arc, pick(arc, angle, MODE_SPACING), angle));
        }
    }
}

static void queue_line(const NowPlaying *screen, StringBuilder *builder)
{
    int offset = screen->dial.queue;
    const NowPlayingEntry *entry = entry_at(screen, offset);
    if (offset == 0 || entry == NULL) {
        string_builder_append(builder, "QUEUE \xC2\xB7 PLAYING NOW");
        return;
    }
    string_builder_append(builder, offset > 0 ? "NEXT " : "EARLIER ");
    string_builder_append_unsigned(builder, (uint32_t)magnitude(offset));
    string_builder_append(builder, DOT);
    chrome_append_upper(builder, entry->track.title);
}

static void position_line(const Dial *dial, NowPlayingState state, StringBuilder *builder)
{
    char time[12];
    uint32_t marker = dial_marker_ms(dial, dial->marker);
    chrome_minutes_seconds(time, marker);
    string_builder_append(builder, "POSITION");
    string_builder_append(builder, DOT);
    string_builder_append(builder, time);
    if (!dial_waiting(dial)) {
        return;
    }
    string_builder_append(builder, DOT);
    bool ahead = marker >= state.position_ms;
    chrome_minutes_seconds(time, ahead ? marker - state.position_ms : state.position_ms - marker);
    string_builder_append_char(builder, ahead ? '+' : '-');
    string_builder_append(builder, time);
}

static const char *free_line(const NowPlaying *screen, NowPlayingState state,
                             StringBuilder *builder)
{
    switch (dial_stop(&screen->dial)) {
    case DIAL_STOP_PLAY:
        string_builder_append(builder, state.playing ? "PLAYING" : "PAUSED");
        return "";
    case DIAL_STOP_POSITION:
        string_builder_append(builder, "POSITION");
        return "";
    case DIAL_STOP_QUEUE:
        string_builder_append(builder, "QUEUE");
        return "";
    case DIAL_STOP_MODE:
        string_builder_append(builder, "SHUFFLE / REPEAT");
        if (state.station) {
            return "NOT ON A RADIO STATION";
        }
        string_builder_append(builder, DOT);
        string_builder_append(builder, MODE_NAMES[state.mode]);
        return "";
    case DIAL_STOP_VIEW:
        string_builder_append(builder,
                              state.spectrum ? "VIEW \xC2\xB7 SPECTRUM" : "VIEW \xC2\xB7 COVER");
        return "";
    case DIAL_STOP_FAVOURITE:
        string_builder_append(builder, state.favourite ? "FAVOURITE \xC2\xB7 ON" : "FAVOURITE");
        return "";
    }
    return "";
}

static const char *grabbed_line(const NowPlaying *screen, NowPlayingState state,
                                StringBuilder *builder)
{
    const Dial *dial = &screen->dial;
    switch (dial->grab) {
    case DIAL_FREE:
        return free_line(screen, state, builder);
    case DIAL_GRAB_POSITION:
        position_line(dial, state, builder);
        return "";
    case DIAL_GRAB_QUEUE:
        queue_line(screen, builder);
        return "";
    case DIAL_GRAB_MODE:
        string_builder_append(builder, "SHUFFLE / REPEAT");
        string_builder_append(builder, DOT);
        string_builder_append(builder, MODE_NAMES[dial->modes[dial->mode]]);
        return "";
    }
    return "";
}

static void draw_lines(const Arc *arc, const NowPlaying *screen, NowPlayingLook look, int dy)
{
    char name[LINE_BYTES];
    StringBuilder builder = string_builder_make(name, sizeof name);
    const char *hint = grabbed_line(screen, look.state, &builder);
    if (dial_showing_volume(&screen->dial, look.now_ms)) {
        builder = string_builder_make(name, sizeof name);
        string_builder_append(&builder, "VOLUME");
        string_builder_append(&builder, DOT);
        string_builder_append_unsigned(&builder, (uint32_t)screen->dial.volume);
        if (screen->dial.grab == DIAL_FREE) {
            hint = "";
        }
    }
    const Dial *dial = &screen->dial;
    bool paused = !look.state.playing && dial->grab == DIAL_FREE &&
                  dial_stop(dial) == DIAL_STOP_PLAY && !dial_showing_volume(dial, look.now_ms);
    DrawText style = {.font = &FONT_NEODIAL_REGULAR_11,
                      .color = paused ? arc->palette->acc : arc->palette->ink,
                      .align = DRAW_CENTER,
                      .max_width = NAME_WIDTH};
    draw_text(arc->canvas, style, (Point){CENTRE_X, NAME_Y + dy}, name);
    style.color = draw_fade(arc->palette->bg, arc->palette->mute, arc->alpha);
    style.max_width = TEXT_WIDTH;
    draw_text(arc->canvas, style, (Point){CENTRE_X, HINT_Y + dy}, hint);
}

static void draw_dial(Canvas *canvas, const NowPlaying *screen, NowPlayingLook look)
{
    const Dial *dial = &screen->dial;
    int dy = between(ARC_TRAVEL, 0, dial->rise) + between(0, ARC_TRAVEL, look.home);
    canvas_fill_rect(canvas, (Rect){0, PANEL_Y + dy, SCREEN_WIDTH, SCREEN_HEIGHT},
                     look.palette->bg);
    Arc arc = {canvas,
               {CENTRE_X, ARC_CY + dy, ARC_RADIUS},
               look.palette,
               dial_release_alpha(dial, look.now_ms)};
    draw_ring(canvas, arc.circle, DRAW_FINE, look.palette->faint);
    if (dial->grab == DIAL_FREE && dial_showing_volume(dial, look.now_ms)) {
        draw_volume(&arc, dial);
    } else if (dial->grab == DIAL_GRAB_POSITION) {
        draw_position(&arc, dial, look.state);
    } else if (dial->grab == DIAL_GRAB_QUEUE) {
        draw_queue(&arc, screen, look.state);
    } else if (dial->grab == DIAL_GRAB_MODE) {
        draw_modes(&arc, dial);
    } else {
        draw_stops(&arc, dial, look.state);
    }
    draw_pointer_down(canvas, (Point){CENTRE_X, POINTER_Y + dy}, POINTER_HALF, look.palette->acc);
    draw_lines(&arc, screen, look, dy);
}

static void draw_slide(Canvas *canvas, const NowPlaying *screen)
{
    int32_t shown = screen->dial.queue_shown + screen->drift;
    for (int offset = screen->centre - NOW_PLAYING_REACH;
         offset <= screen->centre + NOW_PLAYING_REACH; offset++) {
        const NowPlayingEntry *entry = entry_at(screen, offset);
        int away = (int)((int64_t)(offset * MOTION_ONE - shown) * SCREEN_WIDTH / MOTION_ONE);
        if (entry != NULL && magnitude(away) < SCREEN_WIDTH) {
            cover_draw(canvas, entry->art, (Point){CENTRE_X + away, COVER_SIDE / 2}, COVER_SIDE);
        }
    }
}

typedef struct Status {
    int before;
    int shown;
} Status;

static void draw_status(Canvas *canvas, NowPlayingLook look, Status status)
{
    bool home = status.before == 0 || look.home > MOTION_ONE / 2;
    Palette palette = *look.palette;
    Color label = look.state.spectrum && !home ? palette.mute : palette.ink;
    int away = magnitude(2 * (int)look.home - MOTION_ONE);
    int lit = status.before == 0 ? DRAW_OPAQUE : between(0, DRAW_OPAQUE, away);
    palette.mute = draw_fade(palette.bg, label, (uint8_t)lit);
    int above = (DRAW_OPAQUE - status.shown) * STATUS_TRAVEL / DRAW_OPAQUE;
    Canvas lifted = *canvas;
    lifted.bounds.y += above;
    lifted.clip.y += above;
    bool clock = home && look.clock != NULL;
    chrome_status(&lifted, &palette, clock ? look.clock : look.state.context, look.battery_percent);
}

static void draw_covers(Canvas *canvas, const NowPlaying *screen, NowPlayingLook look, int32_t lift)
{
    Color bg = look.palette->bg;
    int raised = (int)(lift * FADE_LIFT / MOTION_ONE);
    int solid = between(FADE_BOTTOM - raised, HOME_PLAYING_SOLID, look.home);
    Canvas area = canvas_clipped(canvas, (Rect){0, 0, SCREEN_WIDTH, solid});
    if (now_playing_sliding(screen, look.state.single_album)) {
        draw_slide(&area, screen);
    } else {
        cover_draw(&area, screen->now.art, (Point){CENTRE_X, COVER_SIDE / 2}, COVER_SIDE);
    }
    int clear = between(FADE_TOP - raised, HOME_PLAYING_CLEAR, look.home);
    cover_fade(&area, (CoverFade){clear, solid, DRAW_OPAQUE, bg});
    bool low = look.battery_percent >= 0 && look.battery_percent <= LOW_BATTERY;
    int before = low ? DRAW_OPAQUE : between(0, DRAW_OPAQUE, lift);
    int strength = between(before, DRAW_OPAQUE, look.home);
    if (strength > 0) {
        cover_fade_status(&area, bg, strength);
    }
    int dim = look.home > 0 && look.state.spectrum ? between(2 * DRAW_OPAQUE, 0, look.home) : 0;
    cover_dim(&area, bg, dim > look.dim ? dim : look.dim);
    if (strength > 0) {
        draw_status(canvas, look, (Status){before, strength});
    }
}

static void draw_spectrum(Canvas *canvas, NowPlayingLook look)
{
    meter_draw(canvas, look.meter, look.palette, (MeterPlace){METER_TOP, METER_ROWS});
    if (look.home > 0) {
        cover_dim(canvas, look.palette->bg, between(0, 2 * DRAW_OPAQUE, look.home));
    }
    draw_status(canvas, look, (Status){DRAW_OPAQUE, DRAW_OPAQUE});
}

static int bar_x(uint32_t position, uint32_t duration)
{
    uint32_t reached = position < duration ? position : duration;
    return BAR_LEFT + (duration > 0 ? (int)((uint64_t)reached * BAR_WIDTH / duration) : 0);
}

static void draw_progress(Canvas *canvas, const Dial *dial, NowPlayingLook look, int bar_y)
{
    const Palette *palette = look.palette;
    int played = bar_x(look.state.position_ms, look.state.duration_ms);
    meter_draw_bar(canvas, (Rect){BAR_LEFT, bar_y, BAR_WIDTH, BAR_HEIGHT}, played, palette);
    if (dial->grab != DIAL_GRAB_POSITION) {
        canvas_fill_rect(canvas, (Rect){played - 1, bar_y - 5, 2, 12}, palette->acc);
        return;
    }
    canvas_fill_rect(canvas, (Rect){played - 1, bar_y - 4, 2, 10}, palette->ink);
    int64_t moved = (int64_t)dial->marker_shown * dial->step_ms / MOTION_ONE;
    int64_t at = (int64_t)dial->marker_start_ms + moved;
    at = at < 0 ? 0 : (at > dial->last_ms ? dial->last_ms : at);
    int marker = bar_x((uint32_t)at, look.state.duration_ms);
    canvas_fill_rect(canvas, (Rect){marker - 1, bar_y - 6, 3, 14}, palette->acc);
    draw_pointer_down(canvas, (Point){marker, bar_y - 8}, 5, palette->acc);
}

static DrawText details_style(const Font *font, Color color, int glide)
{
    return (DrawText){.font = font,
                      .color = color,
                      .align = DRAW_CENTER,
                      .max_width = TEXT_WIDTH,
                      .glide = glide};
}

static void join_detail(char *detail, size_t capacity, const CatalogTrack *track)
{
    catalog_join(detail, capacity, track->artist, track->album_title);
}

int now_playing_hidden(const NowPlaying *screen)
{
    char detail[2 * CATALOG_TEXT_BYTES];
    join_detail(detail, sizeof detail, &screen->now.track);
    int title =
        draw_text_hidden(details_style(&FONT_NEODIAL_MEDIUM_15, 0, 0), screen->now.track.title);
    int line = draw_text_hidden(details_style(&FONT_NEODIAL_REGULAR_12, 0, 0), detail);
    return title > line ? title : line;
}

static void draw_details(Canvas *canvas, const NowPlaying *screen, NowPlayingLook look)
{
    const Palette *palette = look.palette;
    const CatalogTrack *track = &screen->now.track;
    draw_text(canvas, details_style(&FONT_NEODIAL_MEDIUM_15, palette->ink, look.glide),
              (Point){CENTRE_X, between(TITLE_Y, HOME_PLAYING_TITLE_Y, look.home)}, track->title);
    char detail[2 * CATALOG_TEXT_BYTES];
    join_detail(detail, sizeof detail, track);
    draw_text(canvas, details_style(&FONT_NEODIAL_REGULAR_12, palette->mute, look.glide),
              (Point){CENTRE_X, between(DETAIL_Y, HOME_PLAYING_DETAIL_Y, look.home)}, detail);
    if (look.home >= MOTION_ONE / TIMES_GONE) {
        return;
    }
    uint8_t shown = (uint8_t)between(DRAW_OPAQUE, 0, look.home * TIMES_GONE);
    char elapsed[12];
    char remaining[16] = "-";
    chrome_minutes_seconds(elapsed, look.state.position_ms);
    uint32_t left = look.state.duration_ms > look.state.position_ms
                        ? look.state.duration_ms - look.state.position_ms
                        : 0;
    chrome_minutes_seconds(remaining + 1, left);
    DrawText small = {.font = &FONT_NEODIAL_REGULAR_11,
                      .color = draw_fade(palette->bg, palette->mute, shown)};
    draw_text(canvas, small, (Point){BAR_LEFT, TIMES_Y}, elapsed);
    small.align = DRAW_RIGHT;
    draw_text(canvas, small, (Point){BAR_LEFT + BAR_WIDTH, TIMES_Y}, remaining);
    small.align = DRAW_CENTER;
    small.color = draw_fade(palette->bg, look.state.playing ? palette->mute : palette->acc, shown);
    draw_text(canvas, small, (Point){CENTRE_X, TIMES_Y},
              look.state.playing ? look.state.format : "PAUSED");
}

void now_playing_draw(Canvas *canvas, const NowPlaying *screen, NowPlayingLook look)
{
    canvas_clear(canvas, look.palette->bg);
    if (!screen->now.valid) {
        chrome_status(canvas, look.palette, look.state.context, look.battery_percent);
        DrawText empty = {
            .font = &FONT_NEODIAL_REGULAR_12, .color = look.palette->mute, .align = DRAW_CENTER};
        draw_text(canvas, empty, (Point){CENTRE_X, 160}, "Nothing playing");
        return;
    }
    int32_t lift = look.state.spectrum ? MOTION_ONE : screen->dial.rise;
    if (look.state.spectrum && look.home < MOTION_ONE / 2 &&
        !now_playing_sliding(screen, look.state.single_album)) {
        draw_spectrum(canvas, look);
    } else {
        draw_covers(canvas, screen, look, lift);
    }
    int bar_y = BAR_Y - (int)(lift * BAR_LIFT / MOTION_ONE);
    draw_progress(canvas, &screen->dial, look, between(bar_y, HOME_PLAYING_BAR_Y, look.home));
    draw_details(canvas, screen, look);
    if (screen->dial.rise > 0) {
        draw_dial(canvas, screen, look);
    }
}
