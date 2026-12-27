#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app/startup.h"
#include "check.h"
#include "library/library_builder.h"
#include "library/playlist_reader.h"
#include "memory_files.h"
#include "neodial/panels.h"

enum {
    BUILDER_MEMORY = 360 * 1024,
    SCRATCH_BYTES = 8 * 1024 * 1024,
    LIBRARY_BYTES = 64 * 1024,
    TEXT_BYTES = 4096,
    ALBUM_TRACKS = 5,
    TRACKS = 2 * ALBUM_TRACKS,
    NEW_ROW = 1,
    REMOVE_ROW = 2,
    DRIVE_ROW = 2,
    EVENING_ROW = 3
};

static const char DRIVE[] = "/Playlists/Drive.m3u8";
static const char EVENING[] = "/Playlists/Evening.m3u";

const AppStartup *app_startup_borrow(void)
{
    return NULL;
}

void app_startup_return(void)
{
}

typedef struct Bytes {
    uint8_t *data;
    uint32_t size;
} Bytes;

static LibraryStore store;
static Player player;
static Panels panels;

static bool bytes_read(void *context, uint32_t offset, void *buffer, uint32_t length)
{
    const Bytes *bytes = context;
    if (offset > bytes->size || length > bytes->size - offset) {
        return false;
    }
    memcpy(buffer, bytes->data + offset, length);
    return true;
}

static bool bytes_write(void *context, uint32_t offset, const void *data, uint32_t length)
{
    Bytes *bytes = context;
    if (offset > bytes->size || length > bytes->size - offset) {
        return false;
    }
    memcpy(bytes->data + offset, data, length);
    return true;
}

static void put_file(const char *path, const char *text)
{
    uint32_t length = (uint32_t)strlen(text);
    CHECK_EQUAL(HAL_RESERVE_CREATED, hal_file_reserve(path, length));
    CHECK(hal_file_write_at(path, 0, text, length));
}

static const char *file_text(const char *path)
{
    static char text[TEXT_BYTES];
    HalFile file;
    text[0] = '\0';
    if (hal_file_open(&file, path)) {
        CHECK(file.size < TEXT_BYTES && hal_file_read(file, 0, text, file.size));
        text[file.size] = '\0';
        hal_file_close(&file);
    }
    return text;
}

static void add_album(LibraryBuilder *builder, const char *artist, const char *album)
{
    for (int number = 1; number <= ALBUM_TRACKS; number++) {
        char path[96];
        char title[48];
        snprintf(path, sizeof path, "%s/%s/%02d.flac", artist, album, number);
        snprintf(title, sizeof title, "%s %d", album, number);
        BuilderTrack track = {.path = path,
                              .title = title,
                              .artist = artist,
                              .album_artist = artist,
                              .album = album,
                              .genre = "Jazz",
                              .number = (uint8_t)number,
                              .duration_ms = 61000};
        CHECK_EQUAL(BUILDER_OK, library_builder_add_track(builder, &track));
    }
}

static void begin(void)
{
    static uint8_t memory[BUILDER_MEMORY];
    static Bytes scratch;
    static Bytes output;
    if (scratch.data == NULL) {
        scratch = (Bytes){.data = malloc(SCRATCH_BYTES), .size = SCRATCH_BYTES};
        output = (Bytes){.data = malloc(LIBRARY_BYTES), .size = LIBRARY_BYTES};
    }
    memset(output.data, 0, output.size);
    LibraryBuilder builder;
    library_builder_init(
        &builder, memory, sizeof memory,
        (BuilderScratch){
            .read = bytes_read, .write = bytes_write, .context = &scratch, .size = SCRATCH_BYTES});
    add_album(&builder, "Aer", "Blue");
    add_album(&builder, "Zed", "Gold");
    CHECK_EQUAL(BUILDER_OK, library_builder_begin_playlist(&builder, "Drive", "Playlists"));
    CHECK_EQUAL(BUILDER_OK, library_builder_playlist_entry(&builder, "../Aer/Blue/02.flac"));
    CHECK_EQUAL(BUILDER_OK, library_builder_begin_playlist(&builder, "Evening", "Playlists"));
    CHECK_EQUAL(BUILDER_OK, library_builder_playlist_entry(&builder, "../Zed/Gold/02.flac"));
    CHECK_EQUAL(BUILDER_OK, library_builder_playlist_entry(&builder, "../Aer/Blue/02.flac"));
    CHECK_EQUAL(BUILDER_OK, library_builder_playlist_entry(&builder, "../Aer/Blue/03.flac"));
    uint32_t length = 0;
    CHECK_EQUAL(BUILDER_OK, library_builder_finish(&builder, (ByteSink){bytes_write, &output},
                                                   LIBRARY_BYTES, &length));
    library_store_close(&store);
    memory_files_reset();
    CHECK_EQUAL(HAL_RESERVE_CREATED, hal_file_reserve(LIBRARY_STORE_PATH, LIBRARY_BYTES));
    CHECK(hal_file_write_at(LIBRARY_STORE_PATH, 0, output.data, LIBRARY_BYTES));
    put_file(DRIVE, "#EXTM3U\r\n#EXTINF:61,Aer - Blue 2\r\n../Aer/Blue/02.flac\r\n\r\n");
    put_file(EVENING, "#EXTM3U\n..\\Zed\\Gold\\02.flac\n#EXTINF:1,x\n/music/aer/BLUE/02.FLAC\n"
                      "#EXTINF:1,y\n../Aer/Blue/03.flac");
    CHECK(library_store_open(&store));
    player = (Player){.library = &store.library, .state = PLAYER_IDLE};
    panels = (Panels){.last_playlist = PANEL_NO_PLAYLIST};
}

