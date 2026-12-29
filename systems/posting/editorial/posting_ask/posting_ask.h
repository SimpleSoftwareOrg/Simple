#ifndef SYSTEMS_POSTING_EDITORIAL_POSTING_ASK_POSTING_ASK_H
#define SYSTEMS_POSTING_EDITORIAL_POSTING_ASK_POSTING_ASK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/posting/editorial/alert_book/alert_book.h"
#include "systems/posting/editorial/approval_words/approval_words.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/drafting/drafting.h"
#include "systems/posting/editorial/editorial_rules/rules.h"
#include "systems/posting/editorial/named_nights/named_nights.h"
#include "systems/posting/editorial/posting_request/posting_request.h"
#include "systems/posting/editorial/posting_rights/posting_rights.h"
#include "systems/posting/editorial/posting_when/posting_when.h"
#include "systems/posting/editorial/posts/posts.h"
#include "systems/posting/editorial/pub_follow/pub_follow.h"
#include "systems/posting/editorial/pub_marks/pub_marks.h"
#include "systems/posting/editorial/publications/publications.h"
#include "systems/posting/editorial/schedule/schedule.h"
#include "systems/posting/editorial/sent_words/sent_words.h"
#include "systems/posting/editorial/text_signs/text_signs.h"
#include "systems/posting/editorial/week_batch/week_batch.h"
#include "systems/posting/shared/posting_content/posting_content.h"
#include "systems/posting/shared/posting_desk_json/posting_desk_json.h"

enum {
    POSTING_ASK_ARENA_BYTES = 98304,
    POSTING_ASK_TEXT_BYTES = 4096
};

typedef struct posting_ask_facts {
    const posting_ask_access *access;
    const posts_state *posts;
    const publications_book *pubs;
    const drafting_state *drafting;
    const rules_state *rules;
    const posting_content_state *content;
    const schedule_state *schedule;
    const week_batch_state *week_batch;
    const pub_follow_state *follow;
    const pub_marks_state *marks;
    const posting_alerts_state *alerts;
} posting_ask_facts;

typedef struct posting_ask_state {
    posting_ask_access access;
} posting_ask_state;

typedef struct posting_ask_outlook {
    approval_words_post post;
    week_batch_outlook leaves;
    posting_when_moment due;
    uint8_t week_sum[EDITORIAL_HASH_BYTES];
} posting_ask_outlook;

typedef struct posting_ask_refuse_room {
    posting_content_approval approval;
    editorial_rejected rejected;
    editorial_approve_wanted wanted;
    rules_text_answer text_answer;
    char desk_work[POSTING_DESK_JSON_TEXT_MAX];
    posting_desk_json_ticket desk_tickets[POSTING_DESK_JSON_TICKETS_MAX];
    posting_desk_json_result desk_result;
} posting_ask_refuse_room;

typedef struct posting_ask_scratch {
    _Alignas(16) unsigned char arena[POSTING_ASK_ARENA_BYTES];
    char text[POSTING_ASK_TEXT_BYTES];
    posts_draft_req draft_req;
    editorial_post_drafted draft_fact;
    posting_request_pair pairs[POSTING_APPROVE_PERIOD_MAX];
    unsigned char edit_buf[EDITORIAL_DRAFT_WANTED_BYTES + EDITORIAL_TEXT_MAX];
    text_signs_found signs;
    editorial_posting_edit_blob edit_event;
    named_nights names;
    char answer_tail[EDITORIAL_POSTING_TAIL_MAX];
    posting_ask_refuse_room gate;
    sent_words_event event;
    char note_buf[EDITORIAL_NOTE_MAX];
    rules_state when_room;
    posting_when_answer when_answer;
    posting_when_promise when_promise;
    posting_ask_outlook after;
    week_batch_turn turns[POSTING_APPROVE_PERIOD_MAX];
    uint8_t turn_ids[POSTING_APPROVE_PERIOD_MAX][EDITORIAL_ID_BYTES];
    uint8_t reasons[POSTING_APPROVE_PERIOD_MAX];
} posting_ask_scratch;

_Static_assert(sizeof(posting_ask_state) == POSTING_ASK_ACCESS_BYTES, "posting_ask_state is 3616 bytes");

extern const ev_module posting_ask_module;

__attribute__((warn_unused_result)) const posting_ask_outlook *posting_ask_after_approve(const posting_ask_facts *facts, posting_ask_scratch *scratch,
                                                                                         const posts_entry *entry, int64_t now_us);
__attribute__((warn_unused_result)) bool posting_ask_refuses(const posting_ask_facts *facts, posting_ask_refuse_room *room, const posts_entry *entry);

#endif
