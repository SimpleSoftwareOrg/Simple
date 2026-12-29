#ifndef SYSTEMS_INBOX_SOURCES_HOOKS_SEND_SRC_HOOKS_SEND_INTERNAL_H
#define SYSTEMS_INBOX_SOURCES_HOOKS_SEND_SRC_HOOKS_SEND_INTERNAL_H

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
#include "systems/inbox/sources/hooks_send/hooks_send.h"

static const uint32_t HOOKS_SEND_NO_SLOT = 0xFFFFFFFFU;

enum {
    HOOKS_SEND_PATH_BYTES = 256,
    HOOKS_SEND_AUTH_BYTES = 128,
    HOOKS_SEND_BODY_BYTES = 256,
    HOOKS_SEND_TAIL_BYTES = 768,
    HOOKS_SEND_JSON_DEPTH = 64,
    HOOKS_SEND_HTTP_OK = 200,
    HOOKS_SEND_HTTP_BAD_REQUEST = 400,
    HOOKS_SEND_HTTP_UNAUTHORIZED = 401,
    HOOKS_SEND_HTTP_FORBIDDEN = 403,
    HOOKS_SEND_HTTP_NOT_FOUND = 404,
    HOOKS_SEND_HTTP_NOT_ACCEPTABLE = 406,
    HOOKS_SEND_HTTP_TOO_LARGE = 413,
    HOOKS_SEND_HTTP_UNSUPPORTED = 415,
    HOOKS_SEND_HTTP_UNPROCESSABLE = 422,
    HOOKS_SEND_HTTP_TOO_MANY = 429,
    HOOKS_SEND_ERROR_CODE_MAX = 999999U,
    HOOKS_SEND_ERR_TOKEN = 190,
    HOOKS_SEND_ERR_PERMISSION = 10,
    HOOKS_SEND_ERR_PERM_FIRST = 200,
    HOOKS_SEND_ERR_PERM_LAST = 299,
    HOOKS_SEND_ERR_PARAM = 100,
    HOOKS_SEND_ERR_POLICY = 368,
    HOOKS_SEND_ERR_RATE_APP = 4,
    HOOKS_SEND_ERR_RATE_USER = 17,
    HOOKS_SEND_ERR_RATE_PAGE = 32,
    HOOKS_SEND_ERR_RATE_CUSTOM = 613
};

typedef struct hooks_send_req_work {
    core_buf_t path;
    core_buf_t auth;
    core_buf_t body;
    cred_writer writer;
    char path_room[HOOKS_SEND_PATH_BYTES];
    char auth_room[HOOKS_SEND_AUTH_BYTES];
    char body_room[HOOKS_SEND_BODY_BYTES];
    unsigned char tail_room[HOOKS_SEND_TAIL_BYTES];
} hooks_send_req_work;

typedef struct hooks_send_json_doc {
    uint32_t error_code;
    uint32_t id_len;
    uint32_t message_id_len;
    uint8_t id_state;
    uint8_t message_id_state;
    uint8_t has_error;
    uint8_t has_error_code;
    uint8_t malformed;
    uint8_t saw_root;
    uint8_t reserved[2];
    char reply_id_text[HOOKS_SEND_ID_MAX_BYTES];
    char message_id_text[HOOKS_SEND_ID_MAX_BYTES];
} hooks_send_json_doc;

typedef struct hooks_send_parse_work {
    jpull_t pull;
    jpull_tok_t tok;
    hooks_send_json_doc doc;
    uint16_t operation;
    uint8_t reserved[6];
    char scratch[HOOKS_SEND_JSON_SCRATCH];
} hooks_send_parse_work;

_Static_assert(sizeof(hooks_send_req_work) <= HOOKS_SEND_SCRATCH_BYTES, "req work fits scratch");
_Static_assert(sizeof(hooks_send_parse_work) <= HOOKS_SEND_SCRATCH_BYTES, "parse work fits scratch");

