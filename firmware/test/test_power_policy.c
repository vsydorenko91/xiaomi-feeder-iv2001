#include <string.h>

#include "unity.h"

#include "battery_pct.h"
#include "fake_config_port.h"
#include "fake_mqtt_port.h"
#include "mqtt_outbox.h"
#include "mqtt_power.h"
#include "power_config.h"
#include "power_policy.h"

static power_policy_in_t batt_in(void)
{
    power_policy_in_t in;

    memset(&in, 0, sizeof(in));
    in.on_battery = true;
    in.pct_known = true;
    in.pct = 80u;
    in.wifi_mode = POWER_BATT_WIFI_SCHEDULED;
    return in;
}

void test_power_policy_mains_keeps_everything_on(void)
{
    power_policy_in_t in = batt_in();
    power_policy_out_t out;

    power_policy_reset();
    in.on_battery = false;
    power_policy_eval(&in, 10000000u, &out);
    TEST_ASSERT_TRUE(out.display_on);
    TEST_ASSERT_TRUE(out.wifi_wanted);
    TEST_ASSERT_EQUAL(POWER_LEVEL_NORMAL, out.level);
}

void test_power_policy_battery_display_times_out(void)
{
    power_policy_in_t in = batt_in();
    power_policy_out_t out;

    power_policy_reset();
    power_policy_note_activity(1000000u);
    power_policy_eval(&in, 1000000u + 29000u, &out);
    TEST_ASSERT_TRUE(out.display_on);
    power_policy_eval(&in, 1000000u + 31000u, &out);
    TEST_ASSERT_FALSE(out.display_on);
}

void test_power_policy_battery_display_on_while_dispensing(void)
{
    power_policy_in_t in = batt_in();
    power_policy_out_t out;

    power_policy_reset();
    in.dispensing = true;
    power_policy_eval(&in, 5000000u, &out);
    TEST_ASSERT_TRUE(out.display_on);
    TEST_ASSERT_TRUE(out.wifi_wanted);
}

void test_power_policy_scheduled_wifi_near_slot_only(void)
{
    power_policy_in_t in = batt_in();
    power_policy_out_t out;
    uint32_t now = POWER_POLICY_WIFI_CHECKIN_PERIOD_MS + 600000u; /* outside check-in */

    power_policy_reset();
    in.next_slot_known = true;
    in.next_slot_in_s = 3600;
    power_policy_eval(&in, now, &out);
    TEST_ASSERT_FALSE(out.wifi_wanted);

    in.next_slot_in_s = 90;
    power_policy_eval(&in, now, &out);
    TEST_ASSERT_TRUE(out.wifi_wanted);
}

void test_power_policy_scheduled_hourly_checkin(void)
{
    power_policy_in_t in = batt_in();
    power_policy_out_t out;

    power_policy_reset();
    power_policy_eval(&in, 2u * POWER_POLICY_WIFI_CHECKIN_PERIOD_MS + 1000u, &out);
    TEST_ASSERT_TRUE(out.wifi_wanted);
    power_policy_eval(&in, 2u * POWER_POLICY_WIFI_CHECKIN_PERIOD_MS + 1200000u, &out);
    TEST_ASSERT_FALSE(out.wifi_wanted);
}

void test_power_policy_wifi_on_mode_keeps_wifi(void)
{
    power_policy_in_t in = batt_in();
    power_policy_out_t out;

    power_policy_reset();
    in.wifi_mode = POWER_BATT_WIFI_ON;
    power_policy_eval(&in, 1200000u + POWER_POLICY_WIFI_CHECKIN_PERIOD_MS, &out);
    TEST_ASSERT_TRUE(out.wifi_wanted);
}

void test_power_policy_critical_drops_wifi_even_in_on_mode(void)
{
    power_policy_in_t in = batt_in();
    power_policy_out_t out;

    power_policy_reset();
    in.wifi_mode = POWER_BATT_WIFI_ON;
    in.pct = 4u;
    power_policy_eval(&in, 1200000u + POWER_POLICY_WIFI_CHECKIN_PERIOD_MS, &out);
    TEST_ASSERT_EQUAL(POWER_LEVEL_CRITICAL, out.level);
    TEST_ASSERT_FALSE(out.wifi_wanted);
}

void test_power_policy_levels(void)
{
    TEST_ASSERT_EQUAL(POWER_LEVEL_NORMAL, power_policy_level(true, true, 50u));
    TEST_ASSERT_EQUAL(POWER_LEVEL_LOW, power_policy_level(true, true, 10u));
    TEST_ASSERT_EQUAL(POWER_LEVEL_CRITICAL, power_policy_level(true, true, 5u));
    TEST_ASSERT_EQUAL(POWER_LEVEL_NORMAL, power_policy_level(false, true, 1u));
    TEST_ASSERT_EQUAL(POWER_LEVEL_NORMAL, power_policy_level(true, false, 0u));
}

