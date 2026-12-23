#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/guest/guest_gate/guest_gate.h"

static guest_launch_settings guest_gate_launch_test_valid(void) {
    return (guest_launch_settings){
        .texts = {
            [GUEST_LAUNCH_NAME] = "kiosk-guest",
            [GUEST_LAUNCH_KERNEL] = "/fixture/image/vmlinuz",
            [GUEST_LAUNCH_INITRD] = "/fixture/image/initrd.img",
            [GUEST_LAUNCH_IMAGE] = "/fixture/image/system.qcow2",
            [GUEST_LAUNCH_PROFILE] = "/fixture/profile.qcow2",
            [GUEST_LAUNCH_PROFILE_KEY] = "/fixture/profile.key",
            [GUEST_LAUNCH_FILTER_SOCKET] = "/fixture/filter/socket/filter.sock",
            [GUEST_LAUNCH_RUN_FOLDER] = "/fixture/run",
            [GUEST_LAUNCH_SHARED_FOLDER] = "/fixture/run/media",
            [GUEST_LAUNCH_READER_SOCKET] = "/fixture/run/read.sock",
            [GUEST_LAUNCH_MONITOR_SOCKET] = "/fixture/run/qmp.sock",
            [GUEST_LAUNCH_CONSOLE_SOCKET] = "/fixture/run/vnc.sock",
        },
        .memory_mib = 3072u,
        .cpu_count = 4u,
    };
}

static void t_guest_gate_launch_build_matches_list(ctest_t *test) {
    static char buffer[4096];
    guest_launch_settings settings = guest_gate_launch_test_valid();
    uint32_t count = 0u;
    CHECK_EQ_U64(test, guest_gate_launch_arguments(&settings, buffer, 4096u, &count), 0u);
    CHECK_EQ_U64(test, count, 59u);
    CHECK_EQ_STR(test, buffer, "-name");
    CHECK_EQ_STR(test, buffer + 6u, "guest=kiosk-guest");
}

static void t_guest_gate_launch_refusals(ctest_t *test) {
    static char buffer[4096];
    guest_launch_settings settings = guest_gate_launch_test_valid();
    uint32_t count = 7u;
    memset(buffer, 0x5a, sizeof buffer);
    CHECK_EQ_U64(test, guest_gate_launch_arguments(&settings, buffer, 1371u, &count), 13u);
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
