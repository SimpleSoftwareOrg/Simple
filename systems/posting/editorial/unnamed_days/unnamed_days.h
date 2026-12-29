#ifndef SYSTEMS_POSTING_EDITORIAL_UNNAMED_DAYS_UNNAMED_DAYS_H
#define SYSTEMS_POSTING_EDITORIAL_UNNAMED_DAYS_UNNAMED_DAYS_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "systems/posting/editorial/posting_lines/posting_lines.h"
#include "systems/posting/editorial/week_watch/week_watch.h"

enum { UNNAMED_DAYS_BYTES = 384 };

typedef struct unnamed_days_ask {
    const week_watch_state *week;
    const uint8_t *event_ids;
    core_str_t text;
    int64_t start_utc;
    int64_t now_utc;
    const char *lead;
    uint32_t count;
    uint8_t reserved[4];
} unnamed_days_ask;

void unnamed_days_put(posting_view_buf *words, const unnamed_days_ask *ask);

#endif
