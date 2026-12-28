#include "check.h"
#include "device/card_watch.h"

static int run(CardWatch *watch, bool present, uint32_t from_ms, uint32_t to_ms)
{
    int found = 0;
    for (uint32_t now = from_ms; now < to_ms; now += 4) {
        found += card_watch_step(watch, present, now) ? 1 : 0;
    }
    return found;
}

static void a_card_there_from_the_start_is_not_new(void)
{
    CardWatch watch = {0};
    CHECK_EQUAL(0, run(&watch, true, 0, 10000));
}

static void a_card_put_in_after_starting_without_one_is_found_once(void)
{
    CardWatch watch = {0};
    CHECK_EQUAL(0, run(&watch, false, 0, 5000));
    CHECK_EQUAL(0, run(&watch, true, 5000, 5700));
    CHECK_EQUAL(1, run(&watch, true, 5700, 20000));
}

static void taking_the_card_out_and_back_finds_it_again(void)
{
    CardWatch watch = {0};
    CHECK_EQUAL(0, run(&watch, true, 0, 1000));
    CHECK_EQUAL(0, run(&watch, false, 1000, 3000));
    CHECK_EQUAL(1, run(&watch, true, 3000, 5000));
    CHECK_EQUAL(0, run(&watch, false, 5000, 7000));
    CHECK_EQUAL(1, run(&watch, true, 7000, 9000));
}

static void a_short_bounce_is_ignored(void)
{
    CardWatch watch = {0};
    CHECK_EQUAL(0, run(&watch, true, 0, 1000));
    CHECK_EQUAL(0, run(&watch, false, 1000, 1080));
    CHECK_EQUAL(0, run(&watch, true, 1080, 5000));
}

static void a_card_still_sliding_in_waits_until_it_is_steady(void)
{
    CardWatch watch = {0};
    CHECK_EQUAL(0, run(&watch, false, 0, 1000));
    CHECK_EQUAL(0, run(&watch, true, 1000, 1400));
    CHECK_EQUAL(0, run(&watch, false, 1400, 1440));
    CHECK_EQUAL(0, run(&watch, true, 1440, 2100));
    CHECK_EQUAL(1, run(&watch, true, 2100, 3000));
}

int main(void)
{
    static const TestCase cases[] = {
        TEST_CASE(a_card_there_from_the_start_is_not_new),
        TEST_CASE(a_card_put_in_after_starting_without_one_is_found_once),
        TEST_CASE(taking_the_card_out_and_back_finds_it_again),
        TEST_CASE(a_short_bounce_is_ignored),
        TEST_CASE(a_card_still_sliding_in_waits_until_it_is_steady),
    };
    return test_run_all(cases, TEST_CASE_COUNT(cases));
}
