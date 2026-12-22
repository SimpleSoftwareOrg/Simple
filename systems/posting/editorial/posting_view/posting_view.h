#ifndef SYSTEMS_POSTING_EDITORIAL_POSTING_VIEW_POSTING_VIEW_H
#define SYSTEMS_POSTING_EDITORIAL_POSTING_VIEW_POSTING_VIEW_H

#include <stdint.h>

#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/posting/editorial/posts/posts.h"
#include "systems/posting/editorial/posting_alerts/posting_alerts.h"
#include "systems/inbox/mail/catalog/mail_catalog.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/publications/publications.h"

enum {
    POSTING_VIEW_INLINE_MAX = 16,
    POSTING_VIEW_REPLY_MAX = 4096,
    POSTING_VIEW_SHOW_MAX = 24576,
    POSTING_VIEW_BLOB_ROWS_MAX = 512,
    POSTING_VIEW_LIST_CAP = IO_BLOB_PART_MAX,
    POSTING_VIEW_SHAPE_LINE = 1,
    POSTING_VIEW_KEY_TEXT = 1
};

typedef struct posting_view_state {
    mail_waiting_for_posting summary;
} posting_view_state;

typedef struct posting_view_order {
    int64_t post_rank[POSTS_CAP];
    int64_t pub_rank[PUBLICATIONS_CAP];
    int64_t alert_rank[POSTING_ALERTS_CAP];
} posting_view_order;

typedef struct posting_view_scratch {
    unsigned char list_buf[POSTING_VIEW_LIST_CAP];
    char reply_buf[POSTING_VIEW_REPLY_MAX];
    char show_buf[POSTING_VIEW_SHOW_MAX];
    publications_channel_view pub_views[POSTING_VIEW_INLINE_MAX];
    char row_buf[1024];
    uint8_t blob_hash[IO_HASH_BYTES];
    posting_view_order order;
    uint8_t approved_ids[POSTING_APPROVE_PERIOD_MAX][EDITORIAL_ID_BYTES];
    rules_state plan_room;
} posting_view_scratch;

_Static_assert(sizeof(posting_view_state) == 16, "posting_view_state is 16 bytes");
_Static_assert(POSTING_VIEW_LIST_CAP == 65480, "list blob fits one io.blob_part event");
_Static_assert(POSTING_VIEW_INLINE_MAX == 16, "inline row cap is 16");
_Static_assert(POSTING_VIEW_REPLY_MAX == 4096, "inline reply cap is 4096 bytes");
_Static_assert(POSTING_VIEW_SHOW_MAX == 24576, "show reply cap is 24576 bytes");

extern const ev_module posting_view_module;

const char *posting_view_reason_text(uint8_t reason);
const char *posting_view_post_state_name(uint8_t state);
const char *posting_view_pub_state_name(uint8_t state);
const char *posting_view_pub_action_name(uint8_t state, uint8_t reason);

#endif
