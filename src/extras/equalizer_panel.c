#include "neodial/equalizer_panel.h"

#include "core/string_builder.h"

enum {
    FIRST_PRESET_ROW = 1,
    CUSTOM_ROW = FIRST_PRESET_ROW + EQUALIZER_PRESET_CUSTOM,
    FIRST_FILE_ROW = CUSTOM_ROW + 1,
    FIRST_BAND_ROW = 1,
    FLAT_ROW = FIRST_BAND_ROW + EQUALIZER_CUSTOM_BANDS,
    BAND_ROWS = FLAT_ROW + 1,
    KILOHERTZ = 1000,
    TENTH_KILOHERTZ = 100
};

static void copy_text(char *buffer, uint32_t capacity, const char *text)
{
    StringBuilder builder = string_builder_make(buffer, capacity);
    string_builder_append(&builder, text);
}

static bool same_name(const char *first, const char *second)
{
    uint32_t index = 0;
    while (first[index] != '\0' && first[index] == second[index]) {
        index++;
    }
    return first[index] == second[index];
}

static int file_in_use(const PanelHost *host)
{
    const EqualizerFileList *files = &host->panels->equalizer_files;
    char name[EQUALIZER_PRESET_NAME_CAPACITY];
    for (int file = 0; file < files->count; file++) {
        equalizer_files_name(files, file, name);
        if (same_name(name, host->equalizer->choice.preset_name)) {
            return file;
        }
    }
    return -1;
}

static int row_in_use(const PanelHost *host)
{
    EqualizerPreset preset = host->equalizer->choice.preset;
    if (preset != EQUALIZER_PRESET_FILE) {
        return FIRST_PRESET_ROW + (int)preset;
    }
    int file = file_in_use(host);
    return file < 0 ? -1 : FIRST_FILE_ROW + file;
}

int equalizer_panel_rows(const PanelHost *host, PanelKind kind)
{
    return kind == PANEL_EQUALIZER ? FIRST_FILE_ROW + host->panels->equalizer_files.count
                                   : BAND_ROWS;
}

int equalizer_panel_first(const PanelHost *host, PanelKind kind)
{
    int row = kind == PANEL_EQUALIZER ? row_in_use(host) : FIRST_BAND_ROW;
    return row < 0 ? FIRST_PRESET_ROW : row;
}

static void choice_row(const PanelHost *host, int index, ListRow *row)
{
    copy_text(row->title, sizeof row->title,
              index >= FIRST_FILE_ROW
                  ? host->panels->equalizer_files.names[index - FIRST_FILE_ROW]
                  : setup_preset_name((EqualizerPreset)(index - FIRST_PRESET_ROW)));
    row->marked = index == row_in_use(host);
    copy_text(row->value, sizeof row->value,
              row->marked           ? "In use"
              : index == CUSTOM_ROW ? "Set by hand"
                                    : "");
}

static void frequency_text(uint32_t hertz, StringBuilder *builder)
{
    if (hertz < KILOHERTZ) {
        string_builder_append_unsigned(builder, hertz);
        string_builder_append(builder, " Hz");
        return;
    }
    string_builder_append_unsigned(builder, hertz / KILOHERTZ);
    if (hertz % KILOHERTZ != 0) {
        string_builder_append_char(builder, '.');
        string_builder_append_unsigned(builder, hertz % KILOHERTZ / TENTH_KILOHERTZ);
    }
    string_builder_append(builder, " kHz");
}

static void gain_text(int gain, StringBuilder *builder)
{
    if (gain != 0) {
        string_builder_append_char(builder, gain > 0 ? '+' : '-');
    }
    string_builder_append_unsigned(builder, (uint32_t)(gain < 0 ? -gain : gain));
    string_builder_append(builder, " dB");
}

static void band_row(const PanelHost *host, int index, ListRow *row)
{
    if (index == FLAT_ROW) {
        copy_text(row->title, sizeof row->title, "Set all to 0");
        return;
    }
    int band = index - FIRST_BAND_ROW;
    bool editing = host->panels->editing && index == host->panels->field;
    StringBuilder title = string_builder_make(row->title, sizeof row->title);
    frequency_text(EQUALIZER_CUSTOM_FREQUENCIES[band], &title);
    StringBuilder value = string_builder_make(row->value, sizeof row->value);
    string_builder_append(&value, editing ? "< " : "");
    gain_text(host->equalizer->choice.custom_gains[band], &value);
    string_builder_append(&value, editing ? " >" : "");
}