void test_battery_pct_nimh_and_lithium_curves(void)
{
    TEST_ASSERT_EQUAL_UINT8(100u, battery_pct_from_mv(5700u, BATTERY_CHEM_AA_NIMH_4S));
    TEST_ASSERT_EQUAL_UINT8(50u, battery_pct_from_mv(5000u, BATTERY_CHEM_AA_NIMH_4S));
    TEST_ASSERT_EQUAL_UINT8(0u, battery_pct_from_mv(4300u, BATTERY_CHEM_AA_NIMH_4S));
    TEST_ASSERT_EQUAL_UINT8(100u, battery_pct_from_mv(7100u, BATTERY_CHEM_AA_LI_4S));
    /* NiMH full (5.6 V) reads only ~75 % on the alkaline curve. */
    TEST_ASSERT_EQUAL_UINT8(75u, battery_pct_from_mv(5600u, BATTERY_CHEM_AA_ALK_4S));
}

void test_battery_chem_name_parse_round_trip(void)
{
    battery_chemistry_t c;

    TEST_ASSERT_TRUE(battery_chem_parse("nimh", &c));
    TEST_ASSERT_EQUAL(BATTERY_CHEM_AA_NIMH_4S, c);
    TEST_ASSERT_EQUAL_STRING("lithium", battery_chem_name(BATTERY_CHEM_AA_LI_4S));
    TEST_ASSERT_FALSE(battery_chem_parse("lipo", &c));
}

void test_power_config_defaults_and_persist(void)
{
    fake_config_port_reset();
    TEST_ASSERT_EQUAL(BATTERY_CHEM_AA_ALK_4S, power_config_chemistry_get());
    TEST_ASSERT_EQUAL(POWER_BATT_WIFI_SCHEDULED, power_config_batt_wifi_get());
    TEST_ASSERT_TRUE(power_config_chemistry_set(BATTERY_CHEM_AA_NIMH_4S));
    TEST_ASSERT_TRUE(power_config_batt_wifi_set(POWER_BATT_WIFI_ON));
    TEST_ASSERT_EQUAL(BATTERY_CHEM_AA_NIMH_4S, power_config_chemistry_get());
    TEST_ASSERT_EQUAL(POWER_BATT_WIFI_ON, power_config_batt_wifi_get());
}

void test_mqtt_power_handle_sets_config_and_formats(void)
{
    char buf[128];
    const char *cmd = "{\"battery_type\": \"lithium\", \"battery_wifi\": \"off\"}";

    fake_config_port_reset();
    mqtt_power_test_reset();
    TEST_ASSERT_EQUAL(PORT_OK, mqtt_power_handle(cmd, strlen(cmd)));
    TEST_ASSERT_TRUE(mqtt_power_format_snapshot(buf, sizeof(buf)));
    TEST_ASSERT_EQUAL_STRING(
        "{\"level\":\"normal\",\"battery_type\":\"lithium\","
        "\"battery_wifi\":\"off\",\"display\":true}", buf);
}

void test_mqtt_power_handle_rejects_unknown(void)
{
    const char *bad = "{\"battery_type\":\"lipo\"}";
    const char *none = "{\"foo\":1}";

    fake_config_port_reset();
    TEST_ASSERT_EQUAL(PORT_ERR_INVALID_ARG, mqtt_power_handle(bad, strlen(bad)));
    TEST_ASSERT_EQUAL(PORT_ERR_INVALID_ARG, mqtt_power_handle(none, strlen(none)));
}

#include "mqtt_ha_discovery.h"

void test_mqtt_ha_battery_entities_fit_outbox(void)
{
    char buf[MQTT_OUTBOX_MAX_PAYLOAD];

    TEST_ASSERT_TRUE(mqtt_ha_format_battery_low_config(buf, sizeof(buf), "768722") > 0);
    TEST_ASSERT_NOT_NULL(strstr(buf, "\"device_class\":\"battery\""));
    TEST_ASSERT_TRUE(mqtt_ha_format_battery_type_config(buf, sizeof(buf), "768722") > 0);
    TEST_ASSERT_NOT_NULL(strstr(buf, "petfeeder/768722/cmd/power"));
    TEST_ASSERT_NOT_NULL(strstr(buf, "\"options\":[\"alkaline\",\"nimh\",\"lithium\"]"));
    TEST_ASSERT_TRUE(mqtt_ha_format_battery_wifi_config(buf, sizeof(buf), "768722") > 0);
}

