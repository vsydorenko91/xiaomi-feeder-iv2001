/* Tests: spec/30-processes/health-monitoring.md (history, problems, daily limit,
 * not-eaten) and dispense-cycle.md § Portion size (learning) — dispense wiring */

#include <string.h>

#include "unity.h"

#include "app.h"
#include "app_event.h"
#include "app_event_port.h"
#include "auto_tare.h"
#include "dispense.h"
#include "dispense_cli.h"
#include "display_presentation.h"
#include "fake_config_port.h"
#include "fake_display_port.h"
#include "fake_motor_port.h"
#include "fake_time.h"
#include "fake_time_port.h"
#include "time_sync.h"
#include "tz_rule.h"
#include "fake_weight_port.h"
#include "feed_bowl.h"
#include "feed_config.h"
#include "feed_history.h"
#include "feed_limit.h"
#include "feeder_runtime.h"
#include "motor_port_provider_host.h"
#include "portion_estimate.h"
#include "problem.h"
#include "schedule.h"
#include "weight_units.h"

extern void fake_app_event_q_reset(void);

static void setup(void)
{
    fake_time_reset();
    fake_config_port_reset();
    motor_port_host_reset();
    fake_motor_port_reset();
    fake_weight_port_reset();
    fake_weight_port_set_cal_status(WEIGHT_CAL_SUCCESS);
    fake_app_event_q_reset();
    fake_display_port_reset();
    display_presentation_reset();
    dispense_test_reset();
    dispense_cli_test_reset();
    app_test_reset();
    app_event_port_init();
    auto_tare_test_reset();
    feeder_runtime_test_reset();
    feed_history_test_reset();
    feed_limit_test_reset();
    problem_test_reset();
}

static void seed_bowl(int32_t grams)
{
    weight_dg_t dg = WEIGHT_G_TO_DG(grams);

    fake_weight_port_set_read_dg(dg);
    auto_tare_anchor(dg);
    app_bowl_dg_notify_read(dg, true, 0u);
}

/* Run one job: motor event, then the settle with the bowl at `after_g`. */
static void finish_job(app_event_type_t motor_event, int32_t after_g)
{
    app_event_t ev;

    memset(&ev, 0, sizeof(ev));
    ev.type = motor_event;
    TEST_ASSERT_TRUE(app_event_post(&ev));
    TEST_ASSERT_TRUE(app_step());
    fake_weight_port_set_read_dg(WEIGHT_G_TO_DG(after_g));
    dispense_poll(1000u);
    dispense_poll(1000u + DISPENSE_SETTLE_MS);
    TEST_ASSERT_FALSE(dispense_is_active());
    fake_motor_port_set_active(false);
}

void test_dispense_records_history_for_each_job(void)
{
    feed_record_t r;

    setup();
    seed_bowl(0);
    TEST_ASSERT_EQUAL(DISPENSE_SUBMIT_OK, dispense_submit_grams(30u, DISPENSE_SOURCE_SCHEDULE));
    TEST_ASSERT_TRUE(app_step());
    finish_job(EVT_BURST_DONE, 30);

    TEST_ASSERT_EQUAL_UINT(1u, feed_history_count());
    TEST_ASSERT_TRUE(feed_history_get(0u, &r));
    TEST_ASSERT_EQUAL_CHAR('s', r.src);
    TEST_ASSERT_EQUAL_UINT16(30u, r.want);
    TEST_ASSERT_EQUAL_INT16(30, r.got);
    TEST_ASSERT_TRUE(r.meas);
    TEST_ASSERT_EQUAL_STRING("ok", r.res);
    TEST_ASSERT_EQUAL_UINT8(3u, r.por);
    TEST_ASSERT_TRUE(r.bowl);
    TEST_ASSERT_EQUAL_UINT32(1u, feed_counter_get(FEED_COUNTER_OK));
    TEST_ASSERT_FALSE(problem_active());
}

/* "failed" with no explanation: a stuck job must leave a record and raise E1;
 * the next good feed clears it. */
