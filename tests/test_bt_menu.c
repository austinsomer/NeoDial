#include <string.h>

#include "check.h"
#include "neodial/bt_menu.h"

HalBluetoothStatus *stub_bluetooth(void);

static const HalBluetoothDevice HEADPHONES = {{1, 2, 3, 4, 5, 6}, "WH-1000XM3"};
static const HalBluetoothDevice SPEAKER = {{9, 8, 7, 6, 5, 4}, "Speaker"};

static BluetoothLink link;
static BtMenu menu;

static void start(bool enabled, bool remembered)
{
    link = (BluetoothLink){0};
    menu = (BtMenu){0};
    link.saved.enabled = enabled;
    if (remembered) {
        link.saved.devices[0] = HEADPHONES;
        link.saved.count = 1;
    }
    HalBluetoothStatus *status = stub_bluetooth();
    *status = (HalBluetoothStatus){.state = HAL_BLUETOOTH_READY, .device_count = 2};
    status->devices[0] = HEADPHONES;
    status->devices[1] = SPEAKER;
    bt_menu_build(&menu, &link, status);
}

static ListRow row_at(int index)
{
    ListRow row = {0};
    CHECK(bt_menu_row(&menu, index, &row));
    return row;
}

static void off_shows_only_the_switch(void)
{
    start(false, true);
    CHECK_EQUAL(2, menu.count);
    CHECK(strcmp(row_at(0).title, "\xE2\x80\xB9 Back") == 0);
    CHECK(strcmp(row_at(1).title, "Bluetooth") == 0);
    CHECK(strcmp(row_at(1).value, "Off") == 0);
}

static ListRow pair_row_at(int index)
{
    ListRow row = {0};
    CHECK(bt_pair_row(&menu, index, &row));
    return row;
}

static void on_lists_remembered_devices_then_pairing(void)
{
    start(true, true);
    CHECK_EQUAL(4, menu.count);
    CHECK(strcmp(row_at(1).value, "On") == 0);
    CHECK(strcmp(row_at(2).title, "WH-1000XM3") == 0);
    CHECK(strcmp(row_at(2).value, "Nearby") == 0);
    CHECK(strcmp(row_at(3).title, "Pair new device") == 0);
    link.missed = 1;
    CHECK(strcmp(row_at(2).value, "Not found") == 0);
    CHECK_EQUAL(BT_PRESS_OPEN_PAIR, bt_menu_press(&menu, 3, 1000));
}

static void pairing_searches_and_lists_only_new_devices(void)
{
    start(true, true);
    bt_pair_open(&menu, 1000);
    CHECK(link.search_now);
    CHECK_EQUAL(3, menu.pair_count);
    CHECK(strcmp(pair_row_at(1).title, "Searching\xE2\x80\xA6") == 0);
    CHECK(strcmp(pair_row_at(2).title, "Speaker") == 0);
}

static void choosing_a_new_device_pairs_and_finishes(void)
{
    start(true, true);
    bt_pair_open(&menu, 1000);
    CHECK_EQUAL(BT_PRESS_STAY, bt_pair_press(&menu, 2, 2000));
    CHECK(link.has_target);
    CHECK(strcmp(pair_row_at(2).value, "Connecting\xE2\x80\xA6") == 0);
    CHECK(!bt_pair_done(&menu));
    link.has_target = false;
    CHECK(strcmp(pair_row_at(2).value, "Didn't connect") == 0);
    link.connected = true;
    link.linked = SPEAKER;
    CHECK(bt_pair_done(&menu));
}

static void pairing_asks_before_it_disconnects(void)
{
    start(true, true);
    link.connected = true;
    link.linked = HEADPHONES;
    bt_pair_open(&menu, 1000);
    CHECK(!link.search_now);
    CHECK_EQUAL(2, menu.pair_count);
    CHECK(strcmp(pair_row_at(1).title, "Disconnect and search") == 0);
    CHECK(!bt_pair_done(&menu));
    (void)bt_pair_press(&menu, 1, 2000);
    CHECK(link.search_now);
    CHECK(!bt_pair_done(&menu));
    link.connected = false;
    CHECK(!bt_pair_done(&menu));
}

