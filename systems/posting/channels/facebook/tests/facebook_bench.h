#ifndef SYSTEMS_POSTING_CHANNELS_FACEBOOK_TESTS_FACEBOOK_BENCH_H
#define SYSTEMS_POSTING_CHANNELS_FACEBOOK_TESTS_FACEBOOK_BENCH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/cred/cred.h"
#include "lib/rt/evtest/evtest.h"
#include "systems/posting/channels/facebook/facebook.h"

static const char FX_PAGE_ID[] = "100000000001";
static const char FX_POST_ID[] = "100000000001_200000000002";
static const char FX_PHOTO_ID[] = "300000000003";
static const char FX_TOKEN[] = "fake-fb-page-token-0123456789";
static const char FX_LINK[] = "https://venue.example.test/event";
static const char FX_IMAGE_URL[] = "https://img.example.test/poster.jpg";
static const char FX_EXPECTED_AUTH[] = "Bearer fake-fb-page-token-0123456789";

enum {
    BENCH_SYSTEM = 7,
    BENCH_TIME_S = 1769889600
};

typedef struct bench_filled_request {
    core_str_t method;
    core_str_t host;
    core_str_t path;
    core_str_t content_type;
    core_str_t auth;
    core_str_t body;
} bench_filled_request;

__attribute__((warn_unused_result)) bool facebook_bench_open(void);
void bench_set_content(const posting_content_view *item);
void bench_send_started(const uint8_t *pub_id, int64_t from_utc);
__attribute__((warn_unused_result)) posting_content_state *bench_content(void);
__attribute__((warn_unused_result)) bool bench_step_go(const outcall_go *event, uint64_t *seq_out);
__attribute__((warn_unused_result)) bool bench_step_answered(const outcall_answered *event, core_str_t body);
__attribute__((warn_unused_result)) bool facebook_bench_start(uint64_t starts);
__attribute__((warn_unused_result)) uint32_t bench_out_count(void);
__attribute__((warn_unused_result)) bool bench_out_at(uint32_t index, ev_head *head, const unsigned char **payload);
__attribute__((warn_unused_result)) bool bench_contains(const unsigned char *hay, size_t hay_len, const char *needle);
__attribute__((warn_unused_result)) bool bench_str_is(core_str_t got, const char *want);
__attribute__((warn_unused_result)) bool bench_fill_template(core_str_t tpl, uint32_t most, core_buf_t *sink);
__attribute__((warn_unused_result)) bool bench_fill_result(const facebook_request_result *built, bench_filled_request *filled);
__attribute__((warn_unused_result)) bool bench_fill_event(const outcall_request *fixed, const unsigned char *tail, uint32_t tail_len,
                                                          bench_filled_request *filled);
void bench_fill_cyrillic(char *dst, size_t char_count);
__attribute__((warn_unused_result)) editorial_channel_desc bench_facebook_desc(void);

#endif
