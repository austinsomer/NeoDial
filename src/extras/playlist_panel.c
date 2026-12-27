#include "neodial/playlist_panel.h"

#include "core/string_builder.h"
#include "hal/audio.h"
#include "hal/system.h"
#include "neodial/catalog.h"
#include "neodial/chrome.h"
#include "neodial/playlist_file.h"
#include "neodial/playlist_index.h"

enum {
    NAME_BYTES = 64,
    PATH_BYTES = 512,
    SONGS_MOST = 500,
    NUMBERED_MOST = 99,
    PRESETS = 20,
    NEW_ROW = 1,
    REMOVE_ROW = 2,
    MENU_ADD_ROW = 1,
    MENU_DELETE_ROW = 2,
    MENU_ROWS = 3,
    KEEP_ROW = 1,
    DELETE_ROW = 2,
    DELETE_ROWS = 3
};

static const char PRESET_NAMES[PRESETS][12] = {
    "Favourites", "Morning", "Evening",   "Late night", "Chill",      "Focus", "Work",
    "Gym",        "Run",     "Walk",      "Drive",      "Road trip",  "Party", "Dinner",
    "Weekend",    "Summer",  "Rainy day", "Feel good",  "Throwbacks", "Sleep"};

typedef struct Save {
    PlaylistFile file;
    PlaylistIndex index;
} Save;

static const Library *library_of(const PanelHost *host)
{
    return &host->store->library;
}

static void copy_text(char *buffer, uint32_t capacity, const char *text)
{
    StringBuilder builder = string_builder_make(buffer, capacity);
    string_builder_append(&builder, text);
}

static uint32_t playlists(const PanelHost *host)
{
    return library_count(library_of(host), LIBRARY_PLAYLISTS);
}

static bool playlist_name(const PanelHost *host, uint32_t playlist, char *name, uint32_t capacity)
{
    LibraryGroup group;
    return library_read_group(library_of(host), LIBRARY_PLAYLISTS, playlist, &group) &&
           library_read_string(library_of(host), group.name, name, capacity);
}

static char lower(char character)
{
    return character >= 'A' && character <= 'Z' ? (char)(character - 'A' + 'a') : character;
}

static bool same_name(const char *left, const char *right)
{
    while (*left != '\0' && lower(*left) == lower(*right)) {
        left++;
        right++;
    }
    return lower(*left) == lower(*right);
}

static bool name_taken(const PanelHost *host, const char *name)
{
    char other[NAME_BYTES];
    for (uint32_t playlist = 0; playlist < playlists(host); playlist++) {
        if (playlist_name(host, playlist, other, sizeof other) && same_name(other, name)) {
            return true;
        }
    }
    return false;
}

static void numbered_name(const PanelHost *host, char *name, uint32_t capacity)
{
    for (uint32_t number = 1; number <= NUMBERED_MOST; number++) {
        StringBuilder builder = string_builder_make(name, capacity);
        string_builder_append(&builder, "Playlist ");
        string_builder_append_unsigned(&builder, number);
        if (!name_taken(host, name)) {
            return;
        }
    }
}

static void note_names(const PanelHost *host)
{
    host->panels->names_taken = 0;
    for (uint32_t preset = 0; preset < PRESETS; preset++) {
        if (name_taken(host, PRESET_NAMES[preset])) {
            host->panels->names_taken |= 1u << preset;
        }
    }
}

static int preset_at(const PanelHost *host, int row)
{
    for (int preset = 0; preset < PRESETS; preset++) {
        if ((host->panels->names_taken & 1u << preset) == 0 && row-- == 0) {
            return preset;
        }
    }
    return -1;
}

static int presets_left(const PanelHost *host)
{
    int left = 0;
    while (preset_at(host, left) >= 0) {
        left++;
    }
    return left;
}

static bool can_remove(const PanelHost *host)
{
    return host->panels->subject.playlist != PANEL_NO_PLAYLIST;
}

static int first_playlist_row(const PanelHost *host)
{
    return can_remove(host) ? REMOVE_ROW + 1 : NEW_ROW + 1;
}

int playlist_panel_rows(const PanelHost *host, PanelKind kind)
{
    switch (kind) {
    case PANEL_PLAYLIST_PICK:
        return first_playlist_row(host) + (int)playlists(host);
    case PANEL_PLAYLIST_NAME:
        note_names(host);
        return NEW_ROW + 1 + presets_left(host);
    case PANEL_PLAYLIST_MENU:
        return MENU_ROWS;
    case PANEL_PLAYLIST_DELETE:
        return DELETE_ROWS;
    }
    return 1;
}

