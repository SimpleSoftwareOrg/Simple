#ifndef SYSTEMS_POSTING_EDITORIAL_POSTING_COMPOSE_SRC_POSTING_COMPOSE_INTERNAL_H
#define SYSTEMS_POSTING_EDITORIAL_POSTING_COMPOSE_SRC_POSTING_COMPOSE_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/posting/editorial/alert_book/alert_book.h"
#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/view/args/args.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/drafting/drafting.h"
#include "systems/posting/editorial/editorial_rules/rules.h"
#include "systems/posting/editorial/posting_ask/posting_ask.h"
#include "systems/posting/editorial/posting_compose/posting_compose.h"
#include "systems/posting/editorial/named_nights/named_nights.h"
#include "systems/posting/editorial/posting_facts/posting_facts.h"
#include "systems/posting/editorial/posts/posts.h"
#include "systems/posting/editorial/publications/publications.h"
#include "systems/posting/editorial/text_signs/text_signs.h"
#include "systems/posting/editorial/week_text/week_text.h"
#include "systems/posting/shared/posting_approval/posting_button.h"
#include "systems/posting/shared/posting_content/posting_content.h"

enum {
    POSTING_COMPOSE_ARENA_BYTES = 98304,
    POSTING_COMPOSE_WORDS_BYTES = TEXT_SIGNS_CHANGED_BYTES + NAMED_NIGHTS_WORDS_BYTES,
    POSTING_COMPOSE_WEEK_HEAD_BYTES = 4096,
    POSTING_COMPOSE_HEX_BYTES = 32,
    POSTING_COMPOSE_NAME_BYTES = 6,
    POSTING_COMPOSE_LISTED = 16,
    POSTING_COMPOSE_WATCHED_DAYS = 7,
    POSTING_COMPOSE_WEEK_AHEAD_MAX = 366
};

typedef struct posting_compose_week_skip {
    post_local_date start;
    int64_t sort_utc;
    const char *reason;
    uint8_t slot;
    uint8_t has_title;
    uint8_t reserved[6];
} posting_compose_week_skip;

typedef struct posting_compose_week_room {
    week_text_event events[WEEK_TEXT_EVENTS_MAX];
    char links[WEEK_TEXT_EVENTS_MAX][POSTING_BUTTON_ADDRESS_MAX];
    posting_compose_week_skip skips[DRAFTING_EVENTS_CAP];
    char head[POSTING_COMPOSE_WEEK_HEAD_BYTES];
    week_text_ask ask;
    week_text_out out;
    uint32_t event_count;
    uint32_t skip_count;
    uint8_t has_any_link;
    uint8_t reserved[7];
} posting_compose_week_room;

typedef struct posting_compose_line {
    const uint8_t *post_id;
    const char *clause;
    core_str_t channel_name;
    char lang[EDITORIAL_LANG_BYTES];
    uint8_t channel;
    uint8_t reserved[5];
} posting_compose_line;

typedef struct posting_compose_shared {
    uint32_t count;
    uint32_t reserved;
    posting_compose_line lines[POSTING_COMPOSE_LISTED];
} posting_compose_shared;

typedef struct posting_compose_scratch {
    _Alignas(16) unsigned char arena[POSTING_COMPOSE_ARENA_BYTES];
    char words[POSTING_COMPOSE_WORDS_BYTES];
    posts_draft_req draft_req;
    editorial_post_drafted draft_fact;
    editorial_draft_wanted wanted;
    editorial_rejected rejected;
    rules_text_answer text_answer;
    posting_content_channel channel;
    posting_pictures_image picture;
    editorial_post_images_set picture_set;
    posting_compose_shared shared;
    text_signs_found signs;
    posting_approve_ask approve_ask;
    posting_compose_week_room week;
    named_nights names;
    char text[EDITORIAL_TEXT_MAX];
} posting_compose_scratch;

typedef struct posting_compose_run {
    const call_request *call;
    ev_out *out;
    posting_compose_scratch *scratch;
    const posting_ask_access *access;
    const posts_state *posts;
    const rules_state *rules;
    const posting_content_state *content;
    const publications_book *publications;
    const drafting_state *drafting;
    const posting_alerts_state *alerts;
    const pub_follow_state *follow;
    const pub_marks_state *marks;
    int64_t now_utc;
} posting_compose_run;