static PanelHost host(void)
{
    return (PanelHost){.panels = &panels, .store = &store, .player = &player};
}

static PanelAnswer press(PanelKind kind, int row)
{
    PanelHost place = host();
    panels.note[0] = '\0';
    (void)panel_rows(&place, kind);
    return panel_ok(&place, kind, row);
}

static const char *row_title(PanelKind kind, int index)
{
    static ListRow row;
    PanelHost place = host();
    PanelView view = {.host = &place, .kind = kind};
    row = (ListRow){.valid = false};
    CHECK(panel_row(&view, index, &row));
    return row.title;
}

static bool subject(BrowseQuery query, uint32_t position)
{
    return panel_subject(&panels.subject, &store.library, query, position);
}

static BrowseQuery songs(void)
{
    return browse_root_query(BROWSE_ALL_SONGS);
}

static BrowseQuery inside(uint16_t playlist)
{
    return (BrowseQuery){.kind = BROWSE_PLAYLIST_TRACKS,
                         .group = LIBRARY_PLAYLISTS,
                         .subject = playlist,
                         .artist = LIBRARY_NONE};
}

static const char *held(uint16_t playlist)
{
    static char text[TRACKS * 8];
    text[0] = '\0';
    uint32_t count = browse_count(&store.library, inside(playlist));
    for (uint32_t position = 0; position < count; position++) {
        BrowseItem item;
        LibraryTrack track;
        char path[64];
        CHECK(browse_item(&store.library, inside(playlist), position, &item));
        CHECK(library_read_track(&store.library, item.index, &track));
        CHECK(library_read_string(&store.library, track.path, path, sizeof path));
        size_t used = strlen(text);
        snprintf(text + used, sizeof text - used, "%c%c ", path[0], path[10]);
    }
    return text;
}

static bool file_read(void *context, uint32_t offset, void *buffer, uint32_t length)
{
    return hal_file_read(*(const HalFile *)context, offset, buffer, length);
}

static const char *listed(const char *path)
{
    static char text[TRACKS * 8];
    static PlaylistReader reader;
    char entry[128];
    HalFile file;
    text[0] = '\0';
    if (!hal_file_open(&file, path)) {
        return text;
    }
    playlist_reader_open(&reader, (ByteSource){file_read, &file}, file.size);
    while (playlist_reader_next(&reader, entry, sizeof entry)) {
        size_t used = strlen(text);
        size_t length = strlen(entry);
        snprintf(text + used, sizeof text - used, "%c%c ", entry[length - 16], entry[length - 6]);
    }
    hal_file_close(&file);
    return text;
}

static void a_song_goes_at_the_end_of_a_playlist(void)
{
    begin();
    uint32_t before = library_fingerprint(&store.library);
    CHECK(subject(songs(), 7));
    CHECK_EQUAL(PANEL_CLOSE, press(PANEL_PLAYLIST_PICK, DRIVE_ROW).act);
    CHECK(strcmp(panels.note, "Added to Drive") == 0);
    CHECK(strcmp(held(0), "A2 Z3 ") == 0);
    CHECK(strcmp(held(1), "Z2 A2 A3 ") == 0);
    CHECK(strcmp(file_text(DRIVE), "#EXTM3U\r\n#EXTINF:61,Aer - Blue 2\r\n../Aer/Blue/02.flac\n"
                                   "#EXTINF:61,Zed - Gold 3\n../Zed/Gold/03.flac\n") == 0);
    CHECK_EQUAL(before, library_fingerprint(&store.library));
    CHECK_EQUAL(1, memory_files_open_count());
}

