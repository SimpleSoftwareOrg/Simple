#ifndef SYSTEMS_INBOX_MAIL_INBOX_ASK_SRC_INBOX_ASK_INTERNAL_H
#define SYSTEMS_INBOX_MAIL_INBOX_ASK_SRC_INBOX_ASK_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/view/args/args.h"
#include "systems/inbox/mail/inbox_ask/inbox_ask.h"
#include "systems/inbox/mail/inbox_view/inbox_view.h"
#include "systems/inbox/mail/messages/messages.h"
#include "systems/inbox/mail/replies/replies.h"

typedef struct inbox_ask_run {
    const call_request *call;
    const mail_messages_book *messages;
    const mail_replies_book *replies;
    const inbox_view_roles_book *roles;
    const inbox_view_access_book *access;
    const inbox_view_audit_book *audit;
    args_reader *reader;
    mail_inbox_answered *answer;
    mail_inbox_viewed *viewed;
    ev_out *out;
    inbox_view_caller caller;
    int64_t now_utc;
} inbox_ask_run;

typedef struct inbox_ask_blob_ref {
    uint8_t hash[MAIL_HASH_BYTES];
    uint32_t bytes;
    uint32_t reserved;
} inbox_ask_blob_ref;

void inbox_ask_on_call_asked(const ev_view *view, const ev_head *head,
                             const call_request *event, ev_out *out);

__attribute__((warn_unused_result)) const mail_messages_book *inbox_ask_read_messages(const ev_view *view);
__attribute__((warn_unused_result)) const mail_replies_book *inbox_ask_read_replies(const ev_view *view);
__attribute__((warn_unused_result)) const inbox_view_roles_book *inbox_ask_read_roles(const ev_view *view);
__attribute__((warn_unused_result)) const inbox_view_access_book *inbox_ask_read_access(const ev_view *view);
__attribute__((warn_unused_result)) const inbox_view_audit_book *inbox_ask_read_audit(const ev_view *view);

__attribute__((warn_unused_result)) bool inbox_ask_emit_mark_seen(ev_out *out, const mail_mark_state *event);
__attribute__((warn_unused_result)) bool inbox_ask_emit_mark_dropped(ev_out *out, const mail_mark_state *event);
__attribute__((warn_unused_result)) bool inbox_ask_emit_reply_draft(ev_out *out, const mail_reply_draft *event);
__attribute__((warn_unused_result)) bool inbox_ask_emit_reply_rewrite(ev_out *out, const mail_reply_rewrite *event);
__attribute__((warn_unused_result)) bool inbox_ask_emit_reply_approve(ev_out *out, const mail_reply_approve *event);
__attribute__((warn_unused_result)) bool inbox_ask_emit_reply_withdraw(ev_out *out, const mail_reply_withdraw *event);
__attribute__((warn_unused_result)) bool inbox_ask_emit_reply_resolve_unknown(ev_out *out, const mail_reply_resolve_unknown *event);
__attribute__((warn_unused_result)) bool inbox_ask_emit_inbox_viewed(ev_out *out, const mail_inbox_viewed *event);
__attribute__((warn_unused_result)) bool inbox_ask_emit_inbox_answered(ev_out *out, const mail_inbox_answered *event);

typedef struct inbox_ask_hex_opt {
    uint8_t *bytes;
    size_t count;
    bool given;
    uint8_t reserved[7];
} inbox_ask_hex_opt;

__attribute__((warn_unused_result)) bool inbox_ask_all_zero(const uint8_t *bytes, size_t count);
__attribute__((warn_unused_result)) bool inbox_ask_narrow_u16(uint64_t value, uint16_t *result);
__attribute__((warn_unused_result)) bool inbox_ask_narrow_u32(uint64_t value, uint32_t *result);
__attribute__((warn_unused_result)) bool inbox_ask_parse_hex(core_str_t text, uint8_t *result, size_t byte_count);
__attribute__((warn_unused_result)) bool inbox_ask_read_hex_req(const inbox_ask_run *run, const char *name, uint8_t *result, size_t byte_count);
__attribute__((warn_unused_result)) bool inbox_ask_read_hex_opt(const inbox_ask_run *run, const char *name, inbox_ask_hex_opt *target);
__attribute__((warn_unused_result)) bool inbox_ask_read_blob(const inbox_ask_run *run, inbox_ask_blob_ref *target);
__attribute__((warn_unused_result)) bool inbox_ask_read_offset(const inbox_ask_run *run, uint32_t *result);
void inbox_ask_set_outcome(inbox_ask_run *run, uint8_t ans_outcome, uint8_t audit_outcome, uint8_t reason);
__attribute__((warn_unused_result)) bool inbox_ask_check_thread(inbox_ask_run *run, const uint8_t thread_id[MAIL_ID_BYTES]);
__attribute__((warn_unused_result)) bool inbox_ask_keys_ok(inbox_ask_run *run, const char *const *names, uint8_t count);

void inbox_ask_handle_waiting(inbox_ask_run *run);
void inbox_ask_handle_get(inbox_ask_run *run);
void inbox_ask_handle_mark(inbox_ask_run *run, bool dismiss);
void inbox_ask_handle_audit(inbox_ask_run *run);
void inbox_ask_handle_draft(inbox_ask_run *run, bool model);
void inbox_ask_handle_rewrite(inbox_ask_run *run);
void inbox_ask_handle_approve(inbox_ask_run *run);
void inbox_ask_handle_withdraw(inbox_ask_run *run);
void inbox_ask_handle_resolve(inbox_ask_run *run);

#endif