int playlist_panel_first(const PanelHost *host, PanelKind kind)
{
    int32_t last = host->panels->last_playlist;
    if (kind != PANEL_PLAYLIST_PICK || playlists(host) == 0) {
        return NEW_ROW;
    }
    return first_playlist_row(host) + (last >= 0 && last < (int32_t)playlists(host) ? last : 0);
}

static void pick_row(const PanelHost *host, int index, ListRow *row)
{
    if (index == NEW_ROW) {
        copy_text(row->title, sizeof row->title, "New playlist");
        return;
    }
    if (index < first_playlist_row(host)) {
        char name[NAME_BYTES] = "";
        (void)playlist_name(host, (uint32_t)host->panels->subject.playlist, name, sizeof name);
        StringBuilder title = string_builder_make(row->title, sizeof row->title);
        string_builder_append(&title, "Remove from ");
        string_builder_append(&title, name);
        return;
    }
    LibraryGroup group;
    uint32_t playlist = (uint32_t)(index - first_playlist_row(host));
    if (library_read_group(library_of(host), LIBRARY_PLAYLISTS, playlist, &group)) {
        catalog_string(library_of(host), group.name, row->title, sizeof row->title);
        StringBuilder count = string_builder_make(row->value, sizeof row->value);
        string_builder_append_unsigned(&count, group.link_count);
    }
}

static void name_of_row(const PanelHost *host, int index, char *name, uint32_t capacity)
{
    int preset = index > NEW_ROW ? preset_at(host, index - NEW_ROW - 1) : -1;
    if (preset >= 0) {
        copy_text(name, capacity, PRESET_NAMES[preset]);
    } else {
        numbered_name(host, name, capacity);
    }
}

bool playlist_panel_row(const PanelHost *host, PanelKind kind, int index, ListRow *row)
{
    if (kind == PANEL_PLAYLIST_PICK) {
        pick_row(host, index, row);
    } else if (kind == PANEL_PLAYLIST_NAME) {
        name_of_row(host, index, row->title, sizeof row->title);
    } else if (kind == PANEL_PLAYLIST_MENU) {
        copy_text(row->title, sizeof row->title,
                  index == MENU_ADD_ROW ? "Add the playing song" : "Delete playlist");
    } else {
        copy_text(row->title, sizeof row->title, index == KEEP_ROW ? "Keep it" : "Delete it");
    }
    return true;
}

void playlist_panel_label(const PanelHost *host, PanelKind kind, char *label, uint32_t capacity)
{
    char name[NAME_BYTES] = "";
    if (kind == PANEL_PLAYLIST_PICK) {
        copy_text(label, capacity, "ADD TO PLAYLIST");
        return;
    }
    if (kind == PANEL_PLAYLIST_NAME) {
        copy_text(label, capacity, "NEW PLAYLIST");
        return;
    }
    (void)playlist_name(host, (uint32_t)host->panels->subject.playlist, name, sizeof name);
    StringBuilder builder = string_builder_make(label, capacity);
    string_builder_append(&builder, kind == PANEL_PLAYLIST_DELETE ? "DELETE \xC2\xB7 " : "");
    chrome_append_upper(&builder, name);
}

static PanelAnswer answer(PanelAct act)
{
    return (PanelAnswer){.act = act};
}

static PanelAnswer note(const PanelHost *host, PanelAct act, const char *text)
{
    copy_text(host->panels->note, sizeof host->panels->note, text);
    return answer(act);
}

static bool holds(const PanelHost *host, uint32_t playlist, uint16_t track)
{
    LibraryGroup group;
    if (!library_read_group(library_of(host), LIBRARY_PLAYLISTS, playlist, &group)) {
        return false;
    }
    for (uint32_t link = 0; link < group.link_count; link++) {
        uint16_t held = 0;
        if (library_read_index(library_of(host), LIBRARY_LINKS, group.first_link + link, &held) &&
            held == track) {
            return true;
        }
    }
    return false;
}

static bool one_song(const PlaylistSubject *subject)
{
    return subject->position >= 0 || subject->track >= 0;
}

static bool subject_track(const PanelHost *host, uint32_t nth, uint16_t *track)
{
    const PlaylistSubject *subject = &host->panels->subject;
    uint32_t position = subject->position >= 0 ? (uint32_t)subject->position : nth;
    BrowseItem item;
    if (subject->track >= 0) {
        *track = (uint16_t)subject->track;
        return true;
    }
    if (!browse_item(library_of(host), subject->source, position, &item) ||
        item.kind != BROWSE_ITEM_TRACK) {
        return false;
    }
    *track = item.index;
    return true;
}