static void a_song_is_added_once(void)
{
    begin();
    CHECK(subject(songs(), 1));
    CHECK_EQUAL(PANEL_CLOSE, press(PANEL_PLAYLIST_PICK, DRIVE_ROW).act);
    CHECK(strcmp(panels.note, "Already in Drive") == 0);
    CHECK(strcmp(held(0), "A2 ") == 0);
}

static void an_album_goes_in_without_what_is_there(void)
{
    begin();
    CHECK(subject(browse_root_query(BROWSE_ALBUMS), 0));
    CHECK_EQUAL(PANEL_CLOSE, press(PANEL_PLAYLIST_PICK, EVENING_ROW).act);
    CHECK(strcmp(panels.note, "3 songs added to Evening") == 0);
    CHECK(strcmp(held(1), "Z2 A2 A3 A1 A4 A5 ") == 0);
    CHECK(strcmp(held(0), "A2 ") == 0);
    CHECK(strcmp(row_title(PANEL_PLAYLIST_PICK, EVENING_ROW), "Evening") == 0);
}

static void an_artist_and_a_folder_bring_their_songs(void)
{
    begin();
    CHECK(subject(browse_root_query(BROWSE_ARTISTS), 1));
    (void)press(PANEL_PLAYLIST_PICK, DRIVE_ROW);
    CHECK(strcmp(held(0), "A2 Z1 Z2 Z3 Z4 Z5 ") == 0);
    CHECK(subject(browse_root_query(BROWSE_FOLDER), 0));
    (void)press(PANEL_PLAYLIST_PICK, DRIVE_ROW);
    CHECK(strcmp(held(0), "A2 Z1 Z2 Z3 Z4 Z5 A1 A3 A4 A5 ") == 0);
}

static void a_new_playlist_takes_a_name_from_the_list(void)
{
    begin();
    CHECK(subject(songs(), 0));
    PanelAnswer open = press(PANEL_PLAYLIST_PICK, NEW_ROW);
    CHECK_EQUAL(PANEL_OPEN, open.act);
    CHECK_EQUAL(PANEL_PLAYLIST_NAME, open.kind);
    CHECK(strcmp(row_title(PANEL_PLAYLIST_NAME, 1), "Playlist 1") == 0);
    CHECK(strcmp(row_title(PANEL_PLAYLIST_NAME, 2), "Favourites") == 0);
    CHECK_EQUAL(PANEL_CLOSE, press(PANEL_PLAYLIST_NAME, 1).act);
    CHECK(strcmp(panels.note, "Added to Playlist 1") == 0);
    CHECK_EQUAL(3, library_count(&store.library, LIBRARY_PLAYLISTS));
    CHECK(strcmp(held(2), "A1 ") == 0);
    CHECK(strcmp(listed("/Playlists/Playlist 1.m3u8"), "A1 ") == 0);
    PanelHost place = host();
    (void)panel_rows(&place, PANEL_PLAYLIST_NAME);
    CHECK(strcmp(row_title(PANEL_PLAYLIST_NAME, 1), "Playlist 2") == 0);
    CHECK_EQUAL(4, panel_first(&place, PANEL_PLAYLIST_PICK));
}

static void names_in_use_are_left_out(void)
{
    begin();
    PanelHost place = host();
    int rows = panel_rows(&place, PANEL_PLAYLIST_NAME);
    for (int row = 1; row < rows; row++) {
        CHECK(strcmp(row_title(PANEL_PLAYLIST_NAME, row), "Drive") != 0);
        CHECK(strcmp(row_title(PANEL_PLAYLIST_NAME, row), "Evening") != 0);
    }
    CHECK_EQUAL(20, rows);
}

static void playlists_can_be_made_empty_and_filled(void)
{
    begin();
    panels.subject = panel_no_subject();
    CHECK_EQUAL(PANEL_CLOSE, press(PANEL_PLAYLIST_NAME, 2).act);
    CHECK(strcmp(panels.note, "Hold volume down on a song") == 0);
    CHECK(strcmp(file_text("/Playlists/Favourites.m3u8"), "#EXTM3U\n") == 0);
    CHECK_EQUAL(0, browse_count(&store.library, inside(2)));
    for (uint32_t song = 0; song < 3; song++) {
        CHECK(subject(songs(), song));
        (void)press(PANEL_PLAYLIST_PICK, 4);
        CHECK(subject(songs(), song + 5));
        (void)press(PANEL_PLAYLIST_PICK, DRIVE_ROW);
    }
    CHECK(strcmp(held(2), "A1 A2 A3 ") == 0);
    CHECK(strcmp(held(0), "A2 Z1 Z2 Z3 ") == 0);
    CHECK(strcmp(listed(DRIVE), held(0)) == 0);
    CHECK(strcmp(listed("/Playlists/Favourites.m3u8"), "A1 A2 A3 ") == 0);
}

