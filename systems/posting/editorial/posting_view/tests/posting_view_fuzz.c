#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/posting/editorial/posting_view/tests/posting_view_bench.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static posting_view_bench view_fuzz_bench;
static bool view_fuzz_ready;

static void view_fuzz_require(bool holds) {
    if (!holds) abort();
}

static void view_fuzz_seed_text(uint32_t idx, const uint8_t *data, size_t size) {
    posts_state *posts = posting_view_bench_posts();
    for (uint32_t place = 0; place < EDITORIAL_TEXT_MAX; place++) {
        uint8_t byte = data[place % size];
        memcpy(&posts->texts[idx][place], &byte, 1u);
    }
}

static void view_fuzz_seed_posts(const uint8_t *data, size_t size) {
    posts_state *posts = posting_view_bench_posts();
    uint32_t count = (uint32_t)(data[0] % 4u);
    for (uint32_t idx = 0; idx < count && 4u + idx * 4u < size; idx++) {
        size_t base = 4u + idx * 4u;
        posting_view_bench_post_spec spec = {.num = idx + 1u, .channel = data[base], .state = data[base + 1u],
                                             .text = "fuzz body",
                                             .stamp_us = (int64_t)(int8_t)data[base + 2u] * 1000000};
        posting_view_bench_seed_post(&spec);
        posts->entries[idx].image_count = data[base + 3u];
        posts->entries[idx].text_bytes = (uint16_t)data[base + 2u] * 64u;
        posts->entries[idx].lang[0] = (char)data[base];
        posts->entries[idx].lang[1] = (char)data[base + 1u];
        view_fuzz_seed_text(idx, data, size);
    }
}

static void view_fuzz_seed_pubs(const uint8_t *data, size_t size) {
    publications_book *pubs = posting_view_bench_pubs();
    uint32_t count = (uint32_t)(data[1] % 4u);
    for (uint32_t idx = 0; idx < count && 20u + idx * 4u < size; idx++) {
        size_t base = 20u + idx * 4u;
        posting_view_bench_pub_spec spec = {.num = idx + 1u, .channel = data[base], .state = data[base + 1u],
                                            .reason = data[base + 2u],
                                            .stamp_us = (int64_t)(int8_t)data[base + 3u] * 1000000,
                                            .url = "https://post.example/f"};
        posting_view_bench_seed_pub(&spec);
        pubs->records[idx].url_bytes = (uint16_t)data[base + 3u] * 4u;
    }
}

static const uint8_t VIEW_FUZZ_ACTIONS[12] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 19, 20, 21};

static void view_fuzz_build_answer(const uint8_t *data, uint32_t tail_len, editorial_posting_answered *ans) {
    memset(ans, 0, sizeof *ans);
    ans->call.ticket.conn = 1u + data[2];
    ans->call.ticket.caller = (data[35] & 7u) == 0 ? 0u : 1u;
    ans->call.address.system = 1u;
    ans->call.address.slot = 1u;
    ans->action = VIEW_FUZZ_ACTIONS[data[3] % 12u];
    ans->outcome = (uint8_t)(1u + (data[36] % 5u));
    ans->reason = data[37] % 64u;
    ans->revision = data[38];
    ans->count = data[39];
    ans->tail_bytes = (uint16_t)tail_len;
    if ((data[35] & 8u) != 0) posting_view_bench_id(ans->post_id, 0x10u, 1u);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    editorial_posting_answered ans;
    uint32_t tail_len;
    evtest_rc status;
    if (!view_fuzz_ready) {
        view_fuzz_require(posting_view_bench_open(&view_fuzz_bench));
        view_fuzz_ready = true;
    }
    if (size < 40) return 0;
    posting_view_bench_reset_facts(&view_fuzz_bench);
    view_fuzz_seed_posts(data, size);
    view_fuzz_seed_pubs(data, size);
    tail_len = (uint32_t)(size - 40u <= EDITORIAL_POSTING_TAIL_MAX ? size - 40u : EDITORIAL_POSTING_TAIL_MAX);
    view_fuzz_build_answer(data, tail_len, &ans);
    status = posting_view_bench_render(&view_fuzz_bench, &ans, data + 40u, tail_len);
    view_fuzz_require(posting_view_bench_records_valid(&view_fuzz_bench));
    if (status == EVTEST_OK) {
        view_fuzz_require(posting_view_bench_count(&view_fuzz_bench, EDITORIAL_CALL_REPLY) == 1u);
        view_fuzz_require(posting_view_bench_count(&view_fuzz_bench, EDITORIAL_IO_BLOB_PART) <= 1u);
    } else {
        view_fuzz_require(posting_view_bench_count(&view_fuzz_bench, EDITORIAL_CALL_REPLY) == 0u);
    }
    return 0;
}
