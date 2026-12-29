#ifndef LIB_RT_EVHANDBACK_SRC_EVHANDBACK_INTERNAL_H
#define LIB_RT_EVHANDBACK_SRC_EVHANDBACK_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evhandback/evhandback.h"

_Static_assert(sizeof(ev_step_refused) == 32, "rt.step_refused payload is 32 bytes");
_Static_assert(offsetof(ev_step_refused, reason) == 16, "reason lies at byte 16");

typedef struct evhandback_scan_args {
    ports_kfs_t files;
    core_str_t name;
    unsigned char *buffer;
    uint32_t buffer_bytes;
    uint16_t max_reason;
    uint64_t *record_count;
} evhandback_scan_args;

__attribute__((warn_unused_result)) bool evhandback_same_name(core_str_t left, core_str_t right);
__attribute__((warn_unused_result)) bool evhandback_is_poison_mark(core_str_t base, core_str_t candidate);
__attribute__((warn_unused_result)) bool evhandback_valid_name(core_str_t name);
__attribute__((warn_unused_result)) evhandback_verdict evhandback_copy_file(const evhandback_config *config, evhandback_report *report);
__attribute__((warn_unused_result)) evhandback_verdict evhandback_scan_file(const evhandback_scan_args *args, evhandback_report *report);

#endif
