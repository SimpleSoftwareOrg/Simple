#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/shared/posting_content/posting_content.h"

static posting_content_state state;
static posting_content_view view;

static void fold_ev(uint16_t kind, const void *payload, uint32_t len) {
    ev_head head = {.len = len, .kind = kind, .seq = 1, .time_us = 1800000000000000LL};
    const ev_selector *sel = &posting_content_module.selectors[0];
    for (uint16_t idx = 0; idx < sel->fold_count; idx++) {
        if (sel->folds[idx].kind == kind) {
            sel->folds[idx].fold(&state, &head, payload);
            return;
        }
    }
}

static void pub_key(uint8_t out[16], uint32_t num) {
    memset(out, 0, 16);
    out[0] = 0x40;
    memcpy(out + 12, &num, 4);
}

static void push_pub(uint32_t num) {
    editorial_pub_due due;
    memset(&due, 0, sizeof due);
    pub_key(due.pub_id, num);
    pub_key(due.post_id, num);
    due.revision = 1;
    due.channel = 1;
    due.mode = 1;
    fold_ev(EDITORIAL_PUB_DUE, &due, sizeof due);
}

static void mark_live(uint32_t num) {
    editorial_pub_live live;
    unsigned char buf[sizeof live + 4];
    memset(&live, 0, sizeof live);
    pub_key(live.pub_id, num);
    live.channel = 1;
    live.actor = 1;
    live.remote_id_bytes = 4;
    memcpy(buf, &live, sizeof live);
    memcpy(buf + sizeof live, "1:10", 4);
    fold_ev(EDITORIAL_PUB_LIVE, buf, sizeof buf);
}

static void mark_failed_final(uint32_t num) {
    editorial_pub_failed failed;
    memset(&failed, 0, sizeof failed);
    pub_key(failed.pub_id, num);
    failed.channel = 1;
    failed.actor = 1;
    failed.retryable = 0;
    fold_ev(EDITORIAL_PUB_FAILED, &failed, sizeof failed);
}

static void t_final_publications_evict_first_and_failed_before_live(ctest_t *test) {
    uint8_t key[16];
    posting_content_counts counts;
    memset(&state, 0, sizeof state);
    for (uint32_t num = 1; num <= 128; num++) push_pub(num);
    mark_live(1);
    mark_failed_final(2);
    push_pub(129);
    pub_key(key, 2);
    CHECK(test, !posting_content_lookup(&state, key, &view));
    pub_key(key, 1);
    CHECK(test, posting_content_lookup(&state, key, &view));
    push_pub(130);
    CHECK(test, !posting_content_lookup(&state, key, &view));
    pub_key(key, 130);
    CHECK(test, posting_content_lookup(&state, key, &view));
    push_pub(131);
    counts = posting_content_counts_of(&state);
    CHECK_EQ_U64(test, counts.pubs_used, 128);
    CHECK_EQ_U64(test, counts.pubs_dropped, 1);
    pub_key(key, 131);
    CHECK(test, !posting_content_lookup(&state, key, &view));
}

CTEST_SUITE("posting_content_evict",
            {"final_publications_evict_first_and_failed_before_live",
             t_final_publications_evict_first_and_failed_before_live})
