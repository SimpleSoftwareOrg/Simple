#ifndef LIB_DRV_AGEBOX_SRC_AGEBOX_PARTS_H
#define LIB_DRV_AGEBOX_SRC_AGEBOX_PARTS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/drv/agebox/agebox.h"

typedef struct agebox_job {
    char *const *words;
    core_str_t input;
    agebox_room *output;
    uint64_t begun_ms;
    size_t given;
    bool started;
    bool input_closed;
    bool output_closed;
    bool noise_closed;
    bool ended;
    bool moved;
    pproc_exit_t exit;
} agebox_job;

__attribute__((warn_unused_result)) agebox_rc agebox_run(agebox *box, agebox_job *job);

#endif
