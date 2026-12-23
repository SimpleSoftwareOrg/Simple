#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "apps/desk/guest_cfg/guest_cfg.h"

static const char *const guest_cfg_fuzz_keys[] = {
    "guest_name", "guest_kernel_path", "guest_initrd_path", "guest_image_path", "guest_profile_path",
    "guest_profile_key_path", "guest_filter_socket_path", "guest_run_folder_path", "guest_shared_folder_path",
    "guest_reader_socket_path", "guest_monitor_socket_path", "guest_console_socket_path", "guest_memory_mib",
    "guest_cpu_count", "guest_tap_name", "guest_other",
};

enum { GUEST_CFG_FUZZ_KEYS = sizeof guest_cfg_fuzz_keys / sizeof guest_cfg_fuzz_keys[0] };

static void guest_cfg_fuzz_require(bool condition) {
    if (!condition) abort();
}

static void guest_cfg_fuzz_build(const guest_cfg *cfg) {
    static char buffer[GUEST_LAUNCH_ARGUMENT_BYTES_MAX];
    static const guest_cfg_defaults defaults = {"/fixture/run/qmp.sock", "/fixture/media"};
    guest_launch_settings launch;
    guest_cfg_problem problem = {NULL, NULL};
    uint32_t count = 0u;
    if (!guest_cfg_resolve(cfg, &defaults, &launch, &problem)) {
        guest_cfg_fuzz_require(problem.key != NULL && strcmp(problem.reason, "missing") == 0);
        return;
    }
    guest_cfg_fuzz_require(guest_gate_launch_arguments(&launch, buffer, sizeof buffer, &count) == GUEST_LAUNCH_OK);
}

static void guest_cfg_fuzz_line(guest_cfg *cfg, uint8_t pick, core_str_t value) {
    static guest_cfg before;
    core_str_t key = core_str_from_cstr(guest_cfg_fuzz_keys[pick % GUEST_CFG_FUZZ_KEYS]);
    before = *cfg;
    if (guest_cfg_take(cfg, key, value) != NULL) {
        guest_cfg_fuzz_require(memcmp(&before, cfg, sizeof before) == 0);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static guest_cfg cfg;
    size_t used = 0u;
    memset(&cfg, 0, sizeof cfg);
    while (size - used > 1u) {
        size_t length = data[used + 1u];
        uint8_t pick = data[used];
        used += 2u;
        if (length > size - used) length = size - used;
        guest_cfg_fuzz_line(&cfg, pick, (core_str_t){(const char *)data + used, length});
        used += length;
    }
    guest_cfg_fuzz_build(&cfg);
    return 0;
}
