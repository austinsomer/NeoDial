#pragma once

#include "neodial/panels.h"

int playlist_panel_rows(const PanelHost *host, PanelKind kind);
int playlist_panel_first(const PanelHost *host, PanelKind kind);
bool playlist_panel_row(const PanelHost *host, PanelKind kind, int index, ListRow *row);
void playlist_panel_label(const PanelHost *host, PanelKind kind, char *label, uint32_t capacity);
PanelAnswer playlist_panel_ok(const PanelHost *host, PanelKind kind, int index);
