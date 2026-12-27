#pragma once

#include "neodial/panels.h"

int alarm_panel_rows(const PanelHost *host, PanelKind kind);
int alarm_panel_first(const PanelHost *host, PanelKind kind);
bool alarm_panel_row(const PanelHost *host, PanelKind kind, int index, ListRow *row);
void alarm_panel_label(const PanelHost *host, PanelKind kind, char *label, uint32_t capacity);
bool alarm_panel_change(const PanelHost *host, int index, int steps);
PanelAnswer alarm_panel_ok(const PanelHost *host, PanelKind kind, int index);
void alarm_panel_summary(const Alarm *alarm, bool twelve_hour, char *text, uint32_t capacity);
void alarm_panel_detail(const Alarm *alarm, uint32_t now_ms, char *text, uint32_t capacity);