void test_dispense_stuck_raises_feed_failed_until_next_ok(void)
{
    feed_record_t r;

    setup();
    seed_bowl(0);
    TEST_ASSERT_EQUAL(DISPENSE_SUBMIT_OK, dispense_submit_grams(30u, DISPENSE_SOURCE_SCHEDULE));
    TEST_ASSERT_TRUE(app_step());
    finish_job(EVT_MOTOR_FAULT, 0);

    TEST_ASSERT_TRUE(feed_history_get(0u, &r));
    TEST_ASSERT_EQUAL_STRING("stuck", r.res);
    TEST_ASSERT_TRUE(problem_is_set(PROBLEM_FEED_FAILED));
    TEST_ASSERT_EQUAL_UINT32(1u, feed_counter_get(FEED_COUNTER_FAILED));

    TEST_ASSERT_EQUAL(DISPENSE_SUBMIT_OK, dispense_submit_grams(10u, DISPENSE_SOURCE_MQTT));
    TEST_ASSERT_TRUE(app_step());
    finish_job(EVT_BURST_DONE, 10);
    TEST_ASSERT_FALSE(problem_is_set(PROBLEM_FEED_FAILED));
}

/* Motor counted holes but the bowl did not move: E1 "nothing fell". */
void test_dispense_nothing_fell_raises_feed_failed(void)
{
    setup();
    seed_bowl(20);
    TEST_ASSERT_EQUAL(DISPENSE_SUBMIT_OK, dispense_submit_grams(20u, DISPENSE_SOURCE_MQTT));
    TEST_ASSERT_TRUE(app_step());
    finish_job(EVT_BURST_DONE, 20);
    TEST_ASSERT_TRUE(problem_is_set(PROBLEM_FEED_FAILED));
}

/* The job still runs without the bowl, with an alert. */
void test_dispense_bowl_missing_still_dispenses_with_alert(void)
{
    feed_record_t r;

    setup();
    seed_bowl(-300);                                  /* bowl lifted */
    TEST_ASSERT_EQUAL(DISPENSE_SUBMIT_OK, dispense_submit_grams(20u, DISPENSE_SOURCE_SCHEDULE));
    TEST_ASSERT_TRUE(app_step());
    TEST_ASSERT_EQUAL(1u, fake_motor_port_burst_calls());
    TEST_ASSERT_TRUE(problem_is_set(PROBLEM_BOWL_MISSING));
    finish_job(EVT_BURST_DONE, -300);
    TEST_ASSERT_TRUE(feed_history_get(0u, &r));
    TEST_ASSERT_FALSE(r.bowl);
    TEST_ASSERT_FALSE(problem_is_set(PROBLEM_FEED_FAILED));
}

void test_dispense_daily_limit_shortens_then_refuses(void)
{
    feed_record_t r;

    setup();
    TEST_ASSERT_TRUE(feed_limit_set_daily_max_g(40u));
    seed_bowl(0);
    TEST_ASSERT_EQUAL(DISPENSE_SUBMIT_OK, dispense_submit_grams(30u, DISPENSE_SOURCE_SCHEDULE));
    TEST_ASSERT_TRUE(app_step());
    finish_job(EVT_BURST_DONE, 30);
    TEST_ASSERT_FALSE(problem_active());

    TEST_ASSERT_EQUAL(DISPENSE_SUBMIT_OK, dispense_submit_grams(30u, DISPENSE_SOURCE_MQTT));
    TEST_ASSERT_TRUE(app_step());
    TEST_ASSERT_EQUAL(1u, fake_motor_port_last_pulse_target());   /* 10 g left */
    TEST_ASSERT_FALSE(problem_active());
    finish_job(EVT_BURST_DONE, 40);

    TEST_ASSERT_EQUAL(DISPENSE_SUBMIT_OK, dispense_submit_grams(30u, DISPENSE_SOURCE_MQTT));
    TEST_ASSERT_TRUE(app_step());
    TEST_ASSERT_EQUAL(2u, fake_motor_port_burst_calls());          /* refused */
    TEST_ASSERT_FALSE(dispense_is_active());
    TEST_ASSERT_TRUE(feed_history_get(0u, &r));
    TEST_ASSERT_EQUAL_STRING("limit", r.res);
    TEST_ASSERT_FALSE(problem_active());
    TEST_ASSERT_EQUAL_UINT32(0, feed_counter_get(FEED_COUNTER_FAILED));
}