static void many_playlists_fit_until_a_rescan(void)
{
    begin();
    panels.subject = panel_no_subject();
    int made = 0;
    while (made < 7 && press(PANEL_PLAYLIST_NAME, 1).act == PANEL_CLOSE) {
        made++;
    }
    CHECK_EQUAL(7, made);
    CHECK_EQUAL(9, library_count(&store.library, LIBRARY_PLAYLISTS));
    CHECK(strcmp(row_title(PANEL_PLAYLIST_PICK, 10), "Playlist 7") == 0);
}

static void a_song_can_be_taken_out(void)
{
    begin();
    CHECK(subject(inside(1), 1));
    CHECK(strcmp(row_title(PANEL_PLAYLIST_PICK, REMOVE_ROW), "Remove from Evening") == 0);
    CHECK_EQUAL(PANEL_CLOSE, press(PANEL_PLAYLIST_PICK, REMOVE_ROW).act);
    CHECK(strcmp(panels.note, "Removed") == 0);
    CHECK(strcmp(held(1), "Z2 A3 ") == 0);
    static const char LEFT[] =
        "#EXTM3U\n..\\Zed\\Gold\\02.flac\n#EXTINF:1,y\n../Aer/Blue/03.flac\n";
    const char *text = file_text(EVENING);
    CHECK(strncmp(text, LEFT, sizeof LEFT - 1) == 0);
    CHECK_EQUAL(strlen(text), sizeof LEFT - 1 + strspn(text + sizeof LEFT - 1, "\n"));
    CHECK(subject(inside(1), 1));
    (void)press(PANEL_PLAYLIST_PICK, REMOVE_ROW);
    CHECK(strcmp(held(1), "Z2 ") == 0);
    CHECK(subject(songs(), 9));
    (void)press(PANEL_PLAYLIST_PICK, EVENING_ROW);
    CHECK(strcmp(held(1), "Z2 Z5 ") == 0);
    CHECK(strcmp(listed(EVENING), "Z2 Z5 ") == 0);
}

static void what_is_playing_is_left_alone(void)
{
    begin();
    player.state = PLAYER_PAUSED;
    player.queue.plan.source = inside(1);
    CHECK(subject(inside(1), 1));
    CHECK_EQUAL(PANEL_CLOSE, press(PANEL_PLAYLIST_PICK, REMOVE_ROW).act);
    CHECK(strcmp(held(1), "Z2 A2 A3 ") == 0);
    CHECK(subject(browse_root_query(BROWSE_PLAYLISTS), 1));
    CHECK_EQUAL(PANEL_CLOSE, press(PANEL_PLAYLIST_DELETE, 2).act);
    CHECK(strlen(listed(EVENING)) > 0);
}

static void deleting_blanks_the_file_and_asks_for_a_rescan(void)
{
    begin();
    CHECK(subject(browse_root_query(BROWSE_PLAYLISTS), 0));
    CHECK(!panels.subject.adds);
    CHECK_EQUAL(PANEL_PLAYLIST_DELETE, press(PANEL_PLAYLIST_MENU, 2).kind);
    CHECK_EQUAL(PANEL_LEAVE, press(PANEL_PLAYLIST_DELETE, 1).act);
    CHECK_EQUAL(PANEL_RESCAN, press(PANEL_PLAYLIST_DELETE, 2).act);
    const char *text = file_text(DRIVE);
    CHECK_EQUAL(strlen(text), strspn(text, "\n"));
}

static void a_playlist_without_its_file_is_refused(void)
{
    begin();
    CHECK(subject(songs(), 0));
    CHECK(memory_files_patch(DRIVE, 0, '\n'));
    for (uint32_t offset = 0; offset < strlen(file_text(DRIVE)); offset++) {
        CHECK(memory_files_patch(DRIVE, offset, '\n'));
    }
    CHECK_EQUAL(PANEL_STAY, press(PANEL_PLAYLIST_PICK, DRIVE_ROW).act);
    CHECK(strcmp(panels.note, "Can't change that one") == 0);
    CHECK(strcmp(held(0), "A2 ") == 0);
}

int main(void)
{
    CHECK_RUN(a_song_goes_at_the_end_of_a_playlist, a_song_is_added_once,
              an_album_goes_in_without_what_is_there, an_artist_and_a_folder_bring_their_songs,
              a_new_playlist_takes_a_name_from_the_list, names_in_use_are_left_out,
              playlists_can_be_made_empty_and_filled, many_playlists_fit_until_a_rescan,
              a_song_can_be_taken_out, what_is_playing_is_left_alone,
              deleting_blanks_the_file_and_asks_for_a_rescan,
              a_playlist_without_its_file_is_refused);
}
