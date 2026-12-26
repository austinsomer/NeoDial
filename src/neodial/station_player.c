#include "neodial/station_player.h"

#include "library/library_browse.h"
#include "radio/station_file.h"

enum {
    DAY_SECONDS = 86400,
    SECOND_MS = 1000
};

RadioClock radio_clock_now(const WallClock *clock, uint32_t now_ms)
{
    if (!clock->known) {
        return (RadioClock){.day = 0, .ms = now_ms % SCHEDULE_DAY_MS};
    }
    uint32_t seconds = wall_clock_local(clock, now_ms);
    return (RadioClock){.day = seconds / DAY_SECONDS,
                        .ms = seconds % DAY_SECONDS * SECOND_MS +
                              (now_ms - clock->anchor_ms) % SECOND_MS};
}

RadioClock radio_clock_after(RadioClock clock, uint32_t ms)
{
    uint32_t total = clock.ms + ms;
    return (RadioClock){.day = clock.day + total / SCHEDULE_DAY_MS, .ms = total % SCHEDULE_DAY_MS};
}

bool station_cursor_at(StationCursor *cursor, const Library *library, const Stations *stations,
                       int station, RadioClock clock, SchedulePlace *place)
{
    StationMembers members;
    if (station < 0 || station >= stations->count ||
        !station_members_open(&members, library, station)) {
        return false;
    }
    if (cursor->station != station) {
        cursor->station = station;
        cursor->walk.started = false;
    }
    bool found = schedule_at(&cursor->walk, station_members_source(&members),
                             stations->list[station].id, clock.day, clock.ms, place);
    station_members_close(&members);
    return found;
}

void station_player_init(StationPlayer *radio)
{
    *radio = (StationPlayer){.active = false, .station = -1, .cursor = {.station = -1}};
}

static bool album_position(const Library *library, uint16_t track, BrowseQuery *query,
                           uint32_t *position)
{
    LibraryTrack record;
    if (!library_read_track(library, track, &record)) {
        return false;
    }
    *query = (BrowseQuery){.kind = BROWSE_ALBUM_TRACKS,
                           .group = LIBRARY_ALBUMS,
                           .subject = record.album,
                           .artist = LIBRARY_NONE};
    uint32_t count = browse_count(library, *query);
    for (uint32_t index = 0; index < count; index++) {
        BrowseItem item;
        if (browse_item(library, *query, index, &item) && item.index == track) {
            *position = index;
            return true;
        }
    }
    return false;
}

static void queue_following(StationPlayer *radio, Player *player, const Stations *stations,
                            SchedulePlace current, RadioClock clock)
{
    uint32_t left = current.song.duration_ms - current.offset_ms;
    RadioClock next_at = radio_clock_after(clock, left);
    SchedulePlace next;
    radio->has_queued = false;
    if (!station_cursor_at(&radio->cursor, player->library, stations, radio->station, next_at,
                           &next)) {
        return;
    }
    PlayerUpNextResult result = player_add_to_up_next(player, next.song.track);
    radio->has_queued = result == PLAYER_UP_NEXT_ADDED;
    radio->queued = next.song.track;
    radio->queued_at = next_at;
}

bool station_player_tune(StationPlayer *radio, Player *player, const Stations *stations,
                         int station, RadioClock clock)
{
    SchedulePlace place;
    BrowseQuery query;
    uint32_t position = 0;
    radio->station = station;
    if (!station_cursor_at(&radio->cursor, player->library, stations, station, clock, &place) ||
        !album_position(player->library, place.song.track, &query, &position)) {
        radio->active = false;
        return false;
    }
    up_next_clear(&player->up_next);
    PlayerListStart start = {.source = query, .position = position, .in_order = true};
    if (!player_play_from(player, start)) {
        radio->active = false;
        return false;
    }
    player_seek(player, place.offset_ms);
    radio->active = true;
    radio->live = true;
    radio->playing = place.song.track;
    queue_following(radio, player, stations, place, clock);
    return true;
}

void station_player_follow(StationPlayer *radio, Player *player, const Stations *stations)
{
    if (!radio->active) {
        return;
    }
    PlayerStatus status = player_status(player);
    if (!status.has_track) {
        radio->active = false;
        return;
    }
    if (status.track == radio->playing) {
        return;
    }
    if (!radio->has_queued || status.track != radio->queued) {
        radio->active = false;
        return;
    }
    radio->playing = radio->queued;
    SchedulePlace place;
    if (station_cursor_at(&radio->cursor, player->library, stations, radio->station,
                          radio->queued_at, &place)) {
        queue_following(radio, player, stations, place, radio->queued_at);
    }
}

void station_player_leave(StationPlayer *radio)
{
    radio->active = false;
    radio->live = false;
    radio->has_queued = false;
}

int station_player_ahead(const StationPlayer *radio, const Library *library,
                         const Stations *stations, StationAhead *ahead, int most)
{
    StationMembers members;
    if (!radio->active || !radio->has_queued || most <= 0 || radio->station < 0 ||
        radio->station >= stations->count ||
        !station_members_open(&members, library, radio->station)) {
        return 0;
    }
    ScheduleWalk walk = radio->cursor.walk;
    ScheduleSource source = station_members_source(&members);
    uint32_t id = stations->list[radio->station].id;
    SchedulePlace place;
    RadioClock clock = radio->queued_at;
    int count = 0;
    ahead[count++] = (StationAhead){.track = radio->queued, .starts = clock};
    bool found = schedule_at(&walk, source, id, clock.day, clock.ms, &place);
    while (found && count < most) {
        clock = radio_clock_after(clock, place.song.duration_ms - place.offset_ms);
        found = schedule_at(&walk, source, id, clock.day, clock.ms, &place);
        if (found) {
            ahead[count++] = (StationAhead){.track = place.song.track, .starts = clock};
        }
    }
    station_members_close(&members);
    return count;
}
