#ifndef SYSTEMS_INBOX_SOURCES_REVIEWS_SEND_SRC_REVIEWS_SEND_INTERNAL_H
#define SYSTEMS_INBOX_SOURCES_REVIEWS_SEND_SRC_REVIEWS_SEND_INTERNAL_H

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
#include "systems/inbox/sources/reviews_in/reviews_in.h"
#include "systems/inbox/sources/reviews_send/reviews_send.h"
#include "systems/inbox/sources/reviews_shared/reviews_shared_token.h"

static const uint32_t REVIEWS_SEND_NO_SLOT = 0xFFFFFFFFU;

enum {
    REVIEWS_SEND_PATH_BYTES = 256,
    REVIEWS_SEND_AUTH_BYTES = 128,
    REVIEWS_SEND_BODY_BYTES = 256,
    REVIEWS_SEND_TAIL_BYTES = 768,
    REVIEWS_SEND_JSON_DEPTH = 64,
    REVIEWS_SEND_HTTP_OK = 200,
    REVIEWS_SEND_HTTP_BAD_REQUEST = 400,
    REVIEWS_SEND_HTTP_UNAUTHORIZED = 401,
    REVIEWS_SEND_HTTP_FORBIDDEN = 403,
    REVIEWS_SEND_HTTP_NOT_FOUND = 404,
    REVIEWS_SEND_HTTP_NOT_ACCEPTABLE = 406,
    REVIEWS_SEND_HTTP_TOO_LARGE = 413,
    REVIEWS_SEND_HTTP_UNSUPPORTED = 415,
    REVIEWS_SEND_HTTP_UNPROCESSABLE = 422,
    REVIEWS_SEND_HTTP_TOO_MANY = 429
};

typedef struct reviews_send_req_work {
    core_buf_t path;
    core_buf_t auth;
    core_buf_t body;
    cred_writer writer;
    char path_room[REVIEWS_SEND_PATH_BYTES];
    char auth_room[REVIEWS_SEND_AUTH_BYTES];
    char body_room[REVIEWS_SEND_BODY_BYTES];
    unsigned char tail_room[REVIEWS_SEND_TAIL_BYTES];
    reviews_shared_token token;
} reviews_send_req_work;

typedef struct reviews_send_parsed {
    reviews_send_done_arg done_arg;
    uint32_t retry_s;
    uint8_t outcome;
    uint8_t reserved[3];
} reviews_send_parsed;

typedef struct reviews_send_json_doc {
    uint32_t error_code;
    uint8_t comment_state;
    uint8_t has_error;
    uint8_t has_error_code;
    uint8_t malformed;
    uint8_t saw_root;
    uint8_t reserved[3];
} reviews_send_json_doc;

typedef struct reviews_send_parse_work {
    jpull_t pull;
    jpull_tok_t tok;
    reviews_send_json_doc doc;
    uint8_t far_hash[SOURCES_HASH_BYTES];
    char scratch[REVIEWS_SEND_JSON_SCRATCH];
} reviews_send_parse_work;

_Static_assert(sizeof(reviews_send_req_work) <= REVIEWS_SEND_SCRATCH_BYTES, "req work fits scratch");
_Static_assert(sizeof(reviews_send_parse_work) <= REVIEWS_SEND_SCRATCH_BYTES, "parse work fits scratch");