static uint32_t subject_count(const PanelHost *host)
{
    const PlaylistSubject *subject = &host->panels->subject;
    if (!subject->adds) {
        return 0;
    }
    if (one_song(subject)) {
        return 1;
    }
    uint32_t count = browse_count(library_of(host), subject->source);
    return count < SONGS_MOST ? count : SONGS_MOST;
}

typedef struct Added {
    bool saved;
    uint32_t songs;
} Added;

static Added add_songs(const PanelHost *host, Save *save, int32_t playlist)
{
    Added added = {.saved = true};
    uint32_t count = subject_count(host);
    for (uint32_t nth = 0; added.saved && nth < count; nth++) {
        uint16_t track = 0;
        hal_audio_service();
        hal_system_keep_alive();
        if (!subject_track(host, nth, &track) ||
            (playlist != PANEL_NO_PLAYLIST && holds(host, (uint32_t)playlist, track))) {
            continue;
        }
        added.saved = playlist_file_add(&save->file, library_of(host), track) &&
                      playlist_index_add(&save->index, track);
        added.songs += added.saved ? 1u : 0u;
    }
    added.saved = playlist_file_finish(&save->file) && added.saved;
    added.saved = playlist_index_finish(&save->index) && added.saved;
    return added;
}

static PanelAnswer tell_added(const PanelHost *host, Added added, const char *name)
{
    char *text = host->panels->note;
    if (!added.saved) {
        return note(host, PANEL_CLOSE, "Couldn't save the playlist");
    }
    StringBuilder builder = string_builder_make(text, sizeof host->panels->note);
    if (!host->panels->subject.adds) {
        string_builder_append(&builder, "Hold volume down on a song");
        return answer(PANEL_CLOSE);
    }
    if (added.songs == 0) {
        string_builder_append(&builder, "Already in ");
    } else if (one_song(&host->panels->subject)) {
        string_builder_append(&builder, "Added to ");
    } else {
        string_builder_append_unsigned(&builder, added.songs);
        string_builder_append(&builder, added.songs == 1 ? " song added to " : " songs added to ");
    }
    string_builder_append(&builder, name);
    return answer(PANEL_CLOSE);
}

static PanelAnswer add_to(const PanelHost *host, int32_t playlist)
{
    Save save;
    char name[PLAYLIST_FILE_PATH] = "";
    host->panels->last_playlist = playlist;
    if (!playlist_name(host, (uint32_t)playlist, name, sizeof name) ||
        !playlist_file_find(&save.file, name)) {
        return note(host, PANEL_STAY, "Can't change that one");
    }
    if (!playlist_index_open(&save.index, host->store) ||
        !playlist_index_extend(&save.index, (uint16_t)playlist)) {
        return note(host, PANEL_CLOSE, "Rescan music, then try again");
    }
    return tell_added(host, add_songs(host, &save, playlist), name);
}

static PanelAnswer make_new(const PanelHost *host, const char *name)
{
    Save save;
    uint32_t place = playlists(host);
    if (!playlist_file_create(&save.file, name)) {
        return note(host, PANEL_STAY, "Can't use that name");
    }
    if (!playlist_index_open(&save.index, host->store) || !playlist_index_new(&save.index, name)) {
        return note(host, PANEL_CLOSE, "Rescan music, then try again");
    }
    host->panels->last_playlist = (int32_t)place;
    return tell_added(host, add_songs(host, &save, PANEL_NO_PLAYLIST), name);
}

static bool in_use(const PanelHost *host)
{
    BrowseQuery source = host->player->queue.plan.source;
    return host->player->state != PLAYER_IDLE && source.kind == BROWSE_PLAYLIST_TRACKS &&
           source.subject == host->panels->subject.playlist;
}

static uint32_t earlier_copies(const PanelHost *host, uint16_t track)
{
    const PlaylistSubject *subject = &host->panels->subject;
    uint32_t copies = 0;
    for (int32_t position = 0; position < subject->position; position++) {
        BrowseItem item;
        if (browse_item(library_of(host), subject->source, (uint32_t)position, &item) &&
            item.index == track) {
            copies++;
        }
    }
    return copies;
}