bool equalizer_panel_row(const PanelHost *host, PanelKind kind, int index, ListRow *row)
{
    if (kind == PANEL_EQUALIZER) {
        choice_row(host, index, row);
    } else {
        band_row(host, index, row);
    }
    return true;
}

void equalizer_panel_label(PanelKind kind, char *label, uint32_t capacity)
{
    copy_text(label, capacity, kind == PANEL_EQUALIZER ? "EQUALIZER" : "CUSTOM EQUALIZER");
}

bool equalizer_panel_change(const PanelHost *host, int index, int steps)
{
    if (!host->panels->editing) {
        return false;
    }
    int8_t *gain = &host->equalizer->choice.custom_gains[index - FIRST_BAND_ROW];
    int level = *gain + (steps > 0 ? 1 : -1);
    if (level >= EQUALIZER_GAIN_MIN_DB && level <= EQUALIZER_GAIN_MAX_DB) {
        *gain = (int8_t)level;
        (void)equalizer_store_apply(host->equalizer);
    }
    return true;
}

static void keep(const PanelHost *host)
{
    if (!equalizer_store_save(host->equalizer)) {
        copy_text(host->panels->note, sizeof host->panels->note, "Couldn't save it");
    }
}

static void use_preset(const PanelHost *host, EqualizerPreset preset)
{
    host->equalizer->choice.preset = preset;
    (void)equalizer_store_apply(host->equalizer);
    keep(host);
}

static void problem_text(EqualizerTextError error, StringBuilder *note)
{
    if (error.problem == EQUALIZER_TEXT_TOO_LARGE) {
        string_builder_append(note, "That file is too big");
    } else if (error.problem == EQUALIZER_TEXT_EMPTY) {
        string_builder_append(note, "No filters in that file");
    } else if (error.problem == EQUALIZER_TEXT_TOO_MANY_FILTERS) {
        string_builder_append(note, "Too many filters in that file");
    } else if (error.line > 0) {
        string_builder_append(note, "Can't use line ");
        string_builder_append_unsigned(note, error.line);
        string_builder_append(note, " of that file");
    } else {
        string_builder_append(note, "Can't read that file");
    }
}

static void use_file(const PanelHost *host, int file)
{
    char name[EQUALIZER_PRESET_NAME_CAPACITY];
    EqualizerTextError error = {.problem = EQUALIZER_TEXT_UNREADABLE};
    equalizer_files_name(&host->panels->equalizer_files, file, name);
    if (equalizer_store_select_file(host->equalizer, name, &error)) {
        keep(host);
        return;
    }
    StringBuilder note = string_builder_make(host->panels->note, sizeof host->panels->note);
    problem_text(error, &note);
}

static void set_flat(const PanelHost *host)
{
    for (int band = 0; band < EQUALIZER_CUSTOM_BANDS; band++) {
        host->equalizer->choice.custom_gains[band] = 0;
    }
    use_preset(host, EQUALIZER_PRESET_CUSTOM);
}

static void band_ok(const PanelHost *host, int index)
{
    Panels *panels = host->panels;
    if (index == FLAT_ROW) {
        set_flat(host);
        return;
    }
    panels->field = index;
    panels->editing = !panels->editing;
    if (!panels->editing) {
        keep(host);
    }
}

PanelAnswer equalizer_panel_ok(const PanelHost *host, PanelKind kind, int index)
{
    if (kind == PANEL_EQUALIZER_BANDS) {
        band_ok(host, index);
    } else if (index >= FIRST_FILE_ROW) {
        use_file(host, index - FIRST_FILE_ROW);
    } else {
        use_preset(host, (EqualizerPreset)(index - FIRST_PRESET_ROW));
        if (index == CUSTOM_ROW) {
            return (PanelAnswer){.act = PANEL_OPEN, .kind = PANEL_EQUALIZER_BANDS};
        }
    }
    return (PanelAnswer){.act = PANEL_STAY};
}
