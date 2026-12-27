#ifndef SYSTEMS_POSTING_EDITORIAL_POSTING_WATCH_POSTING_WATCH_H
#define SYSTEMS_POSTING_EDITORIAL_POSTING_WATCH_POSTING_WATCH_H

#include <stdint.h>

#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/posting_facts/posting_facts.h"
#include "systems/posting/editorial/publications/publications.h"

enum {
    POSTING_WATCH_INLINE_MAX = 16,
    POSTING_WATCH_REPLY_MAX = 4096,
    POSTING_WATCH_BLOB_ROWS_MAX = 512,
    POSTING_WATCH_LIST_CAP = IO_BLOB_PART_MAX,
    POSTING_WATCH_PLANNED_REASONS = 15,
    POSTING_WATCH_PLANNED_GROUPS = EDITORIAL_CHANNELS_MAX * POSTING_WATCH_PLANNED_REASONS
};

typedef struct posting_watch_scratch {
    unsigned char list_buf[POSTING_WATCH_LIST_CAP];
    char reply_buf[POSTING_WATCH_REPLY_MAX];
    publications_channel_view pub_views[POSTING_WATCH_INLINE_MAX];
    uint8_t blob_hash[IO_HASH_BYTES];
    posting_view_order order;
    posting_approve_ask approve_ask;
    rules_state plan_room;
    int64_t planned_rank[POSTING_WATCH_PLANNED_GROUPS];
    uint16_t planned_count[POSTING_WATCH_PLANNED_GROUPS];
    uint16_t planned_leader[POSTING_WATCH_PLANNED_GROUPS];
    char planned_words[256];
} posting_watch_scratch;

_Static_assert(POSTING_WATCH_LIST_CAP == 65480, "list blob fits one io.blob_part event");
_Static_assert(POSTING_WATCH_INLINE_MAX == 16, "inline row cap is 16");
_Static_assert(POSTING_WATCH_REPLY_MAX == 4096, "inline reply cap is 4096 bytes");

extern const ev_module posting_watch_module;

#endif
