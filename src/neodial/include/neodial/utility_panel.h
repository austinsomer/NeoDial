#pragma once

#include "neodial/panels.h"

int utility_panel_rows(PanelKind kind);
int utility_panel_first(const PanelHost *host, PanelKind kind);
bool utility_panel_row(const PanelHost *host, PanelKind kind, int index, ListRow *row);
void utility_panel_label(PanelKind kind, char *label, uint32_t capacity);
PanelAnswer utility_panel_ok(const PanelHost *host, PanelKind kind, int index);
