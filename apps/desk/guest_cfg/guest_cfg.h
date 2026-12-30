#ifndef APPS_DESK_GUEST_CFG_GUEST_CFG_H
#define APPS_DESK_GUEST_CFG_GUEST_CFG_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "systems/desk/guest/guest_gate/guest_gate.h"

enum {
    GUEST_CFG_MEMORY = GUEST_LAUNCH_TEXT_COUNT,
    GUEST_CFG_CPU,
    GUEST_CFG_FIELD_COUNT
};

typedef struct guest_cfg {
    uint8_t has[GUEST_CFG_FIELD_COUNT];
    uint8_t reserved[2];
    uint32_t memory_mib;
    uint32_t cpu_count;
    char texts[GUEST_LAUNCH_TEXT_COUNT][GUEST_LAUNCH_PATH_BYTES_MAX + 1u];
} guest_cfg;

typedef struct guest_cfg_defaults {
    const char *monitor_socket;
    const char *shared_folder;
} guest_cfg_defaults;

typedef struct guest_cfg_problem {
    const char *key;
    const char *reason;
} guest_cfg_problem;

__attribute__((warn_unused_result)) bool guest_cfg_key_known(core_str_t key);
__attribute__((warn_unused_result)) const char *guest_cfg_take(guest_cfg *cfg, core_str_t key, core_str_t value);
__attribute__((warn_unused_result)) bool guest_cfg_resolve(const guest_cfg *cfg, const guest_cfg_defaults *defaults,
                                                           guest_launch_settings *out, guest_cfg_problem *problem);
void guest_cfg_explain(const guest_launch_settings *settings, uint32_t status, guest_cfg_problem *problem);

#endif
