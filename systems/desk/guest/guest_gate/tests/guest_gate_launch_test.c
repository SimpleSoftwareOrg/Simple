#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/guest/guest_gate/guest_gate.h"

static guest_launch_settings guest_gate_launch_test_valid(void) {
    guest_launch_settings settings;
    settings.image_path = "/fixture/guest/disk.img";
    settings.memory_mib = 2048u;
    settings.cpu_count = 2u;
    settings.monitor_socket_path = "/fixture/run/monitor.sock";
    settings.console_socket_path = "/fixture/run/console.sock";
    settings.shared_folder_path = "/fixture/media";
    settings.guest_name = "kiosk-guest";
    settings.tap_name = "tap-guest-1";
    return settings;
}

static void t_guest_gate_launch_build_matches_list(ctest_t *test) {
    static char buffer[4096];
    guest_launch_settings settings = guest_gate_launch_test_valid();
    uint32_t count = 0u;
    CHECK_EQ_U64(test, guest_gate_launch_arguments(&settings, buffer, 4096u, &count), 0u);
    CHECK_EQ_U64(test, count, 26u);
    CHECK_EQ_STR(test, buffer, "-name");
    CHECK_EQ_STR(test, buffer + 6u, "guest=kiosk-guest");
}

static void t_guest_gate_launch_refusals(ctest_t *test) {
    static char buffer[4096];
    guest_launch_settings settings = guest_gate_launch_test_valid();
    uint32_t count = 7u;
    memset(buffer, 0x5a, sizeof buffer);
    CHECK_EQ_U64(test, guest_gate_launch_arguments(&settings, buffer, 500u, &count), 13u);
    CHECK_EQ_U64(test, count, 0u);
    CHECK_EQ_U64(test, (unsigned char)buffer[0], 0x5au);
    count = 7u;
    CHECK_EQ_U64(test, guest_gate_launch_arguments(NULL, buffer, 4096u, &count), 1u);
    CHECK_EQ_U64(test, count, 0u);
    CHECK_EQ_U64(test, guest_gate_launch_arguments(&settings, buffer, 4096u, NULL), 1u);
}

CTEST_SUITE("guest_gate_launch",
    {"guest_gate_launch_build_matches_list", t_guest_gate_launch_build_matches_list},
    {"guest_gate_launch_refusals", t_guest_gate_launch_refusals})