__attribute__((warn_unused_result)) bool reviews_send_all_zero(const uint8_t *bytes, size_t count);
void reviews_send_bump(uint32_t *counter);
__attribute__((warn_unused_result)) uint32_t reviews_send_next_call(uint32_t current_call);
__attribute__((warn_unused_result)) uint32_t reviews_send_clamp_retry(uint32_t first, uint32_t second);
__attribute__((warn_unused_result)) bool reviews_send_valid_wanted(const sources_send_wanted *event);
__attribute__((warn_unused_result)) bool reviews_send_go_matches(const reviews_send_item *item, const outcall_go *event);
__attribute__((warn_unused_result)) bool reviews_send_should_retry(const reviews_send_item *item, const outcall_done *event);
__attribute__((warn_unused_result)) bool reviews_send_operation_ok(uint16_t operation);
__attribute__((warn_unused_result)) uint32_t reviews_send_find_slot_reply(const reviews_send_book *book, const uint8_t reply_id[16]);
__attribute__((warn_unused_result)) uint32_t reviews_send_find_slot_call(const reviews_send_book *book, uint32_t call);
__attribute__((warn_unused_result)) uint32_t reviews_send_find_slot_go(const reviews_send_book *book, uint64_t go_seq);
__attribute__((warn_unused_result)) uint32_t reviews_send_find_free_slot(const reviews_send_book *book);
__attribute__((warn_unused_result)) bool reviews_send_has_active(const reviews_send_book *book);
void reviews_send_recount(reviews_send_book *book);
__attribute__((warn_unused_result)) bool reviews_send_emit_call(ev_out *out, uint32_t last_call, const reviews_send_item *item, uint16_t operation);
void reviews_send_emit_token_request(const ev_head *head, const outcall_go *event, reviews_shared_token *token,
                                     ev_out *out);
__attribute__((warn_unused_result)) int64_t reviews_send_time_seconds(int64_t time_us);
__attribute__((warn_unused_result)) bool reviews_send_parse_json(reviews_send_parse_work *work, core_str_t body);

void reviews_send_on_send_wanted(const ev_view *view, const ev_head *head,
                                 const sources_send_wanted *event, ev_out *out);
void reviews_send_on_send_cancel(const ev_view *view, const ev_head *head,
                                 const sources_send_cancel *event, ev_out *out);
void reviews_send_on_clock_tick(const ev_view *view, const ev_head *head,
                                const clock_tick *event, ev_out *out);
void reviews_send_on_outcall_go(const ev_view *view, const ev_head *head,
                                const outcall_go *event, ev_out *out);
void reviews_send_on_answered_blobs(const ev_view *view, const ev_head *head,
                                    const outcall_answered_blobs *event, ev_out *out);
void reviews_send_on_token_answered(const ev_view *view, const ev_head *head,
                                    const outcall_answered *event, ev_out *out);
void reviews_send_on_outcall_done(const ev_view *view, const ev_head *head,
                                  const outcall_done *event, ev_out *out);
void reviews_send_on_started(const ev_view *view, const ev_head *head,
                             const ev_started *event, ev_out *out);

void reviews_send_book_on_send_wanted(void *state, const ev_head *head, const sources_send_wanted *event);
void reviews_send_book_on_send_cancel(void *state, const ev_head *head, const sources_send_cancel *event);
void reviews_send_book_on_send_ended(void *state, const ev_head *head, const sources_send_ended *event);
void reviews_send_book_on_outcall_want(void *state, const ev_head *head, const outcall_want *event);
void reviews_send_book_on_outcall_go(void *state, const ev_head *head, const outcall_go *event);
void reviews_send_book_on_outcall_done(void *state, const ev_head *head, const outcall_done *event);
void reviews_send_book_on_clock_tick(void *state, const ev_head *head, const clock_tick *event);
void reviews_send_book_on_clock_wake(void *state, const ev_head *head, const clock_wake *event);

__attribute__((warn_unused_result)) const reviews_send_book *reviews_send_read_book(const ev_view *view);
__attribute__((warn_unused_result)) const reviews_in_poll *reviews_send_read_reader(const ev_view *view);
__attribute__((warn_unused_result)) bool reviews_send_emit_want(ev_out *out, const outcall_want *event);
__attribute__((warn_unused_result)) bool reviews_send_emit_result(ev_out *out, const outcall_result *event);
__attribute__((warn_unused_result)) unsigned char *reviews_send_emit_request(ev_out *out, const outcall_request *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *reviews_send_emit_request_blobs(ev_out *out, const outcall_request_blobs *event,
                                                uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool reviews_send_emit_send_ended(ev_out *out, const sources_send_ended *event);
__attribute__((warn_unused_result)) bool reviews_send_emit_wake(ev_out *out, const clock_wake *event);

#endif