#include "device_config.h"
#include "mqtt_device.h"
#include "feed_config.h"

void test_device_config_defaults_and_round_trip(void)
{
    fake_config_port_reset();
    TEST_ASSERT_EQUAL(DISPLAY_MODE_WEIGHT, device_config_display_mode_get());
    TEST_ASSERT_EQUAL_UINT8(4u, device_config_brightness_get());
    TEST_ASSERT_EQUAL_UINT8(0u, device_config_portion_g_get());
    TEST_ASSERT_TRUE(device_config_display_mode_set(DISPLAY_MODE_EATEN));
    TEST_ASSERT_TRUE(device_config_brightness_set(2u));
    TEST_ASSERT_FALSE(device_config_brightness_set(5u));
    TEST_ASSERT_TRUE(device_config_portion_g_set(8u));
    TEST_ASSERT_FALSE(device_config_portion_g_set(3u));
    TEST_ASSERT_EQUAL(DISPLAY_MODE_EATEN, device_config_display_mode_get());
    TEST_ASSERT_EQUAL_UINT8(2u, device_config_brightness_get());
    TEST_ASSERT_EQUAL_UINT8(8u, device_config_portion_g_get());
}

void test_mqtt_device_handlers_and_settings_json(void)
{
    char buf[128];
    const char *disp = "{\"mode\": \"eaten_today\", \"brightness\": 3}";

    fake_config_port_reset();
    mqtt_device_test_reset();
    TEST_ASSERT_EQUAL(PORT_OK, mqtt_device_handle_display(disp, strlen(disp)));
    TEST_ASSERT_EQUAL(PORT_OK, mqtt_device_handle_child_lock("ON", 2u));
    TEST_ASSERT_EQUAL(PORT_OK, mqtt_device_handle_portion("8", 1u));
    TEST_ASSERT_EQUAL(PORT_ERR_INVALID_ARG, mqtt_device_handle_portion("3", 1u));
    TEST_ASSERT_EQUAL(PORT_ERR_INVALID_ARG, mqtt_device_handle_child_lock("maybe", 5u));
    TEST_ASSERT_TRUE(mqtt_device_format_display(buf, sizeof(buf)));
    TEST_ASSERT_EQUAL_STRING("{\"mode\":\"eaten_today\",\"brightness\":3,"
                             "\"child_lock\":\"ON\",\"portion_g\":8}", buf);
    TEST_ASSERT_TRUE(feed_config_child_lock_is_active());
}

void test_mqtt_device_progress_format(void)
{
    dispense_progress_t p = { true, false, 8u, 35, 1u };
    char buf[96];

    TEST_ASSERT_TRUE(mqtt_device_format_progress(&p, buf, sizeof(buf)));
    TEST_ASSERT_EQUAL_STRING("{\"state\":\"motor\",\"target_g\":8,\"dispensed_g\":3.5,\"batch\":1}", buf);
    p.active = false;
    p.dispensed_dg = 80;
    TEST_ASSERT_TRUE(mqtt_device_format_progress(&p, buf, sizeof(buf)));
    TEST_ASSERT_EQUAL_STRING("{\"state\":\"idle\",\"target_g\":8,\"dispensed_g\":8.0,\"batch\":1}", buf);
}

void test_mqtt_ha_new_settings_entities_fit(void)
{
    char buf[MQTT_OUTBOX_MAX_PAYLOAD];

    TEST_ASSERT_TRUE(mqtt_ha_format_display_mode_config(buf, sizeof(buf), "768722") > 0);
    TEST_ASSERT_NOT_NULL(strstr(buf, "petfeeder/768722/cmd/display"));
    TEST_ASSERT_TRUE(mqtt_ha_format_display_brightness_config(buf, sizeof(buf), "768722") > 0);
    TEST_ASSERT_TRUE(mqtt_ha_format_child_lock_config(buf, sizeof(buf), "768722") > 0);
    TEST_ASSERT_NOT_NULL(strstr(buf, "petfeeder/768722/cmd/child_lock"));
    TEST_ASSERT_TRUE(mqtt_ha_format_portion_config(buf, sizeof(buf), "768722") > 0);
    TEST_ASSERT_TRUE(mqtt_ha_format_dispense_progress_config(buf, sizeof(buf), "768722") > 0);
    TEST_ASSERT_NOT_NULL(strstr(buf, "\"json_attributes_topic\":\"petfeeder/768722/dispense/status\""));
}
