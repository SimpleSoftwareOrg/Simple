#ifndef SYSTEMS_INBOX_MAIL_INBOX_VIEW_SRC_INBOX_VIEW_INTERNAL_H
#define SYSTEMS_INBOX_MAIL_INBOX_VIEW_SRC_INBOX_VIEW_INTERNAL_H

#include "systems/inbox/foreign/inbox_foreign.h"
#include "systems/inbox/mail/inbox_view/inbox_view.h"

typedef struct inbox_view_writer {
    unsigned char *bytes;
    uint32_t capacity;
    uint32_t used;
    bool overflow;
    uint8_t reserved[3];
} inbox_view_writer;

typedef struct inbox_view_ctx {
    const mail_messages_book *messages;
    const mail_replies_book *replies;
    const inbox_view_roles_book *roles;
    const inbox_view_access_book *access;
    const inbox_view_audit_book *audit;
    const mail_inbox_answered *answer;
    inbox_view_scratch *scratch;
    ev_out *out;
    int64_t now_utc;
    inbox_view_caller caller;
} inbox_view_ctx;

typedef struct inbox_view_wait_cursor {
    int64_t oldest_utc;
    uint8_t thread_id[MAIL_ID_BYTES];
    bool has_prev;
    uint8_t reserved[7];
} inbox_view_wait_cursor;

typedef struct inbox_view_wait_item {
    uint8_t thread_id[MAIL_ID_BYTES];
    int64_t oldest_utc;
    int64_t newest_utc;
    int64_t closes_utc;
    uint32_t count;
    uint8_t channel;
    uint8_t has_close;
    uint8_t approval;
    uint8_t reply_tag;
    uint8_t linked;
    uint8_t reserved[7];
} inbox_view_wait_item;

typedef struct inbox_view_msg_cursor {
    int64_t received_utc;
    uint8_t message_id[MAIL_ID_BYTES];
    bool has_prev;
    uint8_t reserved[7];
} inbox_view_msg_cursor;

typedef struct inbox_view_reply_cursor {
    int64_t created_utc;
    uint8_t reply_id[MAIL_ID_BYTES];
    bool has_prev;
    uint8_t reserved[7];
} inbox_view_reply_cursor;

typedef struct inbox_view_list_stats {
    uint32_t matching;
    uint32_t shown;
    uint32_t bytes;
    bool use_blob;
    uint8_t reserved[3];
} inbox_view_list_stats;

void inbox_view_roles_book_on_added(inbox_view_roles_book *state, const ev_head *head,
                                    const people_added *event, ev_bytes tail);
void inbox_view_roles_book_on_named(inbox_view_roles_book *state, const ev_head *head,
                                    const people_named *event, ev_bytes tail);
void inbox_view_roles_book_on_email_set(inbox_view_roles_book *state, const ev_head *head,
                                        const people_email_set *event, ev_bytes tail);
void inbox_view_roles_book_on_removed(inbox_view_roles_book *state, const ev_head *head,
                                      const people_removed *event);
void inbox_view_roles_book_on_owners_seeded(inbox_view_roles_book *state, const ev_head *head,
                                            const people_owners_seeded *event, ev_bytes tail);
void inbox_view_access_book_on_access_set(inbox_view_access_book *state, const ev_head *head,
                                          const mail_access_set *event);
void inbox_view_access_book_on_thread_erased(inbox_view_access_book *state, const ev_head *head,
                                             const mail_thread_erased *event);
void inbox_view_audit_book_on_viewed(inbox_view_audit_book *state, const ev_head *head,
                                     const mail_inbox_viewed *event);
void inbox_view_on_answered(const ev_view *view, const ev_head *head,
                            const mail_inbox_answered *event, ev_out *out);

__attribute__((warn_unused_result)) const mail_messages_book *inbox_view_read_messages(const ev_view *view);
__attribute__((warn_unused_result)) const mail_replies_book *inbox_view_read_replies(const ev_view *view);
__attribute__((warn_unused_result)) const inbox_view_roles_book *inbox_view_read_roles(const ev_view *view);
__attribute__((warn_unused_result)) const inbox_view_access_book *inbox_view_read_access(const ev_view *view);
__attribute__((warn_unused_result)) const inbox_view_audit_book *inbox_view_read_audit(const ev_view *view);

__attribute__((warn_unused_result)) unsigned char *inbox_view_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *inbox_view_emit_io_blob_part(ev_out *out, const io_blob_part *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool inbox_view_emit_io_blob_close(ev_out *out, const io_blob_close *event);

__attribute__((warn_unused_result)) bool inbox_view_all_zero(const uint8_t *bytes, size_t count);
__attribute__((warn_unused_result)) bool inbox_view_narrow_u16(uint64_t value, uint16_t *out);
__attribute__((warn_unused_result)) bool inbox_view_narrow_u32(uint64_t value, uint32_t *out);
void inbox_view_writer_init(inbox_view_writer *writer, unsigned char *bytes, uint32_t capacity);
void inbox_view_put_bytes(inbox_view_writer *writer, const void *data, size_t len);
void inbox_view_put_cstr(inbox_view_writer *writer, const char *text);
void inbox_view_put_u64(inbox_view_writer *writer, uint64_t value);
void inbox_view_put_i64(inbox_view_writer *writer, int64_t value);
void inbox_view_put_hex(inbox_view_writer *writer, const uint8_t *bytes, size_t count);
void inbox_view_reply_text(const inbox_view_ctx *ctx, const char *text, uint8_t is_error, uint16_t rows);
void inbox_view_reply_buf(const inbox_view_ctx *ctx, const unsigned char *bytes, uint32_t len, uint16_t rows);
void inbox_view_reply_blob(const inbox_view_ctx *ctx, uint32_t len, uint32_t shown, uint32_t matching);

void inbox_view_render_waiting(const inbox_view_ctx *ctx);
void inbox_view_render_get(const inbox_view_ctx *ctx);
void inbox_view_render_audit(const inbox_view_ctx *ctx);
void inbox_view_render_action(const inbox_view_ctx *ctx);
void inbox_view_render_reply_reason(const inbox_view_ctx *ctx, uint8_t reason, int64_t detail_utc);

#endif
