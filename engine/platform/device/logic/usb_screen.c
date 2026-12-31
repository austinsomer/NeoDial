#include "device/usb_screen.h"

enum {
    MOVED_SECTORS = 16,
    MOVING_MS = 500,
    RISE_MS = 300,
    FALL_MS = 700,
    ARRIVING_MS = 700,
    ARRIVING_FRAME_MS = 33,
    ARRIVING_REST = 1,
    CALM_REST = 3,
    MOVING_REST = 100
};

void usb_screen_start(UsbScreen *screen, uint32_t now_ms)
{
    *screen = (UsbScreen){.started_ms = now_ms, .stepped_ms = now_ms, .drawn_ms = now_ms};
}

bool usb_screen_due(const UsbScreen *screen, uint32_t now_ms)
{
    return now_ms - screen->drawn_ms >= screen->wait_ms;
}

static int moved_toward(int energy, bool moving, uint32_t passed_ms)
{
    uint32_t passed = passed_ms < FALL_MS ? passed_ms : FALL_MS;
    int change = (int)(passed * USB_SCREEN_FULL / (moving ? RISE_MS : FALL_MS));
    int next = moving ? energy + change : energy - change;
    if (next < 0) {
        return 0;
    }
    return next < USB_SCREEN_FULL ? next : USB_SCREEN_FULL;
}

void usb_screen_step(UsbScreen *screen, uint32_t read, uint32_t written, uint32_t now_ms)
{
    if (written - screen->written >= MOVED_SECTORS) {
        screen->wrote = true;
        screen->wrote_ms = now_ms;
    }
    if (read - screen->read + written - screen->written >= MOVED_SECTORS) {
        screen->moved = true;
        screen->moved_ms = now_ms;
    }
    screen->read = read;
    screen->written = written;
    screen->moved = screen->moved && now_ms - screen->moved_ms < MOVING_MS;
    screen->wrote = usb_screen_copying(screen, now_ms);
    screen->energy = moved_toward(screen->energy, screen->moved, now_ms - screen->stepped_ms);
    screen->stepped_ms = now_ms;
}

void usb_screen_drawn(UsbScreen *screen, uint32_t now_ms)
{
    bool arriving = now_ms - screen->started_ms < ARRIVING_MS;
    uint32_t calm = screen->moved ? MOVING_REST : CALM_REST;
    uint32_t rest_ms = (now_ms - screen->stepped_ms) * (arriving ? ARRIVING_REST : calm);
    uint32_t least_ms = arriving ? ARRIVING_FRAME_MS : USB_SCREEN_FRAME_MS;
    screen->drawn_ms = now_ms;
    screen->wait_ms = rest_ms > least_ms ? rest_ms : least_ms;
}

bool usb_screen_copying(const UsbScreen *screen, uint32_t now_ms)
{
    return screen->wrote && now_ms - screen->wrote_ms < USB_SCREEN_COPYING_MS;
}
