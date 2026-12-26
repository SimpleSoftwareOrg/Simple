#ifndef TOOLS_EVENTCOPY_STATESUM_STATESUM_H
#define TOOLS_EVENTCOPY_STATESUM_STATESUM_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/ports/ports.h"
#include "lib/fmt/sha256/sha256.h"
#include "lib/rt/evhost/evhost.h"
#include "lib/rt/evreplay/evreplay.h"

enum { STATESUM_LINE_BYTES = 256 };

typedef struct statesum {
    evreplay replay;
    rawfile_guard guard;
    evreplay_report report;
    uint32_t states;
    uint32_t reserved;
    uint8_t digest[SHA256_BYTES];
} statesum;

bool statesum_run(statesum *sum, const evhost_config *host, ports_kfs_t files);
bool statesum_say(const statesum *sum, core_buf_t *line);

#endif
