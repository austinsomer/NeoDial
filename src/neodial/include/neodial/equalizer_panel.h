#pragma once

#include "neodial/panels.h"

int equalizer_panel_rows(const PanelHost *host, PanelKind kind);
int equalizer_panel_first(const PanelHost *host, PanelKind kind);
bool equalizer_panel_row(const PanelHost *host, PanelKind kind, int index, ListRow *row);
void equalizer_panel_label(PanelKind kind, char *label, uint32_t capacity);
bool equalizer_panel_change(const PanelHost *host, int index, int steps);
PanelAnswer equalizer_panel_ok(const PanelHost *host, PanelKind kind, int index);