static PanelAnswer remove_song(const PanelHost *host)
{
    Save save;
    char text[PATH_BYTES] = "";
    uint16_t track = 0;
    LibraryTrack record;
    const PlaylistSubject *subject = &host->panels->subject;
    if (in_use(host)) {
        return note(host, PANEL_CLOSE, "Playing now, try it later");
    }
    if (!playlist_name(host, (uint32_t)subject->playlist, text, sizeof text) ||
        !playlist_file_find(&save.file, text) || !subject_track(host, 0, &track) ||
        !library_read_track(library_of(host), track, &record) ||
        !library_read_string(library_of(host), record.path, text, sizeof text) ||
        !playlist_file_remove(&save.file, text, earlier_copies(host, track))) {
        return note(host, PANEL_CLOSE, "Can't change that one");
    }
    bool saved = playlist_index_open(&save.index, host->store) &&
                 playlist_index_remove(&save.index, (uint16_t)subject->playlist,
                                       (uint32_t)subject->position) &&
                 playlist_index_finish(&save.index);
    return note(host, PANEL_CLOSE, saved ? "Removed" : "Rescan music to finish");
}

static PanelAnswer delete_playlist(const PanelHost *host)
{
    PlaylistFile file;
    char name[PLAYLIST_FILE_PATH] = "";
    if (in_use(host)) {
        return note(host, PANEL_CLOSE, "Playing now, try it later");
    }
    if (!playlist_name(host, (uint32_t)host->panels->subject.playlist, name, sizeof name) ||
        !playlist_file_find(&file, name) || !playlist_file_blank(&file)) {
        return note(host, PANEL_CLOSE, "Can't delete that one");
    }
    host->panels->last_playlist = PANEL_NO_PLAYLIST;
    return answer(PANEL_RESCAN);
}

static PanelAnswer add_playing(const PanelHost *host)
{
    PlaylistSubject *subject = &host->panels->subject;
    PlayerStatus status = player_status(host->player);
    if (!status.has_track) {
        return note(host, PANEL_STAY, "Nothing is playing");
    }
    subject->track = status.track;
    subject->adds = true;
    return add_to(host, subject->playlist);
}

PanelAnswer playlist_panel_ok(const PanelHost *host, PanelKind kind, int index)
{
    char name[NAME_BYTES] = "";
    switch (kind) {
    case PANEL_PLAYLIST_PICK:
        if (index == NEW_ROW) {
            return (PanelAnswer){.act = PANEL_OPEN, .kind = PANEL_PLAYLIST_NAME};
        }
        return index < first_playlist_row(host) ? remove_song(host)
                                                : add_to(host, index - first_playlist_row(host));
    case PANEL_PLAYLIST_NAME:
        name_of_row(host, index, name, sizeof name);
        return make_new(host, name);
    case PANEL_PLAYLIST_MENU:
        return index == MENU_ADD_ROW
                   ? add_playing(host)
                   : (PanelAnswer){.act = PANEL_OPEN, .kind = PANEL_PLAYLIST_DELETE};
    case PANEL_PLAYLIST_DELETE:
        return index == DELETE_ROW ? delete_playlist(host) : answer(PANEL_LEAVE);
    }
    return answer(PANEL_STAY);
}

bool panel_subject(PlaylistSubject *subject, const Library *library, BrowseQuery query,
                   uint32_t position)
{
    BrowseItem item;
    BrowseQuery child;
    bool in_playlist = query.kind == BROWSE_PLAYLIST_TRACKS;
    *subject = (PlaylistSubject){.source = query,
                                 .position = (int32_t)position,
                                 .playlist = in_playlist ? query.subject : PANEL_NO_PLAYLIST,
                                 .track = PANEL_NO_TRACK,
                                 .adds = true};
    if (!browse_item(library, query, position, &item)) {
        return false;
    }
    if (item.kind == BROWSE_ITEM_TRACK) {
        return true;
    }
    if (!browse_child(query, item, &child)) {
        return false;
    }
    subject->position = PANEL_NO_PLAYLIST;
    if (query.kind == BROWSE_PLAYLISTS) {
        subject->playlist = item.index;
        subject->adds = false;
    } else if (child.kind == BROWSE_GROUP_ALBUMS) {
        child = browse_group_tracks(child);
    } else if (child.kind == BROWSE_FOLDER) {
        child = browse_folder_tracks(child);
    }
    subject->source = child;
    return true;
}

PlaylistSubject panel_no_subject(void)
{
    return (PlaylistSubject){
        .position = PANEL_NO_PLAYLIST, .playlist = PANEL_NO_PLAYLIST, .track = PANEL_NO_TRACK};
}
