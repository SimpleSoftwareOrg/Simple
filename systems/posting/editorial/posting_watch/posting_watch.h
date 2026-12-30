#ifndef SYSTEMS_POSTING_EDITORIAL_POSTING_WATCH_POSTING_WATCH_H
#define SYSTEMS_POSTING_EDITORIAL_POSTING_WATCH_POSTING_WATCH_H

#include <stdint.h>

#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/posting_facts/posting_facts.h"
#include "systems/posting/editorial/posting_rights/posting_rights.h"
#include "systems/posting/editorial/posting_when/posting_when.h"
#include "systems/posting/editorial/publications/publications.h"

enum {
    POSTING_WATCH_INLINE_MAX = 16,
    POSTING_WATCH_REPLY_MAX = 4096,
    POSTING_WATCH_BLOB_ROWS_MAX = 512,
    POSTING_WATCH_LIST_CAP = IO_BLOB_PART_MAX,
    POSTING_WATCH_PLANNED_REASONS = 17,
    POSTING_WATCH_PLANNED_GROUPS = EDITORIAL_CHANNELS_MAX * POSTING_WATCH_PLANNED_REASONS,
    POSTING_WATCH_SOON_S = 7200,
    POSTING_WATCH_FIRST_NONE = 0,
    POSTING_WATCH_FIRST_POST = 1,
    POSTING_WATCH_FIRST_CHANNEL = 2
};

typedef struct posting_watch_planned {
    int64_t rank[POSTING_WATCH_PLANNED_GROUPS];
    uint16_t count[POSTING_WATCH_PLANNED_GROUPS];
    uint16_t leader[POSTING_WATCH_PLANNED_GROUPS];
    char words[256];
} posting_watch_planned;

typedef struct posting_watch_counts {
    uint16_t draft_count[EDITORIAL_CHANNELS_MAX + 1];
    uint16_t not_sent_count[EDITORIAL_CHANNELS_MAX + 1];
    uint16_t held_count[EDITORIAL_CHANNELS_MAX + 1];
    uint16_t reserved;
} posting_watch_counts;

typedef struct posting_watch_scratch {
    unsigned char list_buf[POSTING_WATCH_LIST_CAP];
    char reply_buf[POSTING_WATCH_REPLY_MAX];
    publications_channel_view pub_views[POSTING_WATCH_INLINE_MAX];
    uint8_t blob_hash[IO_HASH_BYTES];
    posting_view_order order;
    posting_approve_ask approve_ask;
    posting_content_approval approval;
    posting_parts parts;
    rules_state plan_room;
    posting_watch_planned planned;
    posting_watch_counts counts;
} posting_watch_scratch;

typedef struct posting_watch_needs_room {
    posting_view_order order;
    rules_state plan_room;
    posting_watch_planned planned;
    posting_watch_counts counts;
    int64_t draft_first_utc[EDITORIAL_CHANNELS_MAX + 1];
    uint8_t post_flags[POSTS_CAP];
} posting_watch_needs_room;

typedef struct posting_watch_needs_facts {
    const posting_view_facts *view;
    const posting_ask_access *access;
    posting_watch_needs_room *room;
} posting_watch_needs_facts;

typedef struct posting_watch_needs_out {
    uint32_t total;
    uint32_t soon;
    uint32_t missed;
    uint8_t first_kind;
    uint8_t first_channel;
    uint8_t first_is_soon;
    uint8_t reserved;
    int64_t first_utc;
    uint8_t first_post[EDITORIAL_ID_BYTES];
    uint32_t alert_steps;
    uint32_t post_steps;
    uint32_t pub_steps;
    uint32_t planned_steps;
} posting_watch_needs_out;

_Static_assert(POSTING_WATCH_LIST_CAP == 65480, "list blob fits one io.blob_part event");
_Static_assert(POSTING_WATCH_INLINE_MAX == 16, "inline row cap is 16");
_Static_assert(POSTING_WATCH_REPLY_MAX == 4096, "inline reply cap is 4096 bytes");
_Static_assert(sizeof(posting_watch_needs_out) == 56, "posting_watch_needs_out is 56 bytes");

extern const ev_module posting_watch_module;

void posting_watch_needs_you(const posting_watch_needs_facts *facts, uint32_t person,
                             posting_watch_needs_out *out);
void posting_watch_say_needs_you(const posting_watch_needs_out *out,
                                 const posting_when_moment *moment,
                                 posting_view_buf *text);

#endif
