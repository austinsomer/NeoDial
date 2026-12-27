#include "neodial/utility_panel.h"

#include "core/string_builder.h"
#include "neodial/alarm_panel.h"
#include "neodial/sounder.h"

enum {
    ALARM_ROW = 1,
    SOUNDS_ROW = 2,
    UTILITY_ROWS = 4,
    FIRST_SOUND_ROW = 1,
    SOUND_TIMER_ROW = FIRST_SOUND_ROW + SOUND_SLEEP_COUNT,
    SOUND_ROWS = SOUND_TIMER_ROW + 1
};

static void copy_text(char *buffer, uint32_t capacity, const char *text)
{
    StringBuilder builder = string_builder_make(buffer, capacity);
    string_builder_append(&builder, text);
}

int utility_panel_rows(PanelKind kind)
{
    return kind == PANEL_SOUNDS ? SOUND_ROWS : UTILITY_ROWS;
}

int utility_panel_first(const PanelHost *host, PanelKind kind)
{
    int last = host->sounder->last;
    return kind == PANEL_SOUNDS && last != SOUNDER_NONE ? FIRST_SOUND_ROW + last : 1;
}

static void sound_timer_text(const PanelHost *host, char *text, uint32_t capacity)
{
    if (host->sounder->sound != SOUNDER_NONE && host->sleep->choice != 0) {
        setup_sleep_text(host->sleep, host->now_ms, text, capacity);
    } else {
        setup_sleep_choice_text(host->prefs->sounds_timer, text, capacity);
    }
}

static void sound_row(const PanelHost *host, int index, ListRow *row)
{
    if (index == SOUND_TIMER_ROW) {
        copy_text(row->title, sizeof row->title, "Timer");
        sound_timer_text(host, row->value, sizeof row->value);
        return;
    }
    int sound = index - FIRST_SOUND_ROW;
    copy_text(row->title, sizeof row->title, sounder_name(sound));
    row->marked = host->sounder->sound == sound;
    copy_text(row->value, sizeof row->value, row->marked ? "Playing" : "");
}

bool utility_panel_row(const PanelHost *host, PanelKind kind, int index, ListRow *row)
{
    if (kind == PANEL_SOUNDS) {
        sound_row(host, index, row);
    } else if (index == ALARM_ROW) {
        copy_text(row->title, sizeof row->title, "Alarm");
        alarm_panel_summary(host->alarm, host->prefs->twelve_hour, row->value, sizeof row->value);
    } else if (index == SOUNDS_ROW) {
        copy_text(row->title, sizeof row->title, "Sleep sounds");
        copy_text(row->value, sizeof row->value, sounder_name(host->sounder->sound));
    } else {
        copy_text(row->title, sizeof row->title, "Sleep timer");
        setup_sleep_text(host->sleep, host->now_ms, row->value, sizeof row->value);
    }
    return true;
}

void utility_panel_label(PanelKind kind, char *label, uint32_t capacity)
{
    copy_text(label, capacity, kind == PANEL_SOUNDS ? "SLEEP SOUNDS" : "UTILITIES");
}

static void sound_ok(const PanelHost *host, int sound)
{
    Sounder *sounder = host->sounder;
    if (sounder->sound == sound) {
        sounder_stop(sounder);
        setup_sleep_set(host->sleep, 0, host->now_ms);
        return;
    }
    bool sounding = sounder->sound != SOUNDER_NONE;
    if (!sounder_play(sounder, host->player, sound)) {
        copy_text(host->panels->note, sizeof host->panels->note, "That sound isn't on the card");
        return;
    }
    if (!sounding) {
        setup_sleep_set(host->sleep, host->prefs->sounds_timer, host->now_ms);
    }
}

PanelAnswer utility_panel_ok(const PanelHost *host, PanelKind kind, int index)
{
    if (kind == PANEL_UTILITIES && index == ALARM_ROW) {
        return (PanelAnswer){.act = PANEL_OPEN, .kind = PANEL_ALARM};
    }
    if (kind == PANEL_UTILITIES && index == SOUNDS_ROW) {
        return (PanelAnswer){.act = PANEL_OPEN, .kind = PANEL_SOUNDS};
    }
    if (kind == PANEL_UTILITIES) {
        setup_sleep_next(host->sleep, host->now_ms);
    } else if (index == SOUND_TIMER_ROW) {
        Prefs *prefs = host->prefs;
        prefs->sounds_timer = (uint8_t)((prefs->sounds_timer + 1) % SETUP_SLEEP_CHOICES);
        (void)prefs_save(prefs);
        if (host->sounder->sound != SOUNDER_NONE) {
            setup_sleep_set(host->sleep, prefs->sounds_timer, host->now_ms);
        }
    } else {
        sound_ok(host, index - FIRST_SOUND_ROW);
    }
    return (PanelAnswer){.act = PANEL_STAY};
}
