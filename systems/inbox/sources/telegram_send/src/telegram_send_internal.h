#ifndef SYSTEMS_INBOX_SOURCES_TELEGRAM_SEND_SRC_TELEGRAM_SEND_INTERNAL_H
#define SYSTEMS_INBOX_SOURCES_TELEGRAM_SEND_SRC_TELEGRAM_SEND_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/cred/cred.h"
#include "lib/fmt/jpull/jpull.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "systems/inbox/sources/telegram_send/telegram_send.h"

static const uint32_t TELEGRAM_SEND_NO_SLOT = 0xFFFFFFFFU;

enum {
    TELEGRAM_SEND_PATH_BYTES = 128,
    TELEGRAM_SEND_BODY_BYTES = 256,
    TELEGRAM_SEND_TAIL_BYTES = 512,
    TELEGRAM_SEND_PREIMAGE_BYTES = 64,
    TELEGRAM_SEND_JSON_DEPTH = 64,
    TELEGRAM_SEND_SAID_OK = 1,
    TELEGRAM_SEND_SAID_NOT_OK = 2,
    TELEGRAM_SEND_HTTP_OK = 200,
    TELEGRAM_SEND_HTTP_BAD_REQUEST = 400,
    TELEGRAM_SEND_HTTP_UNAUTHORIZED = 401,
    TELEGRAM_SEND_HTTP_FORBIDDEN = 403,
    TELEGRAM_SEND_HTTP_NOT_FOUND = 404,
    TELEGRAM_SEND_HTTP_NOT_ACCEPTABLE = 406,
    TELEGRAM_SEND_HTTP_TOO_LARGE = 413,
    TELEGRAM_SEND_HTTP_UNSUPPORTED = 415,
    TELEGRAM_SEND_HTTP_UNPROCESSABLE = 422,
    TELEGRAM_SEND_HTTP_TOO_MANY = 429
};

typedef struct telegram_send_req_work {
    core_buf_t path;
    core_buf_t body;
    cred_writer writer;
    char path_room[TELEGRAM_SEND_PATH_BYTES];
    char body_room[TELEGRAM_SEND_BODY_BYTES];
    unsigned char tail_room[TELEGRAM_SEND_TAIL_BYTES];
} telegram_send_req_work;

typedef struct telegram_send_json_doc {
    int64_t message_id;
    uint32_t error_code;
    uint32_t retry_after_s;
    uint8_t ok_state;
    uint8_t result_kind;
    uint8_t has_message_id;
    uint8_t has_error_code;
    uint8_t has_params;
    uint8_t has_retry_after;
    uint8_t malformed;
    uint8_t reserved;
} telegram_send_json_doc;

typedef struct telegram_send_parse_work {
    jpull_t pull;
    jpull_tok_t tok;
    telegram_send_json_doc doc;
    char scratch[TELEGRAM_SEND_JSON_SCRATCH];
} telegram_send_parse_work;

_Static_assert(sizeof(telegram_send_req_work) <= TELEGRAM_SEND_SCRATCH_BYTES, "req work fits scratch");
_Static_assert(sizeof(telegram_send_parse_work) <= TELEGRAM_SEND_SCRATCH_BYTES, "parse work fits scratch");

__attribute__((warn_unused_result)) bool telegram_send_all_zero(const uint8_t *bytes, size_t count);
__attribute__((warn_unused_result)) bool telegram_send_valid_wanted(const sources_send_wanted *event);
__attribute__((warn_unused_result)) bool telegram_send_go_arg_matches(const telegram_send_item *item, const outcall_go *event);
void telegram_send_bump(uint32_t *counter);
__attribute__((warn_unused_result)) uint32_t telegram_send_next_call(uint32_t current_call);
__attribute__((warn_unused_result)) uint32_t telegram_send_clamp_retry(uint32_t first, uint32_t second);
__attribute__((warn_unused_result)) uint32_t telegram_send_find_slot_reply(const telegram_send_book *book, const uint8_t reply_id[SOURCES_REPLY_ID_BYTES]);
__attribute__((warn_unused_result)) uint32_t telegram_send_find_slot_call(const telegram_send_book *book, uint32_t call);
__attribute__((warn_unused_result)) uint32_t telegram_send_find_slot_go(const telegram_send_book *book, uint64_t go_seq);
__attribute__((warn_unused_result)) uint32_t telegram_send_find_free_slot(const telegram_send_book *book);
__attribute__((warn_unused_result)) bool telegram_send_has_active(const telegram_send_book *book);
void telegram_send_recount(telegram_send_book *book);
__attribute__((warn_unused_result)) int64_t telegram_send_time_seconds(int64_t time_us);
__attribute__((warn_unused_result)) bool telegram_send_parse_json(telegram_send_parse_work *work, core_str_t body);

void telegram_send_on_send_wanted(const ev_view *view, const ev_head *head,
                                  const sources_send_wanted *event, ev_out *out);
void telegram_send_on_send_cancel(const ev_view *view, const ev_head *head,
                                  const sources_send_cancel *event, ev_out *out);
void telegram_send_on_clock_tick(const ev_view *view, const ev_head *head,
                                 const clock_tick *event, ev_out *out);
void telegram_send_on_outcall_go(const ev_view *view, const ev_head *head,
                                 const outcall_go *event, ev_out *out);
void telegram_send_on_answered_blobs(const ev_view *view, const ev_head *head,
                                     const outcall_answered_blobs *event, ev_out *out);
void telegram_send_on_outcall_done(const ev_view *view, const ev_head *head,
                                   const outcall_done *event, ev_out *out);
void telegram_send_on_started(const ev_view *view, const ev_head *head,
                              const ev_started *event, ev_out *out);

void telegram_send_book_on_send_wanted(void *state, const ev_head *head, const sources_send_wanted *event);
void telegram_send_book_on_send_cancel(void *state, const ev_head *head, const sources_send_cancel *event);
void telegram_send_book_on_send_ended(void *state, const ev_head *head, const sources_send_ended *event);
void telegram_send_book_on_outcall_want(void *state, const ev_head *head, const outcall_want *event);
void telegram_send_book_on_outcall_go(void *state, const ev_head *head, const outcall_go *event);
void telegram_send_book_on_outcall_done(void *state, const ev_head *head, const outcall_done *event);
void telegram_send_book_on_clock_tick(void *state, const ev_head *head, const clock_tick *event);
void telegram_send_book_on_clock_wake(void *state, const ev_head *head, const clock_wake *event);

__attribute__((warn_unused_result)) const telegram_send_book *telegram_send_read_book(const ev_view *view);
__attribute__((warn_unused_result)) bool telegram_send_emit_want(ev_out *out, const outcall_want *event);
void telegram_send_emit_result(ev_out *out, const outcall_result *event);
__attribute__((warn_unused_result)) unsigned char *telegram_send_emit_request_blobs(ev_out *out, const outcall_request_blobs *event,
                                                 uint32_t tail_bytes);
void telegram_send_emit_send_ended(ev_out *out, const sources_send_ended *event);
__attribute__((warn_unused_result)) bool telegram_send_emit_wake(ev_out *out, const clock_wake *event);

#endif
