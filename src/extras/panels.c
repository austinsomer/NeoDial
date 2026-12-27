#include "neodial/panels.h"

#include "core/string_builder.h"
#include "neodial/playlist_panel.h"

int panel_rows(const PanelHost *host, PanelKind kind)
{
    return playlist_panel_rows(host, kind);
}

int panel_first(const PanelHost *host, PanelKind kind)
{
    return playlist_panel_first(host, kind);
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
    return playlist_panel_row(view->host, view->kind, index, row);
}

void panel_label(const PanelHost *host, PanelKind kind, char *label, uint32_t capacity)
{
    playlist_panel_label(host, kind, label, capacity);
}

PanelAnswer panel_ok(const PanelHost *host, PanelKind kind, int index)
{
    if (index == PANEL_BACK_ROW) {
        return (PanelAnswer){.act = PANEL_LEAVE};
    }
    return playlist_panel_ok(host, kind, index);
}
