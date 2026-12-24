#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/desk/guest/guest_launch/guest_launch.h"

static guest_launch_settings guest_launch_test_valid(void) {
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

static const char guest_launch_test_expected[] =
    "-name\0"
    "guest=kiosk-guest\0"
    "-machine\0"
    "q35,accel=kvm,i8042=off,dump-guest-core=off\0"
    "-cpu\0"
    "host\0"
    "-smp\0"
    "4\0"
    "-m\0"
    "3072\0"
    "-nodefaults\0"
    "-no-user-config\0"
    "-sandbox\0"
    "on,obsolete=deny,resourcecontrol=deny\0"
    "-kernel\0"
    "/fixture/image/vmlinuz\0"
    "-initrd\0"
    "/fixture/image/initrd.img\0"
    "-append\0"
    "console=ttyS0 quiet net.ifnames=0 panic=5\0"
    "-no-reboot\0"
    "-serial\0"
    "file:/fixture/run/console.log\0"
    "-drive\0"
    "file=/fixture/image/system.qcow2,format=qcow2,if=virtio,readonly=on\0"
    "-object\0"
    "secret,id=profile-key,file=/fixture/profile.key\0"
    "-drive\0"
    "file=/fixture/profile.qcow2,format=qcow2,if=virtio,encrypt.key-secret=profile-key,discard=unmap\0"
    "-device\0"
    "virtio-vga,edid=on,xres=1280,yres=800\0"
    "-device\0"
    "virtio-keyboard-pci\0"
    "-device\0"
    "virtio-tablet-pci\0"
    "-netdev\0"
    "user,id=net,restrict=on,ipv6=off,guestfwd=tcp:10.0.2.100:3128-cmd:socat -t 300 FD:0,,shut-down UNIX-CONNECT:/fixture/filter/socket/filter.sock\0"
    "-device\0"
    "virtio-net-pci,netdev=net\0"
    "-virtfs\0"
    "local,path=/fixture/run/config,mount_tag=config,security_model=none,readonly=on\0"
    "-virtfs\0"
    "local,path=/fixture/run/media,mount_tag=media,security_model=none,readonly=on\0"
    "-device\0"
    "virtio-serial-pci\0"
    "-chardev\0"
    "socket,id=read,path=/fixture/run/read.sock,server=on,wait=off\0"
    "-device\0"
    "virtserialport,chardev=read,name=desk.read\0"
    "-qmp\0"
    "unix:/fixture/run/qmp.sock,server=on,wait=off\0"
    "-qmp\0"
    "unix:/fixture/run/stop.sock,server=on,wait=off\0"
    "-vnc\0"
    "unix:/fixture/run/vnc.sock\0"
    "-trace\0"
    "enable=virtio_input_queue_full\0"
    "-pidfile\0"
    "/fixture/run/qemu.pid\0";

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

static bool guest_launch_test_has(const char *buffer, uint32_t count, const char *wanted) {
    for (uint32_t index = 0u; index < count; index++) {
        const char *arg = "";
        if (guest_launch_test_argument(buffer, count, index, &arg) && strcmp(arg, wanted) == 0) return true;
    }
    return false;
}

static void t_guest_launch_full_list_matches_bytes(ctest_t *test) {
    static char buffer[4096];
    guest_launch_settings settings = guest_launch_test_valid();
    uint32_t count = 0u;
    uint32_t status = guest_launch_build(&settings, buffer, 4096u, &count);
    CHECK_EQ_U64(test, status, 0u);
    CHECK_EQ_U64(test, count, 59u);
    CHECK_EQ_U64(test, guest_launch_test_total_bytes(buffer, count), 1386u);
    CHECK_EQ_MEM(test, buffer, 1386u, guest_launch_test_expected, 1386u);
}

static void t_guest_launch_paths_follow_settings(ctest_t *test) {
    static char buffer[4096];
    guest_launch_settings settings = guest_launch_test_valid();
    uint32_t count = 0u;
    settings.texts[GUEST_LAUNCH_MONITOR_SOCKET] = "/fixture/alt/monitor.sock";
    settings.texts[GUEST_LAUNCH_CONSOLE_SOCKET] = "/fixture/alt/console.sock";
    settings.texts[GUEST_LAUNCH_READER_SOCKET] = "/fixture/alt/reader.sock";
    settings.texts[GUEST_LAUNCH_RUN_FOLDER] = "/fixture/alt";
    CHECK_EQ_U64(test, guest_launch_build(&settings, buffer, 4096u, &count), 0u);
    CHECK(test, guest_launch_test_has(buffer, count, "unix:/fixture/alt/monitor.sock,server=on,wait=off"));
    CHECK(test, guest_launch_test_has(buffer, count, "unix:/fixture/alt/console.sock"));
    CHECK(test, guest_launch_test_has(buffer, count, "socket,id=read,path=/fixture/alt/reader.sock,server=on,wait=off"));
    CHECK(test, guest_launch_test_has(buffer, count, "unix:/fixture/alt/stop.sock,server=on,wait=off"));
    CHECK(test, guest_launch_test_has(buffer, count, "file:/fixture/alt/console.log"));
    CHECK(test, guest_launch_test_has(buffer, count, "/fixture/alt/qemu.pid"));
}

static void t_guest_launch_initrd_may_be_absent(ctest_t *test) {
    static char buffer[4096];
    guest_launch_settings settings = guest_launch_test_valid();
    uint32_t count = 0u;
    settings.texts[GUEST_LAUNCH_INITRD] = NULL;
    CHECK_EQ_U64(test, guest_launch_build(&settings, buffer, 4096u, &count), 0u);
    CHECK_EQ_U64(test, count, 57u);
    CHECK(test, !guest_launch_test_has(buffer, count, "-initrd"));
    CHECK(test, guest_launch_test_has(buffer, count, "-kernel"));
}

static void t_guest_launch_one_way_out(ctest_t *test) {
    static char buffer[4096];
    guest_launch_settings settings = guest_launch_test_valid();
    uint32_t count = 0u;
    uint32_t networks = 0u;
    CHECK_EQ_U64(test, guest_launch_build(&settings, buffer, 4096u, &count), 0u);
    for (uint32_t index = 0u; index < count; index++) {
        const char *arg = "";
        const char *forward;
        CHECK(test, guest_launch_test_argument(buffer, count, index, &arg));
        CHECK(test, strstr(arg, "hostfwd") == NULL && strstr(arg, "smb=") == NULL && strstr(arg, "tap") == NULL);
        forward = strstr(arg, "guestfwd=");
        if (forward == NULL) {
            CHECK(test, strstr(arg, "tcp") == NULL);
            continue;
        }
        networks++;
        CHECK(test, strncmp(arg, "user,id=net,restrict=on,ipv6=off,", 33u) == 0);
        CHECK(test, strstr(forward + 1, "guestfwd=") == NULL);
    }
    CHECK_EQ_U64(test, networks, 1u);
}

static void t_guest_launch_buffer_too_small_writes_nothing(ctest_t *test) {
    static char buffer[4096];
    guest_launch_settings settings = guest_launch_test_valid();
    uint32_t count = 9u;
    memset(buffer, 0x5a, 4096u);
    CHECK_EQ_U64(test, guest_launch_build(&settings, buffer, 1385u, &count), 13u);
    CHECK_EQ_U64(test, count, 0u);
    CHECK_EQ_U64(test, (unsigned char)buffer[0], 0x5au);
    CHECK_EQ_U64(test, (unsigned char)buffer[4095], 0x5au);
}

static void t_guest_launch_exact_capacity_boundary(ctest_t *test) {
    static char buffer[4096];
    guest_launch_settings settings = guest_launch_test_valid();
    uint32_t count = 9u;
    CHECK_EQ_U64(test, guest_launch_build(&settings, buffer, 1385u, &count), 13u);
    CHECK_EQ_U64(test, count, 0u);
    count = 9u;
    CHECK_EQ_U64(test, guest_launch_build(&settings, buffer, 1386u, &count), 0u);
    CHECK_EQ_U64(test, count, 59u);
    CHECK_EQ_U64(test, guest_launch_test_total_bytes(buffer, count), 1386u);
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
    {"guest_launch_paths_follow_settings", t_guest_launch_paths_follow_settings},
    {"guest_launch_initrd_may_be_absent", t_guest_launch_initrd_may_be_absent},
    {"guest_launch_one_way_out", t_guest_launch_one_way_out},
    {"guest_launch_buffer_too_small_writes_nothing", t_guest_launch_buffer_too_small_writes_nothing},
    {"guest_launch_exact_capacity_boundary", t_guest_launch_exact_capacity_boundary},
    {"guest_launch_null_arguments_refused", t_guest_launch_null_arguments_refused})
