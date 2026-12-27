/* Tests: spec/30-processes/feed-daily.md */

#include "unity.h"

#include "feed_daily.h"

static void settle(uint16_t day, uint16_t bowl_g)
{
    unsigned i;

    for (i = 0; i < FEED_DAILY_STABLE_SAMPLES; i++) {
        (void)feed_daily_poll(day, true, bowl_g);
    }
}

void test_feed_daily_leftover_captured_on_first_stable_reading(void)
{
    feed_daily_reset();
    settle(1u, 15u);

    TEST_ASSERT_TRUE(feed_daily_day_valid());
    TEST_ASSERT_EQUAL_UINT16(15u, feed_daily_leftover_g());
    TEST_ASSERT_EQUAL_UINT16(0u, feed_daily_eaten_g());
}

void test_feed_daily_unstable_reading_is_ignored(void)
{
    feed_daily_reset();
    (void)feed_daily_poll(1u, true, 15u);
    (void)feed_daily_poll(1u, true, 40u);
    (void)feed_daily_poll(1u, true, 15u);

    TEST_ASSERT_EQUAL_UINT16(0u, feed_daily_leftover_g());
}

void test_feed_daily_user_example_leftover_15_norm_50(void)
{
    /* 6 slots x ~8 g = 48 g planned; 15 g left from yesterday. */
    feed_daily_reset();
    settle(1u, 15u);

    /* 05:30, cum 8 g: already 15 g offered -> skip */
    TEST_ASSERT_EQUAL_UINT8(0u, feed_daily_slot_grams(8u, 8u));
    /* 09:00, cum 16 g: 1 g short -> below minimum, skip */
    TEST_ASSERT_EQUAL_UINT8(0u, feed_daily_slot_grams(8u, 16u));
    /* 12:00, cum 24 g: 9 g short -> capped at slot's 8 g */
    TEST_ASSERT_EQUAL_UINT8(8u, feed_daily_slot_grams(8u, 24u));
    feed_daily_on_dispensed(8);
    /* 15:30, cum 32 g: 15+8=23 offered -> 9 short -> 8 */
    TEST_ASSERT_EQUAL_UINT8(8u, feed_daily_slot_grams(8u, 32u));
    feed_daily_on_dispensed(8);
    TEST_ASSERT_EQUAL_UINT16(16u, feed_daily_dispensed_g());
}

void test_feed_daily_eaten_tracks_drop_and_is_monotonic(void)
{
    feed_daily_reset();
    settle(1u, 10u);
    feed_daily_on_dispensed(20);
    settle(1u, 30u);
    TEST_ASSERT_EQUAL_UINT16(0u, feed_daily_eaten_g());

    settle(1u, 12u);
    TEST_ASSERT_EQUAL_UINT16(18u, feed_daily_eaten_g());

    /* Cat presses the bowl: heavier reading never reduces eaten. */
    settle(1u, 20u);
    TEST_ASSERT_EQUAL_UINT16(18u, feed_daily_eaten_g());
}

void test_feed_daily_rollover_resets_counters(void)
{
    feed_daily_reset();
    settle(1u, 10u);
    feed_daily_on_dispensed(30);
    settle(1u, 5u);
    TEST_ASSERT_EQUAL_UINT16(35u, feed_daily_eaten_g());

    settle(2u, 5u);
    TEST_ASSERT_EQUAL_UINT16(5u, feed_daily_leftover_g());
    TEST_ASSERT_EQUAL_UINT16(0u, feed_daily_dispensed_g());
    TEST_ASSERT_EQUAL_UINT16(0u, feed_daily_eaten_g());
}

void test_feed_daily_dispense_before_stable_not_counted_as_leftover(void)
{
    feed_daily_reset();
    (void)feed_daily_poll(1u, false, 0u);
    feed_daily_on_dispensed(10);
    settle(1u, 13u);

    TEST_ASSERT_EQUAL_UINT16(3u, feed_daily_leftover_g());
}

void test_feed_daily_empty_bowl_full_slot(void)
{
    feed_daily_reset();
    settle(1u, 0u);

    TEST_ASSERT_EQUAL_UINT8(8u, feed_daily_slot_grams(8u, 8u));
}
