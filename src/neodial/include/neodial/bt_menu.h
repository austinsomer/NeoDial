#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "engine/bluetooth_link.h"
#include "engine/bluetooth_store.h"
#include "hal/bluetooth.h"
#include "neodial/row_list.h"

enum {
    BT_MENU_ROWS = 3 + BLUETOOTH_STORE_DEVICES,
    BT_PAIR_ROWS = 3 + HAL_BLUETOOTH_DEVICE_CAPACITY,
    BT_PAIR_HINT_MS = 8000,
    BT_DEVICE_ROWS = 3,
    BT_MENU_REDRAW_MS = 250
};

typedef enum BtRowKind {
    BT_ROW_BACK,
    BT_ROW_POWER,
    BT_ROW_SAVED,
    BT_ROW_PAIR,
    BT_ROW_DISCONNECT,
    BT_ROW_SEARCH,
    BT_ROW_FOUND,
    BT_ROW_HINT
} BtRowKind;

typedef struct BtRow {
    BtRowKind kind;
    uint8_t index;
} BtRow;

typedef struct BtMenu {
    BluetoothLink *link;
    const HalBluetoothStatus *status;
    int count;
    BtRow rows[BT_MENU_ROWS];
    int pair_count;
    BtRow pair_rows[BT_PAIR_ROWS];
    bool pair_open;
    bool asking;
    bool unlinked;
    bool reconnect;
    uint32_t looked_ms;
    bool pairing;
    HalBluetoothDevice paired;
    HalBluetoothDevice chosen;
} BtMenu;

typedef enum BtPress {
    BT_PRESS_STAY,
    BT_PRESS_BACK,
    BT_PRESS_OPEN_DEVICE,
    BT_PRESS_OPEN_PAIR
} BtPress;

void bt_menu_build(BtMenu *menu, BluetoothLink *link, const HalBluetoothStatus *status);
int bt_menu_rebuild(BtMenu *menu, int selected);
bool bt_menu_row(void *context, int index, ListRow *row);
BtPress bt_menu_press(BtMenu *menu, int index, uint32_t now_ms);
void bt_pair_open(BtMenu *menu, uint32_t now_ms);
void bt_pair_close(BtMenu *menu, uint32_t now_ms);
bool bt_pair_done(BtMenu *menu);
int bt_pair_rebuild(BtMenu *menu, int selected, uint32_t now_ms);
bool bt_pair_row(void *context, int index, ListRow *row);
BtPress bt_pair_press(BtMenu *menu, int index, uint32_t now_ms);
bool bt_device_row(void *context, int index, ListRow *row);
BtPress bt_device_press(BtMenu *menu, int index, uint32_t now_ms);
