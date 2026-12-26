#include "check.h"
#include "device/dac_sequence.h"

static void bluetooth_at_full_volume_is_as_loud_as_stock(void)
{
    CHECK_EQUAL(0x00, dac_volume_value(50, DAC_CURVE_BLUETOOTH));
}

static void bluetooth_volume_falls_with_every_level(void)
{
    for (uint8_t level = 1; level < 50; level++) {
        CHECK(dac_volume_value(level, DAC_CURVE_BLUETOOTH) >
              dac_volume_value((uint8_t)(level + 1), DAC_CURVE_BLUETOOTH));
    }
    CHECK_EQUAL(0xFF, dac_volume_value(0, DAC_CURVE_BLUETOOTH));
}

static void replay_gain_never_pushes_bluetooth_past_full_volume(void)
{
    CHECK_EQUAL(0x00, dac_volume_with_gain(0x00, 12, DAC_CURVE_BLUETOOTH));
}

int main(void)
{
    static const TestCase cases[] = {
        TEST_CASE(bluetooth_at_full_volume_is_as_loud_as_stock),
        TEST_CASE(bluetooth_volume_falls_with_every_level),
        TEST_CASE(replay_gain_never_pushes_bluetooth_past_full_volume),
    };
    return test_run_all(cases, TEST_CASE_COUNT(cases));
}
