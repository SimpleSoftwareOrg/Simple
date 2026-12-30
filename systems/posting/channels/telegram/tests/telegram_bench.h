#ifndef SYSTEMS_POSTING_CHANNELS_TELEGRAM_TESTS_TELEGRAM_BENCH_H
#define SYSTEMS_POSTING_CHANNELS_TELEGRAM_TESTS_TELEGRAM_BENCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/fmt/cred/cred.h"
#include "lib/mod/clock/catalog/clock_catalog.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/channels/telegram/telegram.h"
#include "systems/posting/channels/telegram/tests/telegram_fixtures.h"

enum {
    TG_BENCH_SYSTEM = 7,
    TG_BENCH_BASE_TIME_S = 1764964800
};

typedef struct tg_req_parts {
    core_str_t method;
    core_str_t host;
    core_str_t path;
    core_str_t content_type;
    core_str_t auth;
    core_str_t capture;
    core_str_t body;
} tg_req_parts;

typedef struct tg_fill_cfg {
    uint32_t most;
    uint32_t room_cap;
    const char *token_value;
    char *room;
} tg_fill_cfg;

__attribute__((warn_unused_result)) bool tg_bench_open(void);
void tg_bench_set_content(const posting_content_view *content);
void tg_bench_default_content(posting_content_view *out, char *text_buf);
void tg_bench_set_chat(posting_content_view *view, const char *chat_id);
void tg_bench_set_photo(posting_content_view *view, const char *url);
__attribute__((warn_unused_result)) outcall_go tg_bench_make_go(uint16_t operation, const char *ref_text);
__attribute__((warn_unused_result)) bool tg_bench_send_go(const outcall_go *event);
__attribute__((warn_unused_result)) bool tg_bench_send_answered(const outcall_answered *event, core_str_t body);
__attribute__((warn_unused_result)) bool tg_bench_start(uint64_t starts);
__attribute__((warn_unused_result)) uint32_t tg_bench_outputs(void);
__attribute__((warn_unused_result)) bool tg_bench_output(uint32_t index, ev_head *head, const unsigned char **payload);
__attribute__((warn_unused_result)) bool tg_bench_parts_of(const outcall_request *fixed, const unsigned char *tail, uint32_t tail_len,
                                                           tg_req_parts *parts);
__attribute__((warn_unused_result)) cred_rc tg_bench_fill(core_str_t template_bytes, const tg_fill_cfg *cfg, core_str_t *out);
__attribute__((warn_unused_result)) bool tg_bench_str_is(core_str_t slice, const char *expected);
__attribute__((warn_unused_result)) bool tg_bench_contains(const void *haystack, size_t haystack_len, const char *needle);
__attribute__((warn_unused_result)) outcall_answered tg_bench_make_answered(uint64_t go_seq, uint16_t status, uint8_t outcome, uint8_t exchanged);
__attribute__((warn_unused_result)) telegram_ref tg_bench_ref(const char *text);

#endif
