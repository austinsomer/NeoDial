#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "engine/equalizer_files.h"
#include "engine/library_store.h"
#include "engine/player.h"
#include "library/library_browse.h"
#include "neodial/alarm.h"
#include "neodial/prefs.h"
#include "neodial/row_list.h"
#include "neodial/setup.h"
#include "neodial/sounder.h"

enum {
    PANEL_DEPTH = 6,
    PANEL_LABEL_BYTES = 64,
    PANEL_NOTE_BYTES = 96,
    PANEL_NO_PLAYLIST = -1,
    PANEL_NO_TRACK = -1,
    PANEL_BACK_ROW = 0
};

typedef enum PanelKind {
    PANEL_PLAYLIST_PICK,
    PANEL_PLAYLIST_NAME,
    PANEL_PLAYLIST_MENU,
    PANEL_PLAYLIST_DELETE,
    PANEL_UTILITIES,
    PANEL_SOUNDS,
    PANEL_EQUALIZER,
    PANEL_EQUALIZER_BANDS,
    PANEL_ALARM,
    PANEL_ALARM_SOUND,
    PANEL_ALARM_LIST
} PanelKind;

typedef enum PanelAct {
    PANEL_STAY,
    PANEL_OPEN,
    PANEL_LEAVE,
    PANEL_CLOSE,
    PANEL_RESCAN
} PanelAct;

typedef struct PanelAnswer {
    PanelAct act;
    PanelKind kind;
} PanelAnswer;

typedef struct PlaylistSubject {
    BrowseQuery source;
    int32_t position;
    int32_t playlist;
    int32_t track;
    bool adds;
} PlaylistSubject;

typedef struct PanelLevel {
    PanelKind kind;
    int selected;
} PanelLevel;

typedef struct Panels {
    PanelLevel levels[PANEL_DEPTH];
    int depth;
    PlaylistSubject subject;
    uint32_t names_taken;
    int32_t last_playlist;
    AlarmSource alarm_source;
    EqualizerFileList equalizer_files;
    bool editing;
    int field;
    char note[PANEL_NOTE_BYTES];
    char labels[2][PANEL_LABEL_BYTES];
} Panels;

typedef struct PanelHost {
    Panels *panels;
    LibraryStore *store;
    Player *player;
    Sounder *sounder;
    SleepTimer *sleep;
    Alarm *alarm;
    EqualizerStore *equalizer;
    Prefs *prefs;
    uint32_t now_ms;
    uint32_t now_seconds;
    bool clock_set;
} PanelHost;

typedef struct PanelView {
    const PanelHost *host;
    PanelKind kind;
} PanelView;

int panel_rows(const PanelHost *host, PanelKind kind);
int panel_first(const PanelHost *host, PanelKind kind);
bool panel_row(void *view, int index, ListRow *row);
void panel_label(const PanelHost *host, PanelKind kind, char *label, uint32_t capacity);
bool panel_change(const PanelHost *host, PanelKind kind, int index, int steps);
PanelAnswer panel_ok(const PanelHost *host, PanelKind kind, int index);

PlaylistSubject panel_no_subject(void);
bool panel_subject(PlaylistSubject *subject, const Library *library, BrowseQuery query,
                   uint32_t position);
