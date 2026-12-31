#include "neodial/bt_menu.h"

#include <stddef.h>

#include "core/string_builder.h"

static const char BACK[] = "\xE2\x80\xB9 Back";

static void put(char *buffer, size_t capacity, const char *text)
{
    StringBuilder builder = string_builder_make(buffer, capacity);
    string_builder_append(&builder, text != NULL ? text : "");
}

static bool same_device(const HalBluetoothDevice *first, const HalBluetoothDevice *second)
{
    for (int index = 0; index < HAL_BLUETOOTH_ADDRESS_SIZE; index++) {
        if (first->address[index] != second->address[index]) {
            return false;
        }
    }
    return true;
}

static int saved_index(const BluetoothLink *link, const HalBluetoothDevice *device)
{
    for (int index = 0; index < link->saved.count; index++) {
        if (same_device(&link->saved.devices[index], device)) {
            return index;
        }
    }
    return -1;
}

static void add(BtRow *rows, int *count, BtRowKind kind, int index)
{
    rows[(*count)++] = (BtRow){kind, (uint8_t)index};
}

void bt_menu_build(BtMenu *menu, BluetoothLink *link, const HalBluetoothStatus *status)
{
    menu->link = link;
    menu->status = status;
    menu->count = 0;
    add(menu->rows, &menu->count, BT_ROW_BACK, 0);
    add(menu->rows, &menu->count, BT_ROW_POWER, 0);
    if (!link->saved.enabled) {
        return;
    }
    for (int index = 0; index < link->saved.count; index++) {
        add(menu->rows, &menu->count, BT_ROW_SAVED, index);
    }
    add(menu->rows, &menu->count, BT_ROW_PAIR, 0);
}

static void build_pair(BtMenu *menu, uint32_t now_ms)
{
    const HalBluetoothStatus *status = menu->status;
    menu->pair_count = 0;
    add(menu->pair_rows, &menu->pair_count, BT_ROW_BACK, 0);
    if (menu->asking) {
        add(menu->pair_rows, &menu->pair_count, BT_ROW_DISCONNECT, 0);
        return;
    }
    add(menu->pair_rows, &menu->pair_count, BT_ROW_SEARCH, 0);
    for (int index = 0; index < status->device_count; index++) {
        if (!bluetooth_link_knows(menu->link, &status->devices[index])) {
            add(menu->pair_rows, &menu->pair_count, BT_ROW_FOUND, index);
        }
    }
    if (menu->pair_count == 2 && now_ms - menu->looked_ms >= BT_PAIR_HINT_MS) {
        add(menu->pair_rows, &menu->pair_count, BT_ROW_HINT, 0);
    }
}

static const HalBluetoothDevice *row_device(const BtMenu *menu, BtRow row)
{
    if (row.kind == BT_ROW_SAVED) {
        return &menu->link->saved.devices[row.index];
    }
    return row.kind == BT_ROW_FOUND ? &menu->status->devices[row.index] : NULL;
}

int bt_menu_rebuild(BtMenu *menu, int selected)
{
    bool had = selected >= 0 && selected < menu->count;
    BtRow before = had ? menu->rows[selected] : (BtRow){BT_ROW_BACK, 0};
    const HalBluetoothDevice *device = had ? row_device(menu, before) : NULL;
    HalBluetoothDevice kept = device != NULL ? *device : (HalBluetoothDevice){0};
    bt_menu_build(menu, menu->link, menu->status);
    for (int index = 0; had && index < menu->count; index++) {
        const HalBluetoothDevice *now = row_device(menu, menu->rows[index]);
        bool same = device != NULL ? now != NULL && same_device(now, &kept)
                                   : menu->rows[index].kind == before.kind;
        if (same) {
            return index;
        }
    }
    return selected < menu->count ? selected : menu->count - 1;
}

static const char *saved_value(const BtMenu *menu, int index)
{
    switch (bluetooth_link_device_state(menu->link, index)) {
    case BLUETOOTH_DEVICE_PLAYING:
        return "Playing";
    case BLUETOOTH_DEVICE_CONNECTED:
        return "Connected";
    case BLUETOOTH_DEVICE_CONNECTING:
        return "Connecting\xE2\x80\xA6";
    case BLUETOOTH_DEVICE_IDLE:
        break;
    }
    if (bluetooth_link_missed(menu->link, index)) {
        return "Not found";
    }
    return bluetooth_link_nearby(menu->link, index) ? "Nearby" : NULL;
}

static const char *found_value(const BtMenu *menu, const HalBluetoothDevice *device)
{
    if (!menu->pairing || !same_device(device, &menu->paired)) {
        return NULL;
    }
    return bluetooth_link_connecting(menu->link) ? "Connecting\xE2\x80\xA6" : "Didn't connect";
}

bool bt_menu_row(void *context, int index, ListRow *row)
{
    const BtMenu *menu = context;
    if (index < 0 || index >= menu->count) {
        return false;
    }
    BtRow entry = menu->rows[index];
    const BluetoothLink *link = menu->link;
    switch (entry.kind) {
    case BT_ROW_BACK:
        put(row->title, sizeof row->title, BACK);
        break;
    case BT_ROW_POWER:
        put(row->title, sizeof row->title, "Bluetooth");
        put(row->value, sizeof row->value, link->saved.enabled ? "On" : "Off");
        break;
    case BT_ROW_SAVED:
        put(row->title, sizeof row->title, link->saved.devices[entry.index].name);
        put(row->value, sizeof row->value, saved_value(menu, entry.index));
        row->marked =
            link->connected && same_device(&link->linked, &link->saved.devices[entry.index]);
        break;
    case BT_ROW_PAIR:
        put(row->title, sizeof row->title, "Pair new device");
        break;
    default:
        return false;
    }
    return true;
}

