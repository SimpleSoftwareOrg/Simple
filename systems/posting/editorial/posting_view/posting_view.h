#ifndef SYSTEMS_POSTING_EDITORIAL_POSTING_VIEW_POSTING_VIEW_H
#define SYSTEMS_POSTING_EDITORIAL_POSTING_VIEW_POSTING_VIEW_H

#include <stdint.h>

#include "lib/mod/io/catalog/io_catalog.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/posting/editorial/draft_form/draft_form.h"
#include "systems/posting/editorial/posting_ask/posting_ask.h"
#include "systems/posting/editorial/posts/posts.h"
#include "systems/posting/editorial/posting_alerts/posting_alerts.h"
#include "systems/posting/editorial/posting_facts/posting_facts.h"
#include "systems/posting/editorial/posting_words/posting_words.h"
#include "systems/posting/editorial/text_look/text_look.h"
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

typedef struct posting_view_scratch {
    unsigned char list_buf[POSTING_VIEW_LIST_CAP];
    char reply_buf[POSTING_VIEW_REPLY_MAX];
    char show_buf[POSTING_VIEW_SHOW_MAX];
    publications_channel_view pub_views[POSTING_VIEW_INLINE_MAX];
    uint8_t blob_hash[IO_HASH_BYTES];
    posting_view_order order;
    posting_approve_ask approve_ask;
    posting_order_key wait_chosen[40];
    posting_parts wait_parts;
    posting_route_address wait_picture;
    char wait_text[2048];
    char wait_channel[32];
    char wait_beginning[483];
    char wait_moment[64];
    char wait_lang[2];
    uint8_t wait_pad[6];
    char show_ticket[200];
    char show_pic_addr[4][256];
    char show_place_chan[16][32];
    uint8_t show_event_id[EDITORIAL_ID_BYTES];
    uint8_t approved_ids[POSTING_APPROVE_PERIOD_MAX][EDITORIAL_ID_BYTES];
    rules_state plan_room;
    posting_ask_scratch judge_room;
    draft_form_room fresh;
    text_look_out look_room;
} posting_view_scratch;

_Static_assert(POSTING_VIEW_LIST_CAP == 65480, "list blob fits one io.blob_part event");
_Static_assert(POSTING_VIEW_INLINE_MAX == 16, "inline row cap is 16");
_Static_assert(POSTING_VIEW_REPLY_MAX == 4096, "inline reply cap is 4096 bytes");
_Static_assert(POSTING_VIEW_SHOW_MAX == 24576, "show reply cap is 24576 bytes");

extern const ev_module posting_view_module;

__attribute__((warn_unused_result)) bool posting_view_show_sheet(const posting_view_facts *facts, posting_view_scratch *scratch,
                                                                 const uint8_t post_id[EDITORIAL_ID_BYTES], posting_view_buf *reply);

#endif
