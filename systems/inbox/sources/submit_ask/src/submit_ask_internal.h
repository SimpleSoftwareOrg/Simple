#ifndef SYSTEMS_INBOX_SOURCES_SUBMIT_ASK_SRC_SUBMIT_ASK_INTERNAL_H
#define SYSTEMS_INBOX_SOURCES_SUBMIT_ASK_SRC_SUBMIT_ASK_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/arena.h"
#include "lib/base/core/buf.h"
#include "lib/view/args/args.h"
#include "systems/inbox/sources/submit_ask/submit_ask.h"

typedef struct submit_ask_run {
    const call_request *call;
    const submit_ask_book *book;
    args_reader *reader;
    ev_out *out;
    uint8_t worker_hash[SOURCES_HASH_BYTES];
    int64_t now_utc;
} submit_ask_run;

typedef struct submit_ask_mail_fields {
    core_str_t site;
    uint8_t ext_id_hash[SOURCES_HASH_BYTES];
    uint8_t thread_hash[SOURCES_HASH_BYTES];
    uint8_t sender_hash[SOURCES_HASH_BYTES];
    uint8_t text_hash[SOURCES_HASH_BYTES];
    uint8_t dedup_hash[SOURCES_HASH_BYTES];
    int64_t message_utc;
    uint32_t text_bytes;
} submit_ask_mail_fields;

typedef struct submit_ask_known_ctx {
    core_str_t site;
    uint32_t bits;
    char text[SOURCES_SUBMIT_KNOWN_MAX + 1];
} submit_ask_known_ctx;

typedef struct submit_ask_answer_spec {
    uint8_t outcome;
    uint8_t reason;
    uint32_t known_bits;
    uint8_t is_error;
    uint16_t rows;
    core_str_t text;
} submit_ask_answer_spec;

void submit_ask_on_call_asked(const ev_view *view, const ev_head *head, const call_request *event,
                              ev_out *out);
void submit_ask_book_on_settings(void *state, const ev_head *head, const sources_submit_settings *event,
                                 ev_bytes tail);
void submit_ask_book_on_seen(void *state, const ev_head *head, const sources_submit_seen *event);
void submit_ask_book_on_refused(void *state, const ev_head *head, const sources_submit_refused *event);

__attribute__((warn_unused_result)) const submit_ask_book *submit_ask_read_book(const ev_view *view);
__attribute__((warn_unused_result)) bool submit_ask_emit_message_ready(ev_out *out, const sources_message_ready *event);
__attribute__((warn_unused_result)) bool submit_ask_emit_submit_seen(ev_out *out, const sources_submit_seen *event);
__attribute__((warn_unused_result)) bool submit_ask_emit_submit_refused(ev_out *out, const sources_submit_refused *event);
__attribute__((warn_unused_result)) unsigned char *submit_ask_emit_submit_answered(ev_out *out, const sources_submit_answered *event,
                                                uint32_t tail_bytes);
__attribute__((warn_unused_result)) unsigned char *submit_ask_emit_call_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes);

void submit_ask_answer(const call_request *call, const submit_ask_answer_spec *spec, ev_out *out);
void submit_ask_refuse(const submit_ask_run *run, uint8_t reason, bool record_event);
void submit_ask_broken(const call_request *call, ev_out *out);
void submit_ask_handle_submit(const submit_ask_run *run);
void submit_ask_handle_known(const submit_ask_run *run);

__attribute__((warn_unused_result)) bool submit_ask_site_name_valid(const uint8_t *name, uint32_t length);
__attribute__((warn_unused_result)) bool submit_ask_all_zero(const uint8_t *bytes, size_t count);
__attribute__((warn_unused_result)) bool submit_ask_parse_sha256_hex(core_str_t text, uint8_t out_hash[SOURCES_HASH_BYTES]);
__attribute__((warn_unused_result)) bool submit_ask_narrow_u8(uint64_t value, uint8_t *out);
__attribute__((warn_unused_result)) bool submit_ask_narrow_u16(uint64_t value, uint16_t *out);
__attribute__((warn_unused_result)) bool submit_ask_narrow_u32(uint64_t value, uint32_t *out);

#endif
