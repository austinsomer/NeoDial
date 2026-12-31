#include <string.h>

#include "app/startup.h"
#include "check.h"
#include "hal_stubs.h"
#include "neodial/panels.h"

enum {
    CUSTOM_ROW = 8,
    FILE_ROW = 9
};

static Panels panels;
static Prefs prefs;
static EqualizerStore equalizer;
static bool file_parses;
static EqualizerTextError file_error;

static bool read_equalizer(const char *name, EqualizerCurve *curve, EqualizerTextError *error)
{
    CHECK(strcmp(name, "HD 600.txt") == 0);
    *curve = (EqualizerCurve){.band_count = 1};
    *error = file_error;
    return file_parses;
}

const AppStartup *app_startup_borrow(void)
{
    static const AppStartup STARTUP = {.magic = APP_STARTUP_MAGIC,
                                       .read_equalizer = read_equalizer};
    return &STARTUP;
}

void app_startup_return(void)
{
}

static PanelHost host(void)
{
    return (PanelHost){.panels = &panels, .prefs = &prefs, .equalizer = &equalizer};
}

static void begin(void)
{
    panels = (Panels){.depth = 1, .equalizer_files = {.count = 1}};
    memcpy(panels.equalizer_files.names[0], "HD 600\0txt", sizeof "HD 600\0txt");
    equalizer = (EqualizerStore){.choice = equalizer_file_defaults()};
    file_parses = true;
    file_error = (EqualizerTextError){.problem = EQUALIZER_TEXT_OK};
}

static PanelAnswer press(PanelKind kind, int row)
{
    PanelHost place = host();
    panels.note[0] = '\0';
    return panel_ok(&place, kind, row);
}

static bool turn(int row, int steps)
{
    PanelHost place = host();
    return panel_change(&place, PANEL_EQUALIZER_BANDS, row, steps);
}

static ListRow row_of(PanelKind kind, int index)
{
    PanelHost place = host();
    PanelView view = {.host = &place, .kind = kind};
    ListRow row = {.valid = false};
    CHECK(panel_row(&view, index, &row));
    return row;
}

static void the_list_has_presets_custom_and_files(void)
{
    begin();
    PanelHost place = host();
    CHECK_EQUAL(FILE_ROW + 1, panel_rows(&place, PANEL_EQUALIZER));
    CHECK(strcmp(row_of(PANEL_EQUALIZER, 1).title, "Off") == 0);
    CHECK(strcmp(row_of(PANEL_EQUALIZER, CUSTOM_ROW).title, "Custom") == 0);
    CHECK(strcmp(row_of(PANEL_EQUALIZER, FILE_ROW).title, "HD 600") == 0);
}

static void ok_uses_a_preset_and_marks_it(void)
{
    begin();
    CHECK_EQUAL(PANEL_STAY, press(PANEL_EQUALIZER, 3).act);
    CHECK_EQUAL(EQUALIZER_PRESET_BASS, equalizer.choice.preset);
    CHECK(row_of(PANEL_EQUALIZER, 3).marked);
    CHECK(!row_of(PANEL_EQUALIZER, 1).marked);
}

static void ok_uses_a_file_and_marks_it(void)
{
    begin();
    press(PANEL_EQUALIZER, FILE_ROW);
    CHECK_EQUAL(EQUALIZER_PRESET_FILE, equalizer.choice.preset);
    CHECK(strcmp(equalizer.choice.preset_name, "HD 600.txt") == 0);
    CHECK(row_of(PANEL_EQUALIZER, FILE_ROW).marked);
    PanelHost place = host();
    CHECK_EQUAL(FILE_ROW, panel_first(&place, PANEL_EQUALIZER));
}

static void a_bad_file_says_which_line_and_changes_nothing(void)
{
    begin();
    file_parses = false;
    file_error = (EqualizerTextError){.line = 4, .problem = EQUALIZER_TEXT_GAIN};
    press(PANEL_EQUALIZER, FILE_ROW);
    CHECK(strcmp(panels.note, "Can't use line 4 of that file") == 0);
    CHECK_EQUAL(EQUALIZER_PRESET_OFF, equalizer.choice.preset);
}

static void a_band_is_taken_hold_of_and_turned(void)
{
    begin();
    CHECK_EQUAL(PANEL_EQUALIZER_BANDS, press(PANEL_EQUALIZER, CUSTOM_ROW).kind);
    CHECK_EQUAL(EQUALIZER_PRESET_CUSTOM, equalizer.choice.preset);
    CHECK(!turn(5, 1));
    press(PANEL_EQUALIZER_BANDS, 5);
    CHECK(turn(5, 1) && turn(5, 1));
    CHECK_EQUAL(2, equalizer.choice.custom_gains[4]);
    CHECK(strcmp(row_of(PANEL_EQUALIZER_BANDS, 5).title, "2.5 kHz") == 0);
    CHECK(strcmp(row_of(PANEL_EQUALIZER_BANDS, 5).value, "< +2 dB >") == 0);
    press(PANEL_EQUALIZER_BANDS, 5);
    CHECK(strcmp(row_of(PANEL_EQUALIZER_BANDS, 5).value, "+2 dB") == 0);
    press(PANEL_EQUALIZER_BANDS, 8);
    CHECK_EQUAL(0, equalizer.choice.custom_gains[4]);
}

static void a_band_stops_at_its_limits(void)
{
    begin();
    press(PANEL_EQUALIZER_BANDS, 1);
    for (int step = 0; step < 20; step++) {
        turn(1, -1);
    }
    CHECK_EQUAL(EQUALIZER_GAIN_MIN_DB, equalizer.choice.custom_gains[0]);
    CHECK(strcmp(row_of(PANEL_EQUALIZER_BANDS, 1).value, "< -12 dB >") == 0);
}

int main(void)
{
    CHECK_RUN(the_list_has_presets_custom_and_files, ok_uses_a_preset_and_marks_it,
              ok_uses_a_file_and_marks_it, a_bad_file_says_which_line_and_changes_nothing,
              a_band_is_taken_hold_of_and_turned, a_band_stops_at_its_limits);
}