void test_schedule_fire_skips_when_daily_limit_reached(void)
{
    feed_record_t r;

    setup();
    TEST_ASSERT_TRUE(feed_limit_set_daily_max_g(20u));
    seed_bowl(0);
    TEST_ASSERT_EQUAL(DISPENSE_SUBMIT_OK, dispense_submit_grams(20u, DISPENSE_SOURCE_MQTT));
    TEST_ASSERT_TRUE(app_step());
    finish_job(EVT_BURST_DONE, 20);

    TEST_ASSERT_EQUAL(SCHEDULE_FIRE_SKIPPED_LIMIT, feed_schedule_fire(30u, 5000u));
    TEST_ASSERT_TRUE(feed_history_get(0u, &r));
    TEST_ASSERT_EQUAL_STRING("limit", r.res);
    TEST_ASSERT_FALSE(problem_active());
    TEST_ASSERT_EQUAL_UINT32(0, feed_counter_get(FEED_COUNTER_FAILED));
    TEST_ASSERT_EQUAL_CHAR('s', r.src);
    problem_raise(PROBLEM_FEED_FAILED, "stuck");
    TEST_ASSERT_EQUAL(SCHEDULE_FIRE_SKIPPED_LIMIT, feed_schedule_fire(30u, 6000u));
    TEST_ASSERT_EQUAL(PROBLEM_FEED_FAILED, problem_top());
}

void test_dispense_weighed_feed_refines_portion(void)
{
    setup();
    seed_bowl(0);
    TEST_ASSERT_EQUAL(DISPENSE_SUBMIT_OK, dispense_submit_grams(30u, DISPENSE_SOURCE_SCHEDULE));
    TEST_ASSERT_TRUE(app_step());
    finish_job(EVT_BURST_DONE, 36);                   /* 12 g per hole */
    TEST_ASSERT_TRUE(portion_estimate_dg() > 100);
    TEST_ASSERT_EQUAL(PORTION_CAL_LEARNED, portion_estimate_status());
}

void test_feed_limit_no_fractional_portion(void)
{
    setup();
    seed_bowl(0);
    TEST_ASSERT_TRUE(feed_limit_set_daily_max_g(32u));
    TEST_ASSERT_EQUAL(DISPENSE_SUBMIT_OK, dispense_submit_grams(30u, DISPENSE_SOURCE_MQTT));
    TEST_ASSERT_TRUE(app_step());
    finish_job(EVT_BURST_DONE, 30);
    TEST_ASSERT_EQUAL(SCHEDULE_FIRE_SKIPPED_LIMIT, feed_schedule_precheck(5000u));
    TEST_ASSERT_EQUAL(SCHEDULE_FIRE_SKIPPED_LIMIT, feed_schedule_fire(20u, 5000u));
    TEST_ASSERT_EQUAL(DISPENSE_SUBMIT_OK, dispense_submit_grams(20u, DISPENSE_SOURCE_MQTT));
    TEST_ASSERT_TRUE(app_step());
    TEST_ASSERT_EQUAL_UINT(1u, fake_motor_port_burst_calls());
    TEST_ASSERT_FALSE(dispense_is_active());
}

void test_feed_limit_compensation_cannot_bypass_cap(void)
{
    setup();
    seed_bowl(0);
    TEST_ASSERT_TRUE(feed_config_mode_set(DISPENSE_MODE_COMPENSATED));
    TEST_ASSERT_TRUE(feed_limit_set_daily_max_g(20u));
    TEST_ASSERT_EQUAL(DISPENSE_SUBMIT_OK, dispense_submit_grams(50u, DISPENSE_SOURCE_MQTT));
    TEST_ASSERT_TRUE(app_step());
    TEST_ASSERT_EQUAL_UINT(2u, fake_motor_port_last_pulse_target());
    finish_job(EVT_BURST_DONE, 19);
    TEST_ASSERT_EQUAL_UINT(1u, fake_motor_port_burst_calls());
}

/* dispense-cycle.md: scheduled mass correction. */
static void setup_balanced_schedule(void)
{
    setup();
    fake_time_port_reset();
    time_sync_test_reset();
    tz_rule_test_reset();
    TEST_ASSERT_EQUAL(PORT_OK, tz_rule_save_posix(fake_config_port_get(), "UTC0"));
    tz_rule_init();
    fake_time_port_set_epoch(1718841600LL);
    time_sync_init();
    time_sync_on_wifi_ready();
    fake_time_port_queue_sync_result(true, 1718841600LL);
    time_sync_poll(1000u);
    TEST_ASSERT_TRUE(time_sync_is_valid());
    TEST_ASSERT_TRUE(feed_config_mode_set(DISPENSE_MODE_COMPENSATED));
    TEST_ASSERT_TRUE(portion_estimate_calibrate(191, 3u));
}

