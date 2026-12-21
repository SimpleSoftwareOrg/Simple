#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/guest/guest_launch/guest_launch.h"

static guest_launch_settings guest_launch_test_valid(void) {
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

static const char guest_launch_test_expected[] =
    "-name\0"
    "guest=kiosk-guest\0"
    "-enable-kvm\0"
    "-nodefaults\0"
    "-m\0"
    "2048\0"
    "-smp\0"
    "2\0"
    "-drive\0"
    "file=/fixture/guest/disk.img,if=virtio,media=disk\0"
    "-device\0"
    "virtio-vga,edid=on,xres=1280,yres=800\0"
    "-device\0"
    "virtio-keyboard-pci\0"
    "-device\0"
    "virtio-tablet-pci\0"
    "-qmp\0"
    "unix:/fixture/run/monitor.sock,server=on,wait=off\0"
    "-vnc\0"
    "unix:/fixture/run/console.sock\0"
    "-netdev\0"
    "tap,id=guestnet0,ifname=tap-guest-1,script=no,downscript=no\0"
    "-device\0"
    "virtio-net-pci,netdev=guestnet0\0"
    "-virtfs\0"
    "local,path=/fixture/media,mount_tag=media,security_model=none,readonly=on\0";

static bool guest_launch_test_argument(const char *buffer, uint32_t count, uint32_t wanted,
                                       const char **text_out) {
    uint32_t used = 0u;
    uint32_t index;
    for (index = 0u; index < count; index++) {
        const char *text = buffer + used;
        uint32_t length = 0u;
        while (text[length] != '\0') length += 1u;
        if (index == wanted) {
            *text_out = text;
            return true;
        }
        used += length + 1u;
    }
    return false;
}

static uint32_t guest_launch_test_total_bytes(const char *buffer, uint32_t count) {
    uint32_t used = 0u;
    uint32_t index;
    for (index = 0u; index < count; index++) {
        while (buffer[used] != '\0') used += 1u;
        used += 1u;
    }
    return used;
}

static bool guest_launch_test_script_safe(const char *arg) {
    const char *found = strstr(arg, "script=");
    while (found != NULL) {
        if (found[7] != 'n' || found[8] != 'o') return false;
        if (found[9] != '\0' && found[9] != ',') return false;
        found = strstr(found + 1, "script=");
    }
    return true;
}

static bool guest_launch_test_colon_port(const char *arg) {
    uint32_t index = 0u;
    while (arg[index] != '\0') {
        if (arg[index] == ':' && arg[index + 1u] >= '0' && arg[index + 1u] <= '9') return true;
        index += 1u;
    }
    return false;
}

static bool guest_launch_test_arg_forbidden(const char *arg) {
    if (strstr(arg, "tcp") != NULL) return true;
    if (strstr(arg, "0.0.0.0") != NULL) return true;
    if (strstr(arg, "hostfwd") != NULL) return true;
    if (strstr(arg, "port=") != NULL) return true;
    if (!guest_launch_test_script_safe(arg)) return true;
    return guest_launch_test_colon_port(arg);
}

static void t_guest_launch_full_list_matches_bytes(ctest_t *test) {
    static char buffer[4096];
    guest_launch_settings settings = guest_launch_test_valid();
    uint32_t count = 0u;
    uint32_t status = guest_launch_build(&settings, buffer, 4096u, &count);
    CHECK_EQ_U64(test, status, 0u);
    CHECK_EQ_U64(test, count, 26u);
    CHECK_EQ_U64(test, guest_launch_test_total_bytes(buffer, count), 501u);
    CHECK_EQ_MEM(test, buffer, 501u, guest_launch_test_expected, 501u);
}

static void t_guest_launch_socket_paths_follow_settings(ctest_t *test) {
    static char buffer[4096];
    guest_launch_settings settings = guest_launch_test_valid();
    const char *monitor_arg = NULL;
    const char *console_arg = NULL;
    uint32_t count = 0u;
    settings.monitor_socket_path = "/fixture/alt/monitor-two.sock";
    settings.console_socket_path = "/fixture/alt/console-two.sock";
    CHECK_EQ_U64(test, guest_launch_build(&settings, buffer, 4096u, &count), 0u);
    CHECK(test, guest_launch_test_argument(buffer, count, 17u, &monitor_arg));
    CHECK(test, guest_launch_test_argument(buffer, count, 19u, &console_arg));
    CHECK_EQ_STR(test, monitor_arg, "unix:/fixture/alt/monitor-two.sock,server=on,wait=off");
    CHECK_EQ_STR(test, console_arg, "unix:/fixture/alt/console-two.sock");
}

static void t_guest_launch_no_listener_or_script(ctest_t *test) {
    static char buffer[4096];
    guest_launch_settings settings = guest_launch_test_valid();
    uint32_t count = 0u;
    CHECK_EQ_U64(test, guest_launch_build(&settings, buffer, 4096u, &count), 0u);
    for (uint32_t index = 0u; index < count; index++) {
        const char *arg = "";
        CHECK(test, guest_launch_test_argument(buffer, count, index, &arg));
        CHECK(test, !guest_launch_test_arg_forbidden(arg));
    }
    CHECK(test, guest_launch_test_total_bytes(buffer, count) <= 65536u);
}

static void t_guest_launch_buffer_too_small_writes_nothing(ctest_t *test) {
    static char buffer[4096];
    guest_launch_settings settings = guest_launch_test_valid();
    uint32_t count = 9u;
    memset(buffer, 0x5a, 4096u);
    CHECK_EQ_U64(test, guest_launch_build(&settings, buffer, 500u, &count), 13u);
    CHECK_EQ_U64(test, count, 0u);
    CHECK_EQ_U64(test, (unsigned char)buffer[0], 0x5au);
    CHECK_EQ_U64(test, (unsigned char)buffer[4095], 0x5au);
}

static void t_guest_launch_exact_capacity_boundary(ctest_t *test) {
    static char buffer[4096];
    guest_launch_settings settings = guest_launch_test_valid();
    uint32_t count = 9u;
    CHECK_EQ_U64(test, guest_launch_build(&settings, buffer, 500u, &count), 13u);
    CHECK_EQ_U64(test, count, 0u);
    count = 9u;
    CHECK_EQ_U64(test, guest_launch_build(&settings, buffer, 501u, &count), 0u);
    CHECK_EQ_U64(test, count, 26u);
    CHECK_EQ_U64(test, guest_launch_test_total_bytes(buffer, count), 501u);
}

static void t_guest_launch_null_arguments_refused(ctest_t *test) {
    static char buffer[64];
    guest_launch_settings settings = guest_launch_test_valid();
    uint32_t count = 7u;
    CHECK_EQ_U64(test, guest_launch_build(NULL, buffer, 64u, &count), 1u);
    CHECK_EQ_U64(test, count, 0u);
    count = 7u;
    CHECK_EQ_U64(test, guest_launch_build(&settings, NULL, 64u, &count), 1u);
    CHECK_EQ_U64(test, count, 0u);
    CHECK_EQ_U64(test, guest_launch_build(&settings, buffer, 64u, NULL), 1u);
    count = 7u;
    CHECK_EQ_U64(test, guest_launch_build(&settings, buffer, 0u, &count), 13u);
    CHECK_EQ_U64(test, count, 0u);
}

CTEST_SUITE("guest_launch_build",
    {"guest_launch_full_list_matches_bytes", t_guest_launch_full_list_matches_bytes},
    {"guest_launch_socket_paths_follow_settings", t_guest_launch_socket_paths_follow_settings},
    {"guest_launch_no_listener_or_script", t_guest_launch_no_listener_or_script},
    {"guest_launch_buffer_too_small_writes_nothing", t_guest_launch_buffer_too_small_writes_nothing},
    {"guest_launch_exact_capacity_boundary", t_guest_launch_exact_capacity_boundary},
    {"guest_launch_null_arguments_refused", t_guest_launch_null_arguments_refused})
