#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/desk/guest/guest_launch/guest_launch.h"

static char guest_launch_fuzz_text[300];
static char guest_launch_fuzz_buffer[4096];

static guest_launch_settings guest_launch_fuzz_valid(void) {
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

static void guest_launch_fuzz_copy(const uint8_t *data, size_t size) {
    uint32_t length = size > 299u ? 299u : (uint32_t)size;
    if (length > 0u) memcpy(guest_launch_fuzz_text, data, length);
    guest_launch_fuzz_text[length] = '\0';
}

static void guest_launch_fuzz_apply(guest_launch_settings *settings, const uint8_t *data,
                                    size_t size) {
    if (size == 0u) return;
    settings->texts[data[0] % GUEST_LAUNCH_TEXT_COUNT] = guest_launch_fuzz_text;
    if (size > 1u) settings->memory_mib = 1024u + (uint32_t)data[1] * 64u;
    if (size > 2u) settings->cpu_count = (uint32_t)data[2];
}

static void guest_launch_fuzz_require(bool condition) {
    if (!condition) abort();
}

static void guest_launch_fuzz_check(uint32_t status, const char *buffer, uint32_t count) {
    if (status != 0u) {
        guest_launch_fuzz_require(count == 0u);
        guest_launch_fuzz_require((unsigned char)buffer[0] == 0x5au);
        guest_launch_fuzz_require((unsigned char)buffer[63] == 0x5au);
        return;
    }
    guest_launch_fuzz_require(count > 0u && count <= 256u);
    uint32_t used = 0u;
    for (uint32_t index = 0u; index < count; index++) {
        while (buffer[used] != '\0') used += 1u;
        used += 1u;
    }
    guest_launch_fuzz_require(used <= 65536u);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    guest_launch_settings settings = guest_launch_fuzz_valid();
    uint32_t count = 0u;
    guest_launch_fuzz_copy(data, size);
    guest_launch_fuzz_apply(&settings, data, size);
    memset(guest_launch_fuzz_buffer, 0x5a, 64u);
    uint32_t status = guest_launch_build(&settings, guest_launch_fuzz_buffer, 4096u, &count);
    guest_launch_fuzz_check(status, guest_launch_fuzz_buffer, count);
    return 0;
}