typedef struct posting_compose_input {
    core_str_t key;
    core_str_t text;
    core_str_t image;
    int64_t start_utc;
    uint8_t channel;
    uint8_t brand;
    char lang[EDITORIAL_LANG_BYTES];
    uint8_t reserved[4];
    uint8_t post_id[EDITORIAL_ID_BYTES];
    int32_t week_day;
    bool replacing;
    bool pictured;
    bool proposing;
    bool links;
    bool with_picture;
    uint8_t reserved_week[3];
    named_nights *names;
} posting_compose_input;

typedef struct posting_compose_answer {
    core_str_t words;
    core_str_t picture;
    core_str_t next;
    core_str_t stored;
    core_str_t week_text;
    core_str_t asks;
    const posting_compose_shared *shared;
    const uint8_t *post_id;
    uint64_t units;
    uint64_t limit;
    uint64_t bare_limit;
    uint8_t audit_outcome;
    uint8_t reason;
    bool pictured;
    bool created;
    uint8_t reserved[4];
    int64_t watch_start_utc;
    bool watch_full;
    uint8_t named;
    uint8_t reserved_named[6];
    const rules_zone_set *zone;
} posting_compose_answer;

__attribute__((warn_unused_result)) const posting_ask_access *posting_compose_read_access(const ev_view *view);
__attribute__((warn_unused_result)) const posts_state *posting_compose_read_posts(const ev_view *view);
__attribute__((warn_unused_result)) const posting_alerts_state *posting_compose_read_alerts(const ev_view *view);
__attribute__((warn_unused_result)) const rules_state *posting_compose_read_rules(const ev_view *view);
__attribute__((warn_unused_result)) const posting_content_state *posting_compose_read_content(const ev_view *view);
__attribute__((warn_unused_result)) const publications_book *posting_compose_read_publications(const ev_view *view);
__attribute__((warn_unused_result)) const drafting_state *posting_compose_read_drafting(const ev_view *view);
__attribute__((warn_unused_result)) const pub_follow_state *posting_compose_read_follow(const ev_view *view);
__attribute__((warn_unused_result)) const pub_marks_state *posting_compose_read_marks(const ev_view *view);
__attribute__((warn_unused_result)) uint8_t posting_compose_approve_verdict(const posting_compose_run *run, const posts_entry *entry);
__attribute__((warn_unused_result)) unsigned char *posting_compose_emit_images(ev_out *out, const editorial_post_images_set *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool posting_compose_emit_names(ev_out *out, const editorial_post_names_set *event);
__attribute__((warn_unused_result)) unsigned char *posting_compose_emit_draft_wanted(ev_out *out, const editorial_draft_wanted *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool posting_compose_emit_audited(ev_out *out, const editorial_posting_audited *event);
__attribute__((warn_unused_result)) unsigned char *posting_compose_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes);

__attribute__((warn_unused_result)) bool posting_compose_caller_may(const posting_compose_run *run);
__attribute__((warn_unused_result)) bool posting_compose_picture_allowed(const posting_compose_run *run, core_str_t address, uint8_t channel,
                                                                         const uint8_t *named_post);
__attribute__((warn_unused_result)) bool posting_compose_picture_ready(const posting_compose_run *run, const uint8_t event_id[EDITORIAL_ID_BYTES],
                                                                       core_str_t address);
__attribute__((warn_unused_result)) bool posting_compose_store_picture(const posting_compose_run *run);
__attribute__((warn_unused_result)) const posts_entry *posting_compose_next_sharer(const posting_compose_run *run, const uint8_t event_id[EDITORIAL_ID_BYTES],
                                                                                   size_t *cursor);
__attribute__((warn_unused_result)) bool posting_compose_key_keeps_picture(const posting_compose_run *run, const uint8_t event_id[EDITORIAL_ID_BYTES],
                                                                           core_str_t address);
__attribute__((warn_unused_result)) uint32_t posting_compose_list_sharers(const posting_compose_run *run, const uint8_t event_id[EDITORIAL_ID_BYTES]);
void posting_compose_replace(const posting_compose_run *run, const posting_compose_input *input);
__attribute__((warn_unused_result)) bool posting_compose_channel_takes_drafts(const posting_compose_run *run, uint8_t channel);
void posting_compose_put_rule_refusal(posting_view_buf *words, core_str_t text, const rules_text_answer *answer);
void posting_compose_week_propose(const posting_compose_run *run, const posting_compose_input *input);
__attribute__((warn_unused_result)) bool posting_compose_parse(const posting_compose_run *run, core_str_t tail, posting_compose_input *input);
void posting_compose_answer_call(const posting_compose_run *run, const posting_compose_answer *answer);
void posting_compose_refuse(const posting_compose_run *run, uint8_t audit_outcome, uint8_t reason, const char *words);
void posting_compose_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out);

#endif
