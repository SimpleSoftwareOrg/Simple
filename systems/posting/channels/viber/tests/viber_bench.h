#ifndef SYSTEMS_POSTING_CHANNELS_VIBER_TESTS_VIBER_BENCH_H
#define SYSTEMS_POSTING_CHANNELS_VIBER_TESTS_VIBER_BENCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "lib/rt/evcontract/evcontract.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/channels/viber/viber_parse.h"
#include "systems/posting/channels/viber/viber_request.h"

enum {
    VIBER_BENCH_AREA = 131072,
    VIBER_BENCH_OUT_BUF = 32768
};

typedef struct viber_parts {
    core_str_t method;
    core_str_t host;
    core_str_t path;
    core_str_t content_type;
    core_str_t auth;
    core_str_t capture;
    core_str_t body;
    core_str_t header_name[OUTCALL_HEADER_COUNT_MAX];
    core_str_t header_value[OUTCALL_HEADER_COUNT_MAX];
} viber_parts;

typedef struct viber_capture_out {
    uint16_t kind;
    uint16_t first_kind;
    uint32_t len;
    uint32_t count;
    uint32_t refusal_len;
    unsigned char bytes[VIBER_BENCH_OUT_BUF];
    unsigned char refusal_bytes[256];
} viber_capture_out;

typedef struct viber_parse_input {
    const unsigned char *tail;
    uint32_t tail_len;
    const unsigned char *blob;
    uint32_t blob_len;
} viber_parse_input;

void viber_bench_make_id(uint8_t out_id[16], uint32_t seed);
void viber_bench_init_desc(editorial_channel_desc *desc);
void viber_bench_init_view(posting_content_view *item, uint32_t seed, uint32_t rev, const char *text);
void viber_bench_set_desc(posting_content_view *item, bool with_desc);
void viber_bench_set_member(posting_content_view *item, const char *member);
void viber_bench_set_pic(posting_content_view *item, const char *url);
void viber_bench_init_go(outcall_go *req, uint32_t seed, uint16_t service, uint16_t operation);
void viber_bench_split_request(const unsigned char *payload, uint32_t len, outcall_request_headers *fixed,
                               viber_parts *parts);
__attribute__((warn_unused_result)) bool viber_bench_fill_tpl(core_str_t tpl, core_str_t secret, core_buf_t *out_buf);
void viber_bench_run_request(const posting_content_view *item, const outcall_go *req,
                             viber_capture_out *captured);
void viber_bench_run_parse(const outcall_answered_headers *ans, const viber_parse_input *input,
                           viber_capture_out *captured);
void viber_bench_run_parse_raw(const outcall_answered_headers *ans, core_str_t body,
                               viber_capture_out *captured);
void viber_bench_run_parse_table(const viber_go_table *table, const outcall_answered_headers *ans,
                                 core_str_t body, viber_capture_out *captured);
__attribute__((warn_unused_result)) bool viber_bench_contains_bytes(const unsigned char *hay, size_t hay_len, const char *needle, size_t needle_len);
void viber_bench_repeat_cyrillic(char *out_buf, size_t count);

#endif
