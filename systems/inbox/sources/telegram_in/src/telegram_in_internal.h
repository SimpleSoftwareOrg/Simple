#ifndef SYSTEMS_INBOX_SOURCES_TELEGRAM_IN_SRC_TELEGRAM_IN_INTERNAL_H
#define SYSTEMS_INBOX_SOURCES_TELEGRAM_IN_SRC_TELEGRAM_IN_INTERNAL_H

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
#include "systems/inbox/sources/telegram_in/telegram_in.h"

enum {
    TELEGRAM_IN_JSON_DEPTH = 16,
    TELEGRAM_IN_REQUEST_PATH_BYTES = 128,
    TELEGRAM_IN_REQUEST_BODY_BYTES = 256,
    TELEGRAM_IN_REQUEST_TAIL_BYTES = 512,
    TELEGRAM_IN_KEY_PREIMAGE_BYTES = 96,
    TELEGRAM_IN_DEFAULT_PERIOD_S = SOURCES_PERIOD_DEFAULT_S,
    TELEGRAM_IN_DEFAULT_LIMIT = SOURCES_LIMIT_DEFAULT,
    TELEGRAM_IN_DEFAULT_TIMEOUT_S = SOURCES_TIMEOUT_DEFAULT_S,
    TELEGRAM_IN_DEFAULT_WAKE_S = 0
};

enum {
    TELEGRAM_IN_MSG_OK = 0,
    TELEGRAM_IN_MSG_NO_TEXT = 1,
    TELEGRAM_IN_MSG_DROP = 2,
    TELEGRAM_IN_MSG_BAD = 3
};

typedef struct telegram_in_reader {
    jpull_t pull;
    jpull_tok_t tok;
    char text[TELEGRAM_IN_TEXT_SCRATCH];
} telegram_in_reader;

typedef struct telegram_in_msg {
    uint8_t chat_hash[SOURCES_HASH_BYTES];
    uint8_t ext_id_hash[SOURCES_HASH_BYTES];
    uint8_t thread_key_hash[SOURCES_HASH_BYTES];
    uint8_t sender_hash[SOURCES_HASH_BYTES];
    uint8_t text_hash[SOURCES_HASH_BYTES];
    int64_t chat_id;
    int64_t message_id;
    int64_t from_id;
    int64_t thread_id;
    int64_t reply_id;
    int64_t date_utc;
    uint32_t text_offset;
    uint32_t text_raw_bytes;
    uint32_t text_bytes;
    uint8_t has_chat;
    uint8_t has_chat_type;
    uint8_t has_message_id;
    uint8_t has_from;
    uint8_t has_thread;
    uint8_t has_reply;
    uint8_t has_text;
    uint8_t has_date;
    uint8_t used_text_key;
    uint8_t reserved[3];
} telegram_in_msg;

typedef struct telegram_in_parse_sum {
    int64_t max_update_id;
    uint32_t retry_after_s;
    uint32_t error_code;
    uint16_t updates;
    uint16_t accepted;
    uint16_t dropped;
    uint16_t no_text;
    uint8_t has_update_id;
    uint8_t ok_flag;
    uint8_t has_ok;
    uint8_t has_result;
    uint8_t bad_shape;
    uint8_t reserved[3];
} telegram_in_parse_sum;

typedef struct telegram_in_request_work {
    core_buf_t path;
    core_buf_t body;
    cred_writer writer;
    char path_room[TELEGRAM_IN_REQUEST_PATH_BYTES];
    char body_room[TELEGRAM_IN_REQUEST_BODY_BYTES];
    unsigned char tail_room[TELEGRAM_IN_REQUEST_TAIL_BYTES];
} telegram_in_request_work;

typedef struct telegram_in_parse_work {
    telegram_in_reader reader;
    telegram_in_msg msg;
    telegram_in_parse_sum sum;
    sources_message_ready ready[SOURCES_LIMIT_MAX];
    sources_text_span span[SOURCES_LIMIT_MAX];
    sources_recipient_blob recipient[SOURCES_LIMIT_MAX];
    uint8_t blob_hash[SOURCES_HASH_BYTES];
    uint64_t go_seq;
    int64_t start_offset;
    uint32_t call;
    uint32_t event_retry_s;
    uint16_t status;
    uint8_t in_blob;
    uint8_t msg_rc;
    uint8_t exchanged;
    uint8_t outcome;
    uint8_t reserved[2];
} telegram_in_parse_work;

_Static_assert(sizeof(telegram_in_request_work) <= TELEGRAM_IN_SCRATCH_BYTES, "request work fits scratch");
_Static_assert(sizeof(telegram_in_parse_work) <= TELEGRAM_IN_SCRATCH_BYTES, "parse work fits scratch");

__attribute__((warn_unused_result)) bool telegram_in_all_zero(const uint8_t *bytes, size_t count);
__attribute__((warn_unused_result)) uint32_t telegram_in_effective_period(const telegram_in_poll *poll);
__attribute__((warn_unused_result)) uint8_t telegram_in_effective_limit(const telegram_in_poll *poll);
__attribute__((warn_unused_result)) uint8_t telegram_in_effective_timeout(const telegram_in_poll *poll);
__attribute__((warn_unused_result)) uint32_t telegram_in_next_call(uint32_t current_call);
__attribute__((warn_unused_result)) uint32_t telegram_in_clamp_retry(uint32_t retry_s, uint32_t fallback_s);

