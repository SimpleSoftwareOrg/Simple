#ifndef SYSTEMS_POSTING_EDITORIAL_APPROVAL_WATCH_APPROVAL_WATCH_H
#define SYSTEMS_POSTING_EDITORIAL_APPROVAL_WATCH_APPROVAL_WATCH_H

#include <stdbool.h>
#include <stdint.h>

#include "systems/posting/shared/posting_content/posting_content.h"

typedef struct approval_watch_finding {
    uint8_t post_id[EDITORIAL_ID_BYTES];
    uint32_t revision;
    uint8_t why;
    uint8_t stale_reason;
    uint8_t live_reason;
    uint8_t reserved;
} approval_watch_finding;

typedef struct approval_watch_walk {
    int64_t now_utc;
    uint32_t next;
    uint8_t reserved[4];
} approval_watch_walk;

bool approval_watch_has_approved(const posting_content_state *content, const uint8_t *event_id);
bool approval_watch_next(const posting_content_state *content, approval_watch_walk *walk, approval_watch_finding *out);

#endif
