/* Tests: spec/30-processes/uart-console.md § Security (remote console gate) */

#include "unity.h"

#include "remote_cli_gate.h"

void test_remote_cli_gate_closed_after_boot(void)
{
    remote_cli_gate_test_reset();
    TEST_ASSERT_FALSE(remote_cli_gate_open());
}

void test_remote_cli_gate_opens_and_closes_by_command(void)
{
    remote_cli_gate_test_reset();
    TEST_ASSERT_EQUAL(PORT_OK, remote_cli_gate_handle("ON", 2u));
    TEST_ASSERT_TRUE(remote_cli_gate_open());
    TEST_ASSERT_EQUAL(PORT_OK, remote_cli_gate_handle("OFF", 3u));
    TEST_ASSERT_FALSE(remote_cli_gate_open());
    TEST_ASSERT_NOT_EQUAL(PORT_OK, remote_cli_gate_handle("maybe", 5u));
}

void test_remote_cli_gate_closes_itself_after_an_hour(void)
{
    remote_cli_gate_test_reset();
    (void)remote_cli_gate_handle("ON", 2u);
    remote_cli_gate_poll(1000u);
    remote_cli_gate_poll(1000u + REMOTE_CLI_GATE_MS - 1u);
    TEST_ASSERT_TRUE(remote_cli_gate_open());
    remote_cli_gate_poll(1000u + REMOTE_CLI_GATE_MS);
    TEST_ASSERT_FALSE(remote_cli_gate_open());
}
