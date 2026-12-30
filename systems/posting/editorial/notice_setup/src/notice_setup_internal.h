#ifndef SYSTEMS_POSTING_EDITORIAL_NOTICE_SETUP_SRC_NOTICE_SETUP_INTERNAL_H
#define SYSTEMS_POSTING_EDITORIAL_NOTICE_SETUP_SRC_NOTICE_SETUP_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/mod/call/catalog/call_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/view/args/args.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/notice_setup/notice_setup.h"
#include "systems/posting/editorial/notices/notices.h"
#include "systems/posting/editorial/posting_setup/posting_setup.h"
#include "systems/posting/editorial/staff_chat/staff_chat.h"

enum {
    NOTICE_SETUP_ARENA_BYTES = 8192,
    NOTICE_SETUP_TEXT_BYTES = 1024,
    NOTICE_SETUP_REPLY_BYTES = 3072,
    NOTICE_SETUP_END_BYTES = 768,
    NOTICE_SETUP_SWITCH_LIST_BYTES = 8192,
    NOTICE_SETUP_SETTING_KIND = 18,
    NOTICE_SETUP_REASON_OK = 0,
    NOTICE_SETUP_REASON_NOT_OWNER = 2,
    NOTICE_SETUP_REASON_BAD_ARGS = 3,
    NOTICE_SETUP_REASON_OUT_OF_RANGE = 5
};

typedef struct notice_setup_scratch {
    _Alignas(16) unsigned char arena[NOTICE_SETUP_ARENA_BYTES];
    notice_words_list list;
    notice_words_room room;
    posting_approve_ask approve_ask;
    char text[NOTICE_SETUP_TEXT_BYTES];
    char reply[NOTICE_SETUP_REPLY_BYTES];
    char switch_list[NOTICE_SETUP_SWITCH_LIST_BYTES];
    notices_state after;
} notice_setup_scratch;

typedef struct notice_setup_run {
    const call_request *call;
    ev_out *out;
    notice_setup_scratch *scratch;
    const posting_setup_state *owners;
    notices_facts facts;
    args_reader reader;
    core_arena_t arena;
    core_buf_t text;
    posting_view_buf reply;
} notice_setup_run;

typedef struct notice_setup_end {
    uint8_t outcome;
    uint8_t reason;
} notice_setup_end;

enum {
    NOTICE_SETUP_READ_ALERTS = 0,
    NOTICE_SETUP_READ_CONTENT = 1,
    NOTICE_SETUP_READ_POSTS = 2,
    NOTICE_SETUP_READ_PUBS = 3,
    NOTICE_SETUP_READ_DRAFTING = 4,
    NOTICE_SETUP_READ_RULES = 5,
    NOTICE_SETUP_READ_ACCESS = 6,
    NOTICE_SETUP_READ_NOTICES = 7,
    NOTICE_SETUP_READ_OWNERS = 8,
    NOTICE_SETUP_READ_FOLLOW = 9,
    NOTICE_SETUP_READ_MARKS = 10
};

__attribute__((warn_unused_result)) const posting_alerts_state *notice_setup_read_alerts(const ev_view *view);
__attribute__((warn_unused_result)) const posting_content_state *notice_setup_read_content(const ev_view *view);
__attribute__((warn_unused_result)) const posts_state *notice_setup_read_posts(const ev_view *view);
__attribute__((warn_unused_result)) const publications_book *notice_setup_read_pubs(const ev_view *view);
__attribute__((warn_unused_result)) const drafting_state *notice_setup_read_drafting(const ev_view *view);
__attribute__((warn_unused_result)) const rules_state *notice_setup_read_rules(const ev_view *view);
__attribute__((warn_unused_result)) const pub_follow_state *notice_setup_read_follow(const ev_view *view);
__attribute__((warn_unused_result)) const pub_marks_state *notice_setup_read_marks(const ev_view *view);
__attribute__((warn_unused_result)) const posting_ask_access *notice_setup_read_access(const ev_view *view);
__attribute__((warn_unused_result)) const notices_state *notice_setup_read_notices(const ev_view *view);
__attribute__((warn_unused_result)) const posting_setup_state *notice_setup_read_owners(const ev_view *view);
__attribute__((warn_unused_result)) bool notice_setup_emit_notices_set(ev_out *out, const editorial_notices_set *event);
void notice_setup_emit_setup_audited(ev_out *out, const editorial_setup_audited *event);
void notice_setup_emit_switch_agreed(ev_out *out, const editorial_switch_agreed *event);
__attribute__((warn_unused_result)) unsigned char *notice_setup_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes);

__attribute__((warn_unused_result)) bool notice_setup_times(notice_setup_run *run, editorial_notices_set *settings);
__attribute__((warn_unused_result)) const char *notice_setup_switch(notice_setup_run *run, const editorial_notices_set *before, editorial_notices_set *after);
void notice_setup_put_end(posting_view_buf *buf, const notices_facts *facts, const editorial_notices_set *settings);
void notice_setup_put_stop(posting_view_buf *buf, const notices_state *state, const editorial_notices_set *settings);
void notice_setup_put_first(posting_view_buf *buf, const notices_state *state, const editorial_notices_set *settings);
void notice_setup_show(notice_setup_run *run, const editorial_notices_set *settings);
void notice_setup_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event, ev_out *out);
void notice_setup_on_switch_asked(const ev_view *view, const ev_head *head, const channels_switch_asked *event, ev_out *out);
void notice_setup_send(ev_out *out, uint64_t conn, core_str_t text, uint8_t is_error);

#endif