BtPress bt_menu_press(BtMenu *menu, int index, uint32_t now_ms)
{
    if (index < 0 || index >= menu->count) {
        return BT_PRESS_STAY;
    }
    BtRow entry = menu->rows[index];
    BluetoothLink *link = menu->link;
    switch (entry.kind) {
    case BT_ROW_BACK:
        return BT_PRESS_BACK;
    case BT_ROW_POWER:
        bluetooth_link_set_enabled(link, !link->saved.enabled, now_ms);
        break;
    case BT_ROW_SAVED:
        menu->chosen = link->saved.devices[entry.index];
        return BT_PRESS_OPEN_DEVICE;
    case BT_ROW_PAIR:
        return BT_PRESS_OPEN_PAIR;
    default:
        break;
    }
    return BT_PRESS_STAY;
}

static void look(BtMenu *menu, uint32_t now_ms)
{
    menu->asking = false;
    menu->pairing = false;
    menu->unlinked = false;
    menu->looked_ms = now_ms;
    bluetooth_link_search(menu->link, now_ms);
}

void bt_pair_open(BtMenu *menu, uint32_t now_ms)
{
    menu->pair_open = true;
    menu->reconnect = !menu->link->held;
    menu->asking = menu->link->connected;
    if (!menu->asking) {
        look(menu, now_ms);
    }
    build_pair(menu, now_ms);
}

void bt_pair_close(BtMenu *menu, uint32_t now_ms)
{
    menu->pair_open = false;
    if (!menu->asking) {
        bluetooth_link_end_search(menu->link, menu->reconnect, now_ms);
    }
}

bool bt_pair_done(BtMenu *menu)
{
    menu->unlinked = menu->unlinked || !menu->link->connected;
    return !menu->asking && menu->unlinked && menu->link->connected;
}

int bt_pair_rebuild(BtMenu *menu, int selected, uint32_t now_ms)
{
    if (menu->asking && !menu->link->connected) {
        look(menu, now_ms);
    }
    bool had = selected >= 0 && selected < menu->pair_count;
    BtRow before = had ? menu->pair_rows[selected] : (BtRow){BT_ROW_BACK, 0};
    build_pair(menu, now_ms);
    for (int index = 0; had && before.kind == BT_ROW_FOUND && index < menu->pair_count; index++) {
        BtRow now = menu->pair_rows[index];
        if (now.kind == BT_ROW_FOUND && now.index == before.index) {
            return index;
        }
    }
    return selected < menu->pair_count ? selected : menu->pair_count - 1;
}

bool bt_pair_row(void *context, int index, ListRow *row)
{
    const BtMenu *menu = context;
    if (index < 0 || index >= menu->pair_count) {
        return false;
    }
    BtRow entry = menu->pair_rows[index];
    switch (entry.kind) {
    case BT_ROW_BACK:
        put(row->title, sizeof row->title, BACK);
        return true;
    case BT_ROW_DISCONNECT:
        put(row->title, sizeof row->title, "Disconnect and search");
        return true;
    case BT_ROW_SEARCH:
        put(row->title, sizeof row->title,
            bluetooth_link_searching(menu->link) ? "Searching\xE2\x80\xA6" : "Search again");
        return true;
    case BT_ROW_FOUND: {
        const HalBluetoothDevice *device = &menu->status->devices[entry.index];
        put(row->title, sizeof row->title, device->name);
        put(row->value, sizeof row->value, found_value(menu, device));
        return true;
    }
    case BT_ROW_HINT:
        put(row->title, sizeof row->title, "Use pairing mode");
        row->dim = true;
        return true;
    default:
        return false;
    }
}

BtPress bt_pair_press(BtMenu *menu, int index, uint32_t now_ms)
{
    if (index < 0 || index >= menu->pair_count) {
        return BT_PRESS_STAY;
    }
    BtRow entry = menu->pair_rows[index];
    switch (entry.kind) {
    case BT_ROW_BACK:
        return BT_PRESS_BACK;
    case BT_ROW_DISCONNECT:
        look(menu, now_ms);
        break;
    case BT_ROW_SEARCH:
        if (!bluetooth_link_searching(menu->link)) {
            look(menu, now_ms);
        }
        break;
    case BT_ROW_FOUND:
        menu->paired = menu->status->devices[entry.index];
        menu->pairing = true;
        bluetooth_link_pair(menu->link, &menu->paired, now_ms);
        menu->link->held = true;
        break;
    default:
        break;
    }
    return BT_PRESS_STAY;
}

static bool chosen_connected(const BtMenu *menu)
{
    const BluetoothLink *link = menu->link;
    return link->connected && same_device(&link->linked, &menu->chosen);
}

bool bt_device_row(void *context, int index, ListRow *row)
{
    const BtMenu *menu = context;
    switch (index) {
    case 0:
        put(row->title, sizeof row->title, BACK);
        return true;
    case 1:
        put(row->title, sizeof row->title, chosen_connected(menu) ? "Disconnect" : "Connect");
        return true;
    case 2:
        put(row->title, sizeof row->title, "Forget");
        return true;
    default:
        return false;
    }
}

BtPress bt_device_press(BtMenu *menu, int index, uint32_t now_ms)
{
    BluetoothLink *link = menu->link;
    int saved = saved_index(link, &menu->chosen);
    if (index == 1 && saved >= 0) {
        bluetooth_link_choose(link, saved, now_ms);
    } else if (index == 2 && saved >= 0) {
        bluetooth_link_forget(link, saved);
    } else if (index != 0) {
        return BT_PRESS_STAY;
    }
    return BT_PRESS_BACK;
}
