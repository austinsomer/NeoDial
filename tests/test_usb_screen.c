#include "check.h"
#include "device/usb_screen.h"

static uint32_t rest_after(uint32_t at_ms, uint32_t read, uint32_t took_ms)
{
    UsbScreen screen;
    usb_screen_start(&screen, 1000);
    CHECK(usb_screen_due(&screen, 1000));
    usb_screen_step(&screen, read, 0, 1000 + at_ms);
    uint32_t drawn_ms = 1000 + at_ms + took_ms;
    usb_screen_drawn(&screen, drawn_ms);
    uint32_t rest_ms = 0;
    while (!usb_screen_due(&screen, drawn_ms + rest_ms)) {
        rest_ms++;
    }
    return rest_ms;
}

static void it_rests_between_frames(void)
{
    CHECK(rest_after(2000, 0, 5) == USB_SCREEN_FRAME_MS);
    CHECK(rest_after(2000, 0, 50) == 150);
}

static void a_slow_frame_leaves_a_busy_computer_most_of_the_time(void)
{
    CHECK(rest_after(2000, 500, 40) == 4000);
}

static void it_moves_faster_just_after_connecting(void)
{
    CHECK(rest_after(100, 500, 5) == 33);
    CHECK(rest_after(100, 500, 50) == 50);
}

static void writing_raises_the_bars_and_counts_as_copying(void)
{
    UsbScreen screen;
    usb_screen_start(&screen, 0);
    usb_screen_step(&screen, 0, 200, 100);
    CHECK(screen.energy > 0 && screen.energy < USB_SCREEN_FULL);
    CHECK(usb_screen_copying(&screen, 100));
    usb_screen_step(&screen, 0, 400, 200);
    usb_screen_step(&screen, 0, 600, 300);
    usb_screen_step(&screen, 0, 800, 400);
    CHECK(screen.energy == USB_SCREEN_FULL);
    for (uint32_t now_ms = 500; now_ms <= 2300; now_ms += 100) {
        usb_screen_step(&screen, 0, 800, now_ms);
    }
    CHECK(screen.energy == 0);
    CHECK(usb_screen_copying(&screen, 2399));
    CHECK(!usb_screen_copying(&screen, 2400));
}

static void reading_raises_the_bars_without_copying(void)
{
    UsbScreen screen;
    usb_screen_start(&screen, 0);
    usb_screen_step(&screen, 200, 0, 100);
    CHECK(screen.energy > 0);
    CHECK(!usb_screen_copying(&screen, 100));
}

static void a_few_sectors_leave_the_bars_calm(void)
{
    UsbScreen screen;
    usb_screen_start(&screen, 0);
    usb_screen_step(&screen, 4, 4, 100);
    CHECK(screen.energy == 0);
    CHECK(!usb_screen_copying(&screen, 100));
}

static void counters_and_clock_may_wrap(void)
{
    UsbScreen screen;
    usb_screen_start(&screen, UINT32_MAX - 20);
    usb_screen_step(&screen, 0, UINT32_MAX - 10, UINT32_MAX - 20);
    usb_screen_step(&screen, 0, 100, 80);
    CHECK(screen.energy > 0);
    CHECK(usb_screen_copying(&screen, 80));
}

int main(void)
{
    CHECK_RUN(it_rests_between_frames, a_slow_frame_leaves_a_busy_computer_most_of_the_time,
              it_moves_faster_just_after_connecting, writing_raises_the_bars_and_counts_as_copying,
              reading_raises_the_bars_without_copying, a_few_sectors_leave_the_bars_calm,
              counters_and_clock_may_wrap);
}
