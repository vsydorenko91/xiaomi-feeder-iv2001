#include <string.h>

#include "unity.h"

#include "feed_meals.h"
#include "mqtt_meal.h"

static uint32_t s_t;

static void feed(uint16_t g, unsigned seconds)
{
    unsigned i;

    for (i = 0u; i < seconds; i++) {
        feed_meals_poll(1u, s_t, true, g);
        s_t += 1000u;
    }
}

void test_feed_meals_detects_simple_meal(void)
{
    feed_meal_t m;

    feed_meals_reset();
    s_t = 1000u;
    feed(20u, 5u);                 /* baseline 20 g */
    feed(17u, 10u);                /* cat eats */
    feed(14u, 10u);
    feed(12u, 59u);                /* quiet, not yet 60 s */
    TEST_ASSERT_FALSE(feed_meals_pop(&m));
    TEST_ASSERT_TRUE(feed_meals_eating());
    feed(12u, 3u);
    TEST_ASSERT_TRUE(feed_meals_pop(&m));
    TEST_ASSERT_EQUAL_UINT16(8u, m.grams);
    TEST_ASSERT_EQUAL_UINT32(1u, feed_meals_today_count());
    TEST_ASSERT_EQUAL_UINT16(8u, feed_meals_today_g());
    TEST_ASSERT_FALSE(feed_meals_eating());
}

void test_feed_meals_ignores_small_noise(void)
{
    feed_meal_t m;

    feed_meals_reset();
    s_t = 1000u;
    feed(20u, 5u);
    feed(19u, 5u);
    feed(21u, 5u);
    feed(20u, 120u);
    TEST_ASSERT_FALSE(feed_meals_pop(&m));
    TEST_ASSERT_EQUAL_UINT8(0u, feed_meals_today_count());
}

void test_feed_meals_dispense_is_not_a_meal(void)
{
    feed_meal_t m;
    unsigned i;

    feed_meals_reset();
    s_t = 1000u;
    feed(5u, 5u);
    for (i = 0u; i < 10u; i++) {
        feed_meals_poll(1u, s_t, false, 0u);   /* dispensing: unknown */
        s_t += 1000u;
    }
    feed(13u, 120u);
    TEST_ASSERT_FALSE(feed_meals_pop(&m));
    /* then cat eats from the new level */
    feed(9u, 70u);
    TEST_ASSERT_TRUE(feed_meals_pop(&m));
    TEST_ASSERT_EQUAL_UINT16(4u, m.grams);
}

void test_feed_meals_bowl_lift_aborts_session(void)
{
    feed_meal_t m;

    feed_meals_reset();
    s_t = 1000u;
    feed(20u, 5u);
    feed(15u, 5u);
    feed_meals_poll(1u, s_t, false, 0u);
    s_t += 1000u;
    feed(15u, 120u);
    TEST_ASSERT_FALSE(feed_meals_pop(&m));
}

void test_feed_meals_day_rollover_resets_totals(void)
{
    feed_meal_t m;

    feed_meals_reset();
    s_t = 1000u;
    feed(20u, 5u);
    feed(10u, 70u);
    TEST_ASSERT_TRUE(feed_meals_pop(&m));
    TEST_ASSERT_EQUAL_UINT8(1u, feed_meals_today_count());
    feed_meals_poll(2u, s_t, true, 10u);
    TEST_ASSERT_EQUAL_UINT8(0u, feed_meals_today_count());
}

void test_mqtt_meal_format(void)
{
    feed_meal_t m = { 6u, 95u, 0u };
    char buf[96];

    TEST_ASSERT_TRUE(mqtt_meal_format(&m, buf, sizeof(buf)));
    TEST_ASSERT_EQUAL_STRING("{\"event_type\":\"meal\",\"grams\":6,\"duration_s\":95}", buf);
}
