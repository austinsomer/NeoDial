#include "neodial/bt_log.h"

#include <stdbool.h>

#include "core/string_builder.h"
#include "hal/bluetooth.h"
#include "hal/storage.h"

static const char PATH[] = "/.echo/bluetooth.log";

enum {
    FILE_BYTES = HAL_RESERVE_CLEARED_BYTES,
    LINE_BYTES = 64,
    LINES = FILE_BYTES / LINE_BYTES
};

static struct {
    bool ready;
    uint8_t seen;
    uint8_t state;
    uint8_t line;
} bt_log;

static void append_hex(StringBuilder *text, uint8_t byte)
{
    static const char DIGITS[] = "0123456789ABCDEF";
    string_builder_append_char(text, DIGITS[byte >> 4]);
    string_builder_append_char(text, DIGITS[byte & 0x0F]);
}

static void write_line(const HalBluetoothStatus *status, const Player *player, uint32_t now_ms,
                       uint8_t news)
{
    char line[LINE_BYTES + 1];
    StringBuilder text = string_builder_make(line, sizeof line);
    string_builder_append_unsigned(&text, now_ms / 100);
    string_builder_append(&text, " s");
    string_builder_append_unsigned(&text, status->state);
    string_builder_append(&text, " p");
    string_builder_append_unsigned(&text, player->state);
    string_builder_append(&text, " v");
    string_builder_append_unsigned(&text, player->volume);
    const HalBluetoothLink *link = &status->link;
    int shown = news < 3 ? news : 3;
    for (int index = link->event_count - shown; index < link->event_count; index++) {
        string_builder_append_char(&text, ' ');
        string_builder_append_char(&text, link->events[index][0]);
        string_builder_append_char(&text, link->events[index][1]);
    }
    string_builder_append(&text, " |");
    for (int index = 0; index < link->recent_length; index++) {
        append_hex(&text, link->recent[index]);
    }
    int length = 0;
    while (line[length] != '\0') {
        length++;
    }
    while (length < LINE_BYTES - 1) {
        line[length++] = ' ';
    }
    line[LINE_BYTES - 1] = '\n';
    (void)hal_file_write_at(PATH, (uint32_t)bt_log.line * LINE_BYTES, line, LINE_BYTES);
    bt_log.line = (uint8_t)((bt_log.line + 1) % LINES);
}

void bt_log_step(const Player *player, uint32_t now_ms)
{
    const HalBluetoothStatus *status = hal_bluetooth_status();
    uint8_t news = (uint8_t)(status->link.event_total - bt_log.seen);
    if (news == 0 && status->state == bt_log.state) {
        return;
    }
    if (!bt_log.ready) {
        HalReserveResult made = hal_file_reserve(PATH, FILE_BYTES);
        if (made != HAL_RESERVE_EXISTS && made != HAL_RESERVE_CREATED) {
            return;
        }
        bt_log.ready = true;
    }
    bt_log.seen = status->link.event_total;
    bt_log.state = (uint8_t)status->state;
    write_line(status, player, now_ms, news);
}
