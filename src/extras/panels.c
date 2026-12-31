#include "neodial/panels.h"

#include "core/string_builder.h"
#include "neodial/alarm_panel.h"
#include "neodial/equalizer_panel.h"
#include "neodial/playlist_panel.h"
#include "neodial/utility_panel.h"

static bool is_playlist(PanelKind kind)
{
    return kind <= PANEL_PLAYLIST_DELETE;
}

static bool is_equalizer(PanelKind kind)
{
    return kind == PANEL_EQUALIZER || kind == PANEL_EQUALIZER_BANDS;
}

static bool is_alarm(PanelKind kind)
{
    return kind >= PANEL_ALARM;
}

int panel_rows(const PanelHost *host, PanelKind kind)
{
    return is_playlist(kind)    ? playlist_panel_rows(host, kind)
           : is_alarm(kind)     ? alarm_panel_rows(host, kind)
           : is_equalizer(kind) ? equalizer_panel_rows(host, kind)
                                : utility_panel_rows(kind);
}

int panel_first(const PanelHost *host, PanelKind kind)
{
    return is_playlist(kind)    ? playlist_panel_first(host, kind)
           : is_alarm(kind)     ? alarm_panel_first(host, kind)
           : is_equalizer(kind) ? equalizer_panel_first(host, kind)
                                : utility_panel_first(host, kind);
}

bool panel_row(void *context, int index, ListRow *row)
{
    const PanelView *view = context;
    if (index == PANEL_BACK_ROW) {
        StringBuilder title = string_builder_make(row->title, sizeof row->title);
        string_builder_append(&title, "\xE2\x80\xB9 Back");
        row->dim = true;
        return true;
    }
    return is_playlist(view->kind)    ? playlist_panel_row(view->host, view->kind, index, row)
           : is_alarm(view->kind)     ? alarm_panel_row(view->host, view->kind, index, row)
           : is_equalizer(view->kind) ? equalizer_panel_row(view->host, view->kind, index, row)
                                      : utility_panel_row(view->host, view->kind, index, row);
}

void panel_label(const PanelHost *host, PanelKind kind, char *label, uint32_t capacity)
{
    if (is_playlist(kind)) {
        playlist_panel_label(host, kind, label, capacity);
    } else if (is_alarm(kind)) {
        alarm_panel_label(host, kind, label, capacity);
    } else if (is_equalizer(kind)) {
        equalizer_panel_label(kind, label, capacity);
    } else {
        utility_panel_label(kind, label, capacity);
    }
}

bool panel_change(const PanelHost *host, PanelKind kind, int index, int steps)
{
    return (kind == PANEL_ALARM && alarm_panel_change(host, index, steps)) ||
           (kind == PANEL_EQUALIZER_BANDS && equalizer_panel_change(host, index, steps));
}

PanelAnswer panel_ok(const PanelHost *host, PanelKind kind, int index)
{
    if (index == PANEL_BACK_ROW) {
        return (PanelAnswer){.act = PANEL_LEAVE};
    }
    return is_playlist(kind)    ? playlist_panel_ok(host, kind, index)
           : is_alarm(kind)     ? alarm_panel_ok(host, kind, index)
           : is_equalizer(kind) ? equalizer_panel_ok(host, kind, index)
                                : utility_panel_ok(host, kind, index);
}
