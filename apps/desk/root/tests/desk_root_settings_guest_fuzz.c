#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "apps/desk/ctl_cfg/desk_ctl_cfg.h"

static desk_ctl_parsed desk_root_settings_guest_fuzz_parsed;
static desk_ctl_parse_err desk_root_settings_guest_fuzz_error;
static bool desk_root_settings_guest_fuzz_seeded;

static const char *const desk_root_settings_guest_fuzz_seeds[] = {
    "guest_image_path /fixture/guest/disk.img\n"
    "guest_memory_mib 2048\n"
    "guest_cpu_count 2\n"
    "guest_monitor_socket_path /fixture/run/monitor.sock\n"
    "guest_console_socket_path /fixture/run/console.sock\n"
    "guest_tap_name tap-guest-1\n"
    "guest_shared_folder_path /fixture/media\n"
    "guest_name kiosk-guest\n",
    "guest_image_path relative/disk.img\n",
    "guest_memory_mib 512\n",
    "guest_cpu_count 9\n",
    "guest_monitor_socket_path /fixture/../monitor.sock\n",
    "guest_console_socket_path /fixture/bad,console.sock\n",
    "guest_tap_name Bad_Tap\n",
    "guest_shared_folder_path relative/media\n",
    "guest_name Bad_Guest\n",
    "guest_image_path /fixture/bad\tpath\n",
};

static void desk_root_settings_guest_fuzz_one(const char *text, size_t size) {
    core_str_t verifier = core_str_from_cstr("DESK_VERIFIER_KEY");
    (void)desk_ctl_parse_settings((core_str_t){text, size}, verifier,
                                  &desk_root_settings_guest_fuzz_parsed,
                                  &desk_root_settings_guest_fuzz_error);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t index;
    if (!desk_root_settings_guest_fuzz_seeded) {
        for (index = 0u; index < sizeof desk_root_settings_guest_fuzz_seeds / sizeof desk_root_settings_guest_fuzz_seeds[0];
             index++) {
            desk_root_settings_guest_fuzz_one(desk_root_settings_guest_fuzz_seeds[index],
                                              strlen(desk_root_settings_guest_fuzz_seeds[index]));
        }
        desk_root_settings_guest_fuzz_seeded = true;
    }
    desk_root_settings_guest_fuzz_one((const char *)data, size);
    return 0;
}