__attribute__((warn_unused_result)) bool telegram_in_msg_hash(int64_t chat_id, int64_t message_id, uint8_t out_hash[SOURCES_HASH_BYTES]);
__attribute__((warn_unused_result)) bool telegram_in_thread_hash(int64_t chat_id, int64_t thread_id, uint8_t out_hash[SOURCES_HASH_BYTES]);
__attribute__((warn_unused_result)) bool telegram_in_reply_hash(int64_t chat_id, int64_t reply_id, uint8_t out_hash[SOURCES_HASH_BYTES]);
__attribute__((warn_unused_result)) bool telegram_in_from_hash(int64_t from_id, uint8_t out_hash[SOURCES_HASH_BYTES]);
__attribute__((warn_unused_result)) bool telegram_in_channel_sender_hash(int64_t chat_id, uint8_t out_hash[SOURCES_HASH_BYTES]);
__attribute__((warn_unused_result)) bool telegram_in_text_hash(core_str_t text, uint8_t out_hash[SOURCES_HASH_BYTES]);

__attribute__((warn_unused_result)) bool telegram_in_reader_open(telegram_in_reader *reader, core_str_t body);
__attribute__((warn_unused_result)) jpull_kind_t telegram_in_next_tok(telegram_in_reader *reader);
__attribute__((warn_unused_result)) bool telegram_in_skip_value(telegram_in_reader *reader, jpull_kind_t first);
__attribute__((warn_unused_result)) bool telegram_in_read_i64(const telegram_in_reader *reader, jpull_kind_t kind, int64_t *out_value);
__attribute__((warn_unused_result)) bool telegram_in_read_u64(const telegram_in_reader *reader, jpull_kind_t kind, uint64_t most, uint64_t *out_value);
__attribute__((warn_unused_result)) bool telegram_in_read_str(const telegram_in_reader *reader, jpull_kind_t kind, core_str_t *out_text);
__attribute__((warn_unused_result)) uint32_t telegram_in_raw_str_len(core_str_t body, uint64_t start_offset);

__attribute__((warn_unused_result)) uint8_t telegram_in_parse_message(telegram_in_reader *reader, core_str_t body, telegram_in_msg *msg);

void telegram_in_on_clock_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out);
void telegram_in_on_outcall_go(const ev_view *view, const ev_head *head, const outcall_go *event, ev_out *out);
void telegram_in_on_outcall_answered(const ev_view *view, const ev_head *head,
                                     const outcall_answered *event, ev_out *out);
void telegram_in_on_outcall_done(const ev_view *view, const ev_head *head, const outcall_done *event, ev_out *out);

void telegram_in_poll_on_outcall_want(void *state, const ev_head *head, const outcall_want *event);
void telegram_in_poll_on_outcall_go(void *state, const ev_head *head, const outcall_go *event);
void telegram_in_poll_on_outcall_result(void *state, const ev_head *head, const outcall_result *event);
void telegram_in_poll_on_offset_advanced(void *state, const ev_head *head, const sources_offset_advanced *event);
void telegram_in_poll_on_chat_added(void *state, const ev_head *head, const sources_chat_change *event);
void telegram_in_poll_on_chat_removed(void *state, const ev_head *head, const sources_chat_change *event);
void telegram_in_poll_on_settings_set(void *state, const ev_head *head, const sources_settings_set *event);
void telegram_in_poll_on_enabled_set(void *state, const ev_head *head, const sources_source_enabled_set *event);
void telegram_in_poll_on_stopped(void *state, const ev_head *head, const sources_stopped *event);
void telegram_in_poll_on_clock_tick(void *state, const ev_head *head, const clock_tick *event);
void telegram_in_poll_on_clock_wake(void *state, const ev_head *head, const clock_wake *event);
void telegram_in_poll_on_outcall_done(void *state, const ev_head *head, const outcall_done *event);

__attribute__((warn_unused_result)) const telegram_in_poll *telegram_in_read_poll(const ev_view *view);
__attribute__((warn_unused_result)) bool telegram_in_emit_poll_started(ev_out *out, const sources_poll_started *event);
__attribute__((warn_unused_result)) bool telegram_in_emit_poll_ended(ev_out *out, const sources_poll_ended *event);
__attribute__((warn_unused_result)) bool telegram_in_emit_offset_advanced(ev_out *out, const sources_offset_advanced *event);
__attribute__((warn_unused_result)) bool telegram_in_emit_stopped(ev_out *out, const sources_stopped *event);
__attribute__((warn_unused_result)) bool telegram_in_emit_text_span(ev_out *out, const sources_text_span *event);
__attribute__((warn_unused_result)) bool telegram_in_emit_recipient_blob(ev_out *out, const sources_recipient_blob *event);
__attribute__((warn_unused_result)) bool telegram_in_emit_message_ready(ev_out *out, const sources_message_ready *event);
__attribute__((warn_unused_result)) bool telegram_in_emit_want(ev_out *out, const outcall_want *event);
__attribute__((warn_unused_result)) bool telegram_in_emit_result(ev_out *out, const outcall_result *event);
__attribute__((warn_unused_result)) unsigned char *telegram_in_emit_request(ev_out *out, const outcall_request *event, uint32_t tail_bytes);
__attribute__((warn_unused_result)) bool telegram_in_emit_wake(ev_out *out, const clock_wake *event);

#endif
