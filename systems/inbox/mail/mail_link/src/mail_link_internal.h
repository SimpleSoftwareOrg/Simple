#ifndef SYSTEMS_INBOX_MAIL_MAIL_LINK_SRC_MAIL_LINK_INTERNAL_H
#define SYSTEMS_INBOX_MAIL_MAIL_LINK_SRC_MAIL_LINK_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/view/args/args.h"
#include "systems/inbox/mail/inbox_view/inbox_view.h"
#include "systems/inbox/mail/mail_link/mail_link.h"
#include "systems/inbox/mail/messages/messages.h"

typedef struct mail_link_writer {
    char *bytes;
    uint32_t cap;
    uint32_t used;
    bool overflow;
    uint8_t reserved[7];
} mail_link_writer;

typedef struct mail_link_run {
    const call_request *call;
    const mail_messages_book *messages;
    const inbox_view_roles_book *roles;
    const inbox_view_access_book *access;
    const mail_link_audit_book *audit;
    args_reader *reader;
    mail_link_viewed *viewed;
    ev_out *out;
    inbox_view_caller caller;
    int64_t now_utc;
    mail_link_scratch *scratch;
} mail_link_run;

void mail_link_on_call_asked(const ev_view *view, const ev_head *head,
                             const call_request *event, ev_out *out);
void mail_link_audit_on_viewed(void *state, const ev_head *head, const mail_link_viewed *event);

__attribute__((warn_unused_result)) const mail_messages_book *mail_link_read_messages(const ev_view *view);
__attribute__((warn_unused_result)) const inbox_view_roles_book *mail_link_read_roles(const ev_view *view);
__attribute__((warn_unused_result)) const inbox_view_access_book *mail_link_read_access(const ev_view *view);
__attribute__((warn_unused_result)) const mail_link_audit_book *mail_link_read_audit(const ev_view *view);

__attribute__((warn_unused_result)) bool mail_link_emit_thread_linked(ev_out *out, const mail_thread_linked *event);
__attribute__((warn_unused_result)) bool mail_link_emit_thread_unlinked(ev_out *out, const mail_thread_unlinked *event);
__attribute__((warn_unused_result)) bool mail_link_emit_viewed(ev_out *out, const mail_link_viewed *event);
__attribute__((warn_unused_result)) unsigned char *mail_link_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes);

__attribute__((warn_unused_result)) bool mail_link_all_zero(const uint8_t *bytes, size_t count);
__attribute__((warn_unused_result)) bool mail_link_narrow_u32(uint64_t value, uint32_t *target);
__attribute__((warn_unused_result)) bool mail_link_parse_hex(core_str_t text, uint8_t *target, size_t byte_count);
__attribute__((warn_unused_result)) bool mail_link_read_hex_req(const mail_link_run *run, const char *name, uint8_t *target, size_t count);
__attribute__((warn_unused_result)) bool mail_link_read_u64_req(const mail_link_run *run, const char *name, uint64_t *target);
__attribute__((warn_unused_result)) bool mail_link_read_reason(const mail_link_run *run);
__attribute__((warn_unused_result)) bool mail_link_keys_ok(mail_link_run *run, const char *const *names, uint8_t count);

void mail_link_writer_init(mail_link_writer *writer, char *buf, uint32_t cap);
void mail_link_put_cstr(mail_link_writer *writer, const char *text);
void mail_link_put_u64(mail_link_writer *writer, uint64_t value);
void mail_link_put_hex(mail_link_writer *writer, const uint8_t *bytes, size_t count);
void mail_link_reply(const mail_link_run *run, const char *text, uint8_t is_error, uint8_t audit_outcome);

void mail_link_handle_link(mail_link_run *run);
void mail_link_handle_unlink(mail_link_run *run);

#endif
