#pragma once

#include <stdbool.h>
#include <stdint.h>

enum {
    USB_SCREEN_FULL = 1000,
    USB_SCREEN_FRAME_MS = 100,
    USB_SCREEN_COPYING_MS = 2000
};

typedef struct UsbScreen {
    uint32_t read;
    uint32_t written;
    uint32_t wrote_ms;
    uint32_t moved_ms;
    uint32_t started_ms;
    uint32_t stepped_ms;
    uint32_t drawn_ms;
    uint32_t wait_ms;
    int energy;
    bool wrote;
    bool moved;
} UsbScreen;

void usb_screen_start(UsbScreen *screen, uint32_t now_ms);
bool usb_screen_due(const UsbScreen *screen, uint32_t now_ms);
void usb_screen_step(UsbScreen *screen, uint32_t read, uint32_t written, uint32_t now_ms);
void usb_screen_drawn(UsbScreen *screen, uint32_t now_ms);
bool usb_screen_copying(const UsbScreen *screen, uint32_t now_ms);