__attribute__((warn_unused_result)) bool hooks_send_all_zero(const uint8_t *bytes, size_t count);
void hooks_send_bump(uint32_t *counter);
__attribute__((warn_unused_result)) uint32_t hooks_send_next_call(uint32_t current_call);
__attribute__((warn_unused_result)) uint32_t hooks_send_clamp_retry(uint32_t first, uint32_t second);
__attribute__((warn_unused_result)) bool hooks_send_valid_wanted(const sources_send_wanted *event);
__attribute__((warn_unused_result)) bool hooks_send_valid_wanted_page(const sources_send_wanted_page *event);
__attribute__((warn_unused_result)) bool hooks_send_segment_ok(const char *bytes, uint32_t length);
__attribute__((warn_unused_result)) bool hooks_send_comment_channel(uint8_t channel);
__attribute__((warn_unused_result)) bool hooks_send_message_channel(uint8_t channel);
__attribute__((warn_unused_result)) uint16_t hooks_send_comment_operation(uint8_t channel);
__attribute__((warn_unused_result)) uint16_t hooks_send_message_operation(uint8_t channel);
__attribute__((warn_unused_result)) bool hooks_send_operation_is_message(uint16_t operation);
__attribute__((warn_unused_result)) uint16_t hooks_send_service_for(uint16_t operation);
__attribute__((warn_unused_result)) bool hooks_send_route_valid(uint16_t service, uint16_t operation);
__attribute__((warn_unused_result)) bool hooks_send_want_arg_matches(const hooks_send_item *item, const outcall_want *event);
__attribute__((warn_unused_result)) bool hooks_send_go_arg_matches(const hooks_send_item *item, const outcall_go *event);
__attribute__((warn_unused_result)) bool hooks_send_window_closed(const hooks_send_item *item, const ev_head *head);
__attribute__((warn_unused_result)) uint32_t hooks_send_find_slot_reply(const hooks_send_book *book, const uint8_t reply_id[16]);
__attribute__((warn_unused_result)) uint32_t hooks_send_find_slot_call(const hooks_send_book *book, uint32_t call);
__attribute__((warn_unused_result)) uint32_t hooks_send_find_slot_go(const hooks_send_book *book, uint64_t go_seq);
__attribute__((warn_unused_result)) uint32_t hooks_send_find_free_slot(const hooks_send_book *book);
__attribute__((warn_unused_result)) bool hooks_send_has_active(const hooks_send_book *book);
void hooks_send_recount(hooks_send_book *book);
__attribute__((warn_unused_result)) int64_t hooks_send_time_seconds(int64_t time_us);
__attribute__((warn_unused_result)) bool hooks_send_parse_json(hooks_send_parse_work *work, core_str_t body);

void hooks_send_on_send_wanted(const ev_view *view, const ev_head *head,
                               const sources_send_wanted *event, ev_out *out);
void hooks_send_on_send_wanted_page(const ev_view *view, const ev_head *head,
                                    const sources_send_wanted_page *event, ev_out *out);
void hooks_send_on_send_cancel(const ev_view *view, const ev_head *head,
                               const sources_send_cancel *event, ev_out *out);
void hooks_send_on_clock_tick(const ev_view *view, const ev_head *head,
                              const clock_tick *event, ev_out *out);
void hooks_send_on_outcall_go(const ev_view *view, const ev_head *head,
                              const outcall_go *event, ev_out *out);
void hooks_send_on_answered_blobs(const ev_view *view, const ev_head *head,
                                  const outcall_answered_blobs *event, ev_out *out);
void hooks_send_on_outcall_done(const ev_view *view, const ev_head *head,
                                const outcall_done *event, ev_out *out);
void hooks_send_on_started(const ev_view *view, const ev_head *head,
                           const ev_started *event, ev_out *out);

void hooks_send_book_on_send_wanted(void *state, const ev_head *head, const sources_send_wanted *event);
void hooks_send_book_on_send_wanted_page(void *state, const ev_head *head,
                                         const sources_send_wanted_page *event);
void hooks_send_book_on_send_cancel(void *state, const ev_head *head, const sources_send_cancel *event);
void hooks_send_book_on_send_ended(void *state, const ev_head *head, const sources_send_ended *event);
void hooks_send_book_on_outcall_want(void *state, const ev_head *head, const outcall_want *event);
void hooks_send_book_on_outcall_go(void *state, const ev_head *head, const outcall_go *event);
void hooks_send_book_on_outcall_done(void *state, const ev_head *head, const outcall_done *event);
void hooks_send_book_on_clock_tick(void *state, const ev_head *head, const clock_tick *event);
void hooks_send_book_on_clock_wake(void *state, const ev_head *head, const clock_wake *event);

__attribute__((warn_unused_result)) const hooks_send_book *hooks_send_read_book(const ev_view *view);
__attribute__((warn_unused_result)) bool hooks_send_emit_want(ev_out *out, const outcall_want *event);
__attribute__((warn_unused_result)) bool hooks_send_emit_result(ev_out *out, const outcall_result *event);
__attribute__((warn_unused_result)) unsigned char *hooks_send_emit_request_blobs(ev_out *out, const outcall_request_blobs *event,
                                                                                 uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool hooks_send_emit_send_ended(ev_out *out, const sources_send_ended *event);
__attribute__((warn_unused_result)) bool hooks_send_emit_wake(ev_out *out, const clock_wake *event);

#endif
