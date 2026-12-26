#include <stdbool.h>
#include <stdint.h>

#include "board.h"
#include "core/resident.h"
#include "cru.h"
#include "device/pcf8563.h"
#include "gpio.h"
#include "hal/time.h"
#include "i2c.h"
#include "registers.h"

#define GRF_PIN_GROUPS (GRF_BASE + 0xBCu)
#define I2C_CLOCK_DIVIDER 0x04u

#ifdef ECHO_BOARD_NEO
#define RTC_BUS_BASE 0x40040000u
#define RTC_PIN_GROUP 0x00030000u
#else
#define RTC_BUS_BASE 0x40050000u
#define RTC_PIN_GROUP 0x000C0008u
#endif

enum {
#ifdef ECHO_BOARD_NEO
    RTC_GATE = 0x83,
    RTC_RESET = 0x1A,
    RTC_PIN_FUNCTION = 1,
    RTC_BUS_KHZ = 200,
    RTC_TIMEOUT_MS = 10,
#else
    RTC_GATE = 0x84,
    RTC_RESET = 0x1B,
    RTC_PIN_FUNCTION = 3,
    RTC_BUS_KHZ = 100,
    RTC_TIMEOUT_MS = 2,
#endif
    RESET_SETTLE_US = 200
};

#ifdef ECHO_BOARD_NEO
static const GpioPin RTC_PINS[] = {{2, 10}, {2, 11}};
#else
static const GpioPin RTC_PINS[] = {{2, 12}, {2, 13}};
#endif
static const uint8_t READ_HEADER[] = {PCF8563_WRITE_ADDRESS, PCF8563_FIRST_REGISTER};

ECHO_RESIDENT_CODE static uint32_t start_bus(I2cPort *port)
{
    cru_gate(RTC_GATE, true);
    uint32_t previous_divider = register_read(RTC_BUS_BASE + I2C_CLOCK_DIVIDER);
    gpio_mux(RTC_PINS[0], RTC_PIN_FUNCTION);
    gpio_mux(RTC_PINS[1], RTC_PIN_FUNCTION);
    register_write(GRF_PIN_GROUPS, RTC_PIN_GROUP);
    cru_reset(RTC_RESET, true);
    board_delay_us(RESET_SETTLE_US);
    cru_reset(RTC_RESET, false);
    i2c_port_start(port, RTC_BUS_BASE, RTC_TIMEOUT_MS, RTC_BUS_KHZ);
    return previous_divider;
}

static void release_bus(uint32_t previous_divider)
{
    register_write(RTC_BUS_BASE + I2C_CLOCK_DIVIDER, previous_divider);
}

ECHO_RESIDENT_CODE bool hal_time_read(HalTime *time)
{
    I2cPort port;
    uint8_t registers[PCF8563_REGISTER_COUNT];
    *time = (HalTime){.present = false};
    uint32_t previous_divider = start_bus(&port);
    bool answered =
        i2c_receive(&port, READ_HEADER, sizeof READ_HEADER, registers, sizeof registers);
    release_bus(previous_divider);
    if (answered) {
        pcf8563_decode(registers, time);
    }
    return answered;
}

ECHO_RESIDENT_CODE bool hal_time_write(const HalTime *time)
{
    I2cPort port;
    uint8_t run[] = {PCF8563_WRITE_ADDRESS, PCF8563_CONTROL_REGISTER, 0};
    uint8_t frame[2 + PCF8563_TIME_REGISTER_COUNT] = {PCF8563_WRITE_ADDRESS, PCF8563_TIME_REGISTER};
    pcf8563_encode(time, frame + 2);
    uint32_t previous_divider = start_bus(&port);
    bool written = i2c_send(&port, run, sizeof run) &&
                   (i2c_send(&port, frame, sizeof frame) || i2c_send(&port, frame, sizeof frame));
    release_bus(previous_divider);
    return written;
}