static void start_eight_grams(dispense_source_t src, unsigned pulses)
{
    seed_bowl(0);
    TEST_ASSERT_EQUAL(DISPENSE_SUBMIT_OK, dispense_submit_grams(8u, src));
    TEST_ASSERT_TRUE(app_step());
    TEST_ASSERT_EQUAL_UINT(pulses, fake_motor_port_last_pulse_target());
}

void test_schedule_correction_tracks_under_and_over_across_reboot(void)
{
    feed_record_t r;
    char buf[384];
    setup_balanced_schedule();
    start_eight_grams(DISPENSE_SOURCE_SCHEDULE, 1);
    finish_job(EVT_BURST_DONE, 6);
    feed_history_test_reset();
    start_eight_grams(DISPENSE_SOURCE_MQTT, 1);
    finish_job(EVT_BURST_DONE, 6);
    start_eight_grams(DISPENSE_SOURCE_SCHEDULE, 2);
    finish_job(EVT_BURST_DONE, 12);
    TEST_ASSERT_TRUE(feed_history_get(0, &r));
    TEST_ASSERT_EQUAL_UINT(8, r.want);
    TEST_ASSERT_GREATER_THAN(0, feed_history_format_record(&r, buf, sizeof(buf)));
    TEST_ASSERT_NOT_NULL(strstr(buf, "\"adjust_dg\":20,\"carry_dg\":-20"));
    start_eight_grams(DISPENSE_SOURCE_SCHEDULE, 1);
    finish_job(EVT_BURST_DONE, 9);
    TEST_ASSERT_TRUE(feed_history_get(0, &r));
    TEST_ASSERT_GREATER_THAN(0, feed_history_format_record(&r, buf, sizeof(buf)));
    TEST_ASSERT_NOT_NULL(strstr(buf, "\"adjust_dg\":-20,\"carry_dg\":-30"));
}

void test_schedule_correction_respects_daily_limit(void)
{
    setup_balanced_schedule();
    TEST_ASSERT_TRUE(feed_limit_set_daily_max_g(15));
    start_eight_grams(DISPENSE_SOURCE_SCHEDULE, 1);
    finish_job(EVT_BURST_DONE, 6);
    start_eight_grams(DISPENSE_SOURCE_SCHEDULE, 1);
    TEST_ASSERT_FALSE(problem_active());
    finish_job(EVT_BURST_DONE, 6);
    TEST_ASSERT_FALSE(problem_active());
    TEST_ASSERT_EQUAL_UINT(2, fake_motor_port_burst_calls());
}

void test_schedule_correction_resets_next_day(void)
{
    setup_balanced_schedule();
    start_eight_grams(DISPENSE_SOURCE_SCHEDULE, 1);
    finish_job(EVT_BURST_DONE, 6);
    fake_time_port_set_epoch(1718841600LL + 86400LL);
    start_eight_grams(DISPENSE_SOURCE_SCHEDULE, 1);
    finish_job(EVT_BURST_DONE, 8);
}

void test_schedule_correction_ignores_failed_and_open_loop(void)
{
    setup_balanced_schedule();
    start_eight_grams(DISPENSE_SOURCE_SCHEDULE, 1);
    finish_job(EVT_MOTOR_FAULT, 4);
    start_eight_grams(DISPENSE_SOURCE_SCHEDULE, 1);
    finish_job(EVT_BURST_DONE, 6);
    TEST_ASSERT_TRUE(feed_config_mode_set(DISPENSE_MODE_OPEN_LOOP));
    start_eight_grams(DISPENSE_SOURCE_SCHEDULE, 1);
    finish_job(EVT_BURST_DONE, 6);
}

