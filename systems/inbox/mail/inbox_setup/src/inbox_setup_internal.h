#ifndef SYSTEMS_INBOX_MAIL_INBOX_SETUP_SRC_INBOX_SETUP_INTERNAL_H
#define SYSTEMS_INBOX_MAIL_INBOX_SETUP_SRC_INBOX_SETUP_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/view/args/args.h"
#include "systems/inbox/mail/inbox_setup/inbox_setup.h"
#include "systems/inbox/mail/inbox_view/inbox_view.h"
#include "systems/inbox/mail/messages/messages.h"
#include "systems/inbox/mail/replies/replies.h"

typedef struct inbox_setup_writer {
    char *bytes;
    uint32_t cap;
    uint32_t used;
    bool overflow;
    uint8_t reserved[7];
} inbox_setup_writer;

typedef struct inbox_setup_run {
    const call_request *call;
    const mail_messages_book *messages;
    const mail_replies_book *replies;
    const inbox_view_roles_book *roles;
    const inbox_view_access_book *access;
    const inbox_setup_audit_book *audit;
    args_reader *reader;
    mail_setup_viewed *viewed;
    ev_out *out;
    inbox_view_caller caller;
    int64_t now_utc;
    inbox_setup_scratch *scratch;
} inbox_setup_run;

typedef struct inbox_setup_hex_opt {
    uint8_t *bytes;
    size_t count;
    bool given;
    uint8_t reserved[7];
} inbox_setup_hex_opt;

void inbox_setup_on_call_asked(const ev_view *view, const ev_head *head,
                               const call_request *event, ev_out *out);
void inbox_setup_audit_on_viewed(void *state, const ev_head *head, const mail_setup_viewed *event);

__attribute__((warn_unused_result)) const mail_messages_book *inbox_setup_read_messages(const ev_view *view);
__attribute__((warn_unused_result)) const mail_replies_book *inbox_setup_read_replies(const ev_view *view);
__attribute__((warn_unused_result)) const inbox_view_roles_book *inbox_setup_read_roles(const ev_view *view);
__attribute__((warn_unused_result)) const inbox_view_access_book *inbox_setup_read_access(const ev_view *view);
__attribute__((warn_unused_result)) const inbox_setup_audit_book *inbox_setup_read_audit(const ev_view *view);

__attribute__((warn_unused_result)) bool inbox_setup_emit_access_set(ev_out *out, const mail_access_set *event);
__attribute__((warn_unused_result)) bool inbox_setup_emit_window_set(ev_out *out, const mail_answer_window_set *event);
__attribute__((warn_unused_result)) bool inbox_setup_emit_retention_set(ev_out *out, const mail_retention_set *event);
__attribute__((warn_unused_result)) bool inbox_setup_emit_thread_erased(ev_out *out, const mail_thread_erased *event);
__attribute__((warn_unused_result)) bool inbox_setup_emit_message_removed(ev_out *out, const mail_message_removed *event);
__attribute__((warn_unused_result)) bool inbox_setup_emit_viewed(ev_out *out, const mail_setup_viewed *event);
__attribute__((warn_unused_result)) unsigned char *inbox_setup_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes);

__attribute__((warn_unused_result)) bool inbox_setup_all_zero(const uint8_t *bytes, size_t count);
__attribute__((warn_unused_result)) bool inbox_setup_narrow_u16(uint64_t value, uint16_t *target);
__attribute__((warn_unused_result)) bool inbox_setup_narrow_u32(uint64_t value, uint32_t *target);
__attribute__((warn_unused_result)) bool inbox_setup_narrow_u8(uint64_t value, uint8_t *target);
__attribute__((warn_unused_result)) bool inbox_setup_parse_hex(core_str_t text, uint8_t *target, size_t byte_count);
__attribute__((warn_unused_result)) bool inbox_setup_read_hex_req(const inbox_setup_run *run, const char *name, uint8_t *target, size_t count);
__attribute__((warn_unused_result)) bool inbox_setup_read_hex_opt(const inbox_setup_run *run, const char *name, inbox_setup_hex_opt *target);
__attribute__((warn_unused_result)) bool inbox_setup_read_u64_req(const inbox_setup_run *run, const char *name, uint64_t *target);
__attribute__((warn_unused_result)) bool inbox_setup_read_u64_opt(const inbox_setup_run *run, const char *name, uint64_t *target, bool *given);
__attribute__((warn_unused_result)) bool inbox_setup_keys_ok(inbox_setup_run *run, const char *const *names, uint8_t count);

void inbox_setup_writer_init(inbox_setup_writer *writer, char *buf, uint32_t cap);
void inbox_setup_put_cstr(inbox_setup_writer *writer, const char *text);
void inbox_setup_put_u64(inbox_setup_writer *writer, uint64_t value);
void inbox_setup_put_hex(inbox_setup_writer *writer, const uint8_t *bytes, size_t count);
void inbox_setup_reply(const inbox_setup_run *run, const char *text, uint8_t is_error, uint8_t audit_outcome);

void inbox_setup_handle_settings(inbox_setup_run *run);
void inbox_setup_handle_grant(inbox_setup_run *run);
void inbox_setup_handle_revoke(inbox_setup_run *run);
void inbox_setup_handle_window_set(inbox_setup_run *run);
void inbox_setup_handle_retention_set(inbox_setup_run *run);
void inbox_setup_handle_erase_thread(inbox_setup_run *run);

#endif
