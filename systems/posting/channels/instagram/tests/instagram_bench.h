#ifndef SYSTEMS_POSTING_CHANNELS_INSTAGRAM_TESTS_INSTAGRAM_BENCH_H
#define SYSTEMS_POSTING_CHANNELS_INSTAGRAM_TESTS_INSTAGRAM_BENCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/cred/cred.h"
#include "lib/mod/outcall/catalog/outcall_catalog.h"
#include "systems/posting/channels/chan_sends/chan_sends.h"
#include "systems/posting/channels/instagram/instagram.h"

enum {
    BENCH_TAIL_CAP = OUTCALL_TAIL_MAX,
    BENCH_CRED_OUT_CAP = 20480
};

typedef struct bench_parts {
    core_str_t method;
    core_str_t host;
    core_str_t path_tpl;
    core_str_t type;
    core_str_t auth_tpl;
    core_str_t capture_tpl;
    core_str_t body_tpl;
} bench_parts;

typedef struct bench_secrets {
    const char *token;
    const char *user_id;
    bool has_token;
    bool has_user_id;
} bench_secrets;

typedef struct bench_fill_dest {
    char *room;
    size_t room_cap;
    core_str_t text;
} bench_fill_dest;

typedef struct bench_request_buf {
    instagram_request_scratch scratch;
    outcall_request fixed;
    unsigned char tail[BENCH_TAIL_CAP];
    instagram_request_dest dest;
    bench_parts parts;
    const instagram_carousel_table *carousel;
} bench_request_buf;

typedef struct bench_emitted {
    uint16_t kind;
    uint32_t len;
    unsigned char bytes[OUTCALL_REQUEST_BYTES + BENCH_TAIL_CAP];
} bench_emitted;

typedef struct bench_host {
    const posting_content_state *content;
    const instagram_calls *calls;
    const chan_sends_state *sends;
    core_str_t tail;
    core_str_t blob;
    unsigned char blob_hash[EV_BLOB_HASH_BYTES];
    _Alignas(16) unsigned char scratch[INSTAGRAM_REQUEST_SCRATCH_BYTES];
    uint32_t scratch_bytes;
    uint32_t count;
    bench_emitted items[2];
    bool open;
} bench_host;

extern const char bench_fake_token[];
extern const char bench_fake_user_id[];
extern const char bench_fake_image_url[];

void bench_init_view(posting_content_view *item, const char *image_url, const char *caption);
void bench_init_carousel_view(posting_content_view *item, const char *caption);
void bench_load_pc(posting_content_state *dest, const posting_content_view *item);
void bench_set_user_id(posting_content_view *item, const char *user_id);
__attribute__((warn_unused_result)) outcall_go bench_make_go(uint16_t operation, uint8_t step, const char *ref);
__attribute__((warn_unused_result)) ev_head bench_make_head(uint16_t kind, uint64_t seq, int64_t utc);
__attribute__((warn_unused_result)) instagram_call_record bench_make_record(uint16_t operation, uint8_t step, const char *ref);
__attribute__((warn_unused_result)) outcall_answered bench_make_answered(uint64_t go_seq, uint16_t status, uint8_t outcome, uint8_t exchanged);
__attribute__((warn_unused_result)) instagram_check_target bench_make_target(int64_t start_utc, const char *prefix, size_t prefix_len);

__attribute__((warn_unused_result)) instagram_refuse_reason bench_build(const posting_content_view *item, const outcall_go *event,
                                                                        bench_request_buf *buf);
void bench_split_parts(const outcall_request *fixed, const unsigned char *tail, bench_parts *parts);
__attribute__((warn_unused_result)) cred_rc bench_fill_tpl(core_str_t tpl, uint32_t most, const bench_secrets *secrets, bench_fill_dest *dest);
__attribute__((warn_unused_result)) bool ig_bench_contains(const unsigned char *hay, size_t hay_len, const char *needle);
__attribute__((warn_unused_result)) size_t ig_bench_fill_cyrillic(char *dst, size_t cap, size_t codepoints);

__attribute__((warn_unused_result)) bool bench_host_run_handler(bench_host *host, const ev_module *module, const ev_head *head, const void *payload);
void bench_host_fold(const ev_module *module, void *state, const ev_head *head, const void *payload);

#endif