void test_schedule_correction_clamps_and_requires_trusted_scale(void)
{
    feed_record_t r;
    setup_balanced_schedule();
    start_eight_grams(DISPENSE_SOURCE_SCHEDULE, 1);
    finish_job(EVT_BURST_DONE, 15);
    TEST_ASSERT_TRUE(feed_history_get(0, &r));
    TEST_ASSERT_EQUAL_INT(-40, r.carry_dg);
    start_eight_grams(DISPENSE_SOURCE_SCHEDULE, 1);
    finish_job(EVT_BURST_DONE, 6);
    TEST_ASSERT_TRUE(feed_history_get(0, &r));
    TEST_ASSERT_EQUAL_INT(-30, r.adjust_dg); /* 5 g minimum */
    TEST_ASSERT_EQUAL_INT(-10, r.carry_dg);
    fake_weight_port_set_cal_status(WEIGHT_CAL_UNCALIBRATED);
    start_eight_grams(DISPENSE_SOURCE_SCHEDULE, 1);
    finish_job(EVT_BURST_DONE, 9);
    TEST_ASSERT_TRUE(feed_history_get(0, &r));
    TEST_ASSERT_FALSE(r.meas);
    TEST_ASSERT_EQUAL_INT(0, r.adjust_dg);
    TEST_ASSERT_EQUAL_INT(-10, r.carry_dg);
}

void test_schedule_correction_uses_half_portion_for_top_up(void)
{
    app_event_t ev = { .type = EVT_BURST_DONE };
    setup_balanced_schedule();
    start_eight_grams(DISPENSE_SOURCE_SCHEDULE, 1);
    TEST_ASSERT_TRUE(app_event_post(&ev));
    TEST_ASSERT_TRUE(app_step());
    fake_weight_port_set_read_dg(40);
    dispense_poll(1000u);
    dispense_poll(1000u + DISPENSE_SETTLE_MS);
    TEST_ASSERT_TRUE(dispense_is_active());
    TEST_ASSERT_EQUAL_UINT(2, fake_motor_port_burst_calls());
    TEST_ASSERT_EQUAL_UINT(1, fake_motor_port_last_pulse_target());
    finish_job(EVT_BURST_DONE, 10);
}

/* Replay two real morning weights on a fresh day, then exercise the gate. */
void test_schedule_correction_six_slot_day(void)
{
    static const unsigned pulses[] = {1, 1, 2, 1, 1, 1};
    static const int weights[] = {7, 6, 12, 7, 6, 7};
    feed_record_t r;
    uint32_t remaining;
    setup_balanced_schedule();
    TEST_ASSERT_TRUE(feed_limit_set_daily_max_g(48));
    for (unsigned i = 0; i < 6; i++) {
        start_eight_grams(DISPENSE_SOURCE_SCHEDULE, pulses[i]);
        finish_job(EVT_BURST_DONE, weights[i]);
        TEST_ASSERT_TRUE(feed_history_get(0, &r));
        if (i == 2) {
            TEST_ASSERT_EQUAL_INT(30, r.adjust_dg);
            TEST_ASSERT_EQUAL_INT(-10, r.carry_dg);
        }
    }
    TEST_ASSERT_TRUE(feed_limit_remaining_g(&remaining));
    TEST_ASSERT_EQUAL_UINT32(3, remaining);
    TEST_ASSERT_EQUAL(SCHEDULE_FIRE_SKIPPED_LIMIT, feed_schedule_precheck(9000u));
}

void test_schedule_correction_does_not_accumulate_skips(void)
{
    setup_balanced_schedule();
    start_eight_grams(DISPENSE_SOURCE_SCHEDULE, 1);
    finish_job(EVT_BURST_DONE, 7);
    TEST_ASSERT_TRUE(feed_config_overfill_threshold_g_set(30));
    TEST_ASSERT_TRUE(feed_config_overfill_enabled_set(true));
    app_test_finish_weight_boot();
    seed_bowl(31);
    TEST_ASSERT_EQUAL(SCHEDULE_FIRE_SKIPPED_FULL, feed_schedule_fire(8, 0));
    TEST_ASSERT_EQUAL_UINT(1, feed_history_count());
    start_eight_grams(DISPENSE_SOURCE_SCHEDULE, 1);
    finish_job(EVT_BURST_DONE, 9);
    feed_record_t r;
    TEST_ASSERT_TRUE(feed_history_get(0, &r));
    TEST_ASSERT_EQUAL_INT(10, r.adjust_dg);
    TEST_ASSERT_EQUAL_INT(0, r.carry_dg);
}