static void leaving_the_search_lets_the_last_headphones_return(void)
{
    start(true, true);
    bt_pair_open(&menu, 1000);
    CHECK(link.held);
    bt_pair_close(&menu, 2000);
    CHECK(!link.held);
    CHECK(!link.search_now);
    link.held = true;
    bt_pair_open(&menu, 3000);
    bt_pair_close(&menu, 4000);
    CHECK(link.held);
}

static void a_search_without_results_gives_a_hint(void)
{
    start(true, true);
    stub_bluetooth()->device_count = 1;
    bt_pair_open(&menu, 1000);
    CHECK_EQUAL(1, bt_pair_rebuild(&menu, 1, 1000 + BT_PAIR_HINT_MS - 1));
    CHECK_EQUAL(2, menu.pair_count);
    (void)bt_pair_rebuild(&menu, 1, 1000 + BT_PAIR_HINT_MS);
    CHECK_EQUAL(3, menu.pair_count);
    CHECK(pair_row_at(2).dim);
}

static void a_remembered_device_opens_its_page(void)
{
    start(true, true);
    CHECK_EQUAL(BT_PRESS_OPEN_DEVICE, bt_menu_press(&menu, 2, 1000));
    CHECK(strcmp(menu.chosen.name, "WH-1000XM3") == 0);
    ListRow row = {0};
    CHECK(bt_device_row(&menu, 1, &row));
    CHECK(strcmp(row.title, "Connect") == 0);
    CHECK_EQUAL(BT_PRESS_BACK, bt_device_press(&menu, 1, 1000));
    CHECK(link.has_target);
}

static void forgetting_removes_the_device(void)
{
    start(true, true);
    (void)bt_menu_press(&menu, 2, 1000);
    CHECK_EQUAL(BT_PRESS_BACK, bt_device_press(&menu, 2, 1000));
    CHECK_EQUAL(0, link.saved.count);
    (void)bt_menu_rebuild(&menu, 2);
    CHECK_EQUAL(3, menu.count);
    CHECK(strcmp(row_at(2).title, "Pair new device") == 0);
}

static void a_connected_device_offers_disconnect(void)
{
    start(true, true);
    link.connected = true;
    link.linked = HEADPHONES;
    stub_bluetooth()->state = HAL_BLUETOOTH_CONNECTED;
    bt_menu_build(&menu, &link, stub_bluetooth());
    CHECK_EQUAL(4, menu.count);
    CHECK(strcmp(row_at(2).value, "Connected") == 0);
    CHECK(row_at(2).marked);
    (void)bt_menu_press(&menu, 2, 1000);
    ListRow row = {0};
    CHECK(bt_device_row(&menu, 1, &row));
    CHECK(strcmp(row.title, "Disconnect") == 0);
}

static void switching_on_shows_the_devices(void)
{
    start(false, false);
    CHECK_EQUAL(BT_PRESS_STAY, bt_menu_press(&menu, 1, 1000));
    CHECK(link.saved.enabled);
    CHECK_EQUAL(1, bt_menu_rebuild(&menu, 1));
    CHECK_EQUAL(3, menu.count);
    CHECK(strcmp(row_at(2).title, "Pair new device") == 0);
}

static void the_selection_follows_a_device_that_moves(void)
{
    start(true, true);
    link.saved.devices[1] = HEADPHONES;
    link.saved.devices[0] = SPEAKER;
    link.saved.count = 2;
    menu.rows[2].index = 1;
    CHECK_EQUAL(3, bt_menu_rebuild(&menu, 2));
}

static void the_selection_stays_on_the_search_row(void)
{
    start(true, false);
    link.saved.devices[0] = SPEAKER;
    link.saved.count = 1;
    CHECK_EQUAL(3, bt_menu_rebuild(&menu, 2));
    CHECK(strcmp(row_at(3).title, "Pair new device") == 0);
}

int main(void)
{
    CHECK_RUN(off_shows_only_the_switch, on_lists_remembered_devices_then_pairing,
              pairing_searches_and_lists_only_new_devices, choosing_a_new_device_pairs_and_finishes,
              pairing_asks_before_it_disconnects,
              leaving_the_search_lets_the_last_headphones_return,
              a_search_without_results_gives_a_hint, a_remembered_device_opens_its_page,
              forgetting_removes_the_device, a_connected_device_offers_disconnect,
              switching_on_shows_the_devices, the_selection_follows_a_device_that_moves,
              the_selection_stays_on_the_search_row);
}
