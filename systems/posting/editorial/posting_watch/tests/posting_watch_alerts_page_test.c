#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/view/rows/rows.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_bench.h"
#include "systems/posting/editorial/posting_watch/src/posting_watch_internal.h"

enum {
    POSTING_WATCH_PAGE_NOW_UTC = 1800000000,
    POSTING_WATCH_PAGE_STORES = 300,
    POSTING_WATCH_PAGE_FULL = 512
};

static const uint64_t POSTING_WATCH_PAGE_SEED = 0x51a7b3c9d2e4f601ull;
static const uint64_t POSTING_WATCH_PAGE_STEP = 0x9e3779b97f4a7c15ull;

static posting_view_bench watch_page_bench;
static posting_watch_scratch watch_page_scratch;
static posting_ask_access watch_page_access;
static posting_setup_state watch_page_owners;
static posting_watch_ctx watch_page_ctx;
static editorial_posting_answered watch_page_answer;
static ev_out watch_page_out;
static unsigned char watch_page_reply_tail[POSTING_WATCH_REPLY_MAX + POSTING_REPLY_PAGES_MORE_ROOM + 1024];
static unsigned char watch_page_blob_tail[POSTING_WATCH_LIST_CAP];
static call_reply watch_page_fixed;
static uint32_t watch_page_blob_len;
static char watch_page_text[1024];
static posting_order_key watch_page_pool[POSTING_ALERTS_CAP + POSTS_CAP + PUBLICATIONS_CAP + POSTING_WATCH_PLANNED_GROUPS];
static posting_order_key watch_page_sorted[POSTING_ALERTS_CAP + POSTS_CAP + PUBLICATIONS_CAP + POSTING_WATCH_PLANNED_GROUPS];

static uint64_t posting_watch_page_rand(uint64_t *state) {
    uint64_t value = *state;
    value ^= value << 13;
    value ^= value >> 7;
    value ^= value << 17;
    *state = value;
    return value;
}

static unsigned char *posting_watch_page_emit_reply(ev_out *out, const call_reply *event, uint32_t tail_bytes) {
    (void)out;
    watch_page_fixed = *event;
    if (tail_bytes > sizeof watch_page_reply_tail) return NULL;
    return watch_page_reply_tail;
}

static unsigned char *posting_watch_page_emit_part(ev_out *out, const io_blob_part *event, uint32_t tail_bytes) {
    (void)out;
    watch_page_blob_len = event->bytes;
    if (tail_bytes > sizeof watch_page_blob_tail) return NULL;
    return watch_page_blob_tail;
}

static bool posting_watch_page_emit_close(ev_out *out, const io_blob_close *event) {
    (void)out;
    (void)event;
    return true;
}

static void posting_watch_page_commit(ev_out *out) {
    (void)out;
}

static void posting_watch_page_bind_answer(void) {
    memset(&watch_page_answer, 0, sizeof watch_page_answer);
    watch_page_answer.call.ticket = (call_ticket){.conn = 1u, .person = 1u, .caller = 1u};
    watch_page_answer.action = POSTING_TOOL_ALERTS;
    watch_page_answer.outcome = 1u;
    memset(&watch_page_out, 0, sizeof watch_page_out);
    watch_page_out.commit = posting_watch_page_commit;
}

static void posting_watch_page_bind_facts(void) {
    memset(&watch_page_ctx, 0, sizeof watch_page_ctx);
    watch_page_ctx.answer = &watch_page_answer;
    watch_page_ctx.now_us = (int64_t)POSTING_WATCH_PAGE_NOW_UTC * 1000000;
    watch_page_ctx.scratch = &watch_page_scratch;
    watch_page_ctx.facts = (posting_view_facts){
        .access = &watch_page_access,
        .posts = posting_view_bench_posts(),
        .pubs = posting_view_bench_pubs(),
        .drafting = posting_view_bench_drafting(),
        .alerts = posting_view_bench_alerts(),
        .marks = posting_view_bench_marks(),
        .content = posting_view_bench_content(),
        .follow = posting_view_bench_follow(),
        .rules = posting_view_bench_rules(),
        .week_batch = posting_view_bench_week_batch(),
        .schedule = posting_view_bench_schedule(),
        .messages = posting_view_bench_state(),
        .owners = &watch_page_owners,
        .order = &watch_page_scratch.order,
        .approve_ask = &watch_page_scratch.approve_ask,
        .now_utc = POSTING_WATCH_PAGE_NOW_UTC,
    };
}

static void posting_watch_page_bind_work(void) {
    watch_page_ctx.work = (posting_watch_work){
        .plan_room = &watch_page_scratch.plan_room,
        .planned = &watch_page_scratch.planned,
        .counts = &watch_page_scratch.counts,
    };
    watch_page_ctx.reply_io = (posting_reply_io){
        .out = &watch_page_out,
        .conn = 1u,
        .starts = 1u,
        .emit_call_reply = posting_watch_page_emit_reply,
        .emit_blob_part = posting_watch_page_emit_part,
        .emit_blob_close = posting_watch_page_emit_close,
    };
}

static void posting_watch_page_bind(void) {
    posting_watch_page_bind_answer();
    posting_watch_page_bind_facts();
    posting_watch_page_bind_work();
}

static void posting_watch_page_open(ctest_t *test) {
    CHECK(test, posting_view_bench_open(&watch_page_bench));
    posting_watch_page_bind();
}

static void posting_watch_page_clear(void) {
    posting_view_bench_reset_facts(&watch_page_bench);
    memset(&watch_page_scratch, 0, sizeof watch_page_scratch);
    memset(&watch_page_access, 0, sizeof watch_page_access);
    memset(&watch_page_owners, 0, sizeof watch_page_owners);
}

static void posting_watch_page_add_post(uint32_t number, uint8_t state, int64_t start_utc, int64_t stamp_us) {
    const posting_view_bench_post_spec spec = {.num = number, .channel = 1u, .state = state, .text = "Body",
                                               .stamp_us = stamp_us, .event_start_utc = start_utc};
    posting_view_bench_seed_post(&spec);
}

static posting_alert_record *posting_watch_page_add_alert(uint32_t slot, uint8_t kind,
                                                          uint32_t post_number, uint32_t subject_number) {
    posting_alert_record *record = &posting_view_bench_alerts()->records[slot];
    const posts_state *posts = posting_view_bench_posts();
    *record = (posting_alert_record){.first_us = POSTING_VIEW_BENCH_BASE_US - 1000000,
                                     .last_us = POSTING_VIEW_BENCH_BASE_US,
                                     .count = 1u, .channel = 1u, .kind = kind, .reason = 1u,
                                     .severity = POSTING_ALERT_SEVERITY_PERSON, .active = 1u};
    posting_view_bench_id(record->subject, 0x40u, subject_number);
    if (post_number > 0u) memcpy(record->post_id, posts->entries[post_number - 1u].post_id, EDITORIAL_ID_BYTES);
    return record;
}

static void posting_watch_page_seed_alerts(uint32_t count, uint64_t *seed) {
    for (uint32_t number = 1u; number <= count; number++) {
        const uint64_t draw = posting_watch_page_rand(seed);
        const int64_t start_utc = POSTING_WATCH_PAGE_NOW_UTC + (int64_t)(1u + (draw % 5u)) * 86400;
        const int64_t stamp_us = POSTING_VIEW_BENCH_BASE_US + (int64_t)((draw >> 8) % 7u) * 1000;
        posting_alert_record *record;
        posting_watch_page_add_post(number, EDITORIAL_POST_DRAFT, start_utc, stamp_us);
        record = posting_watch_page_add_alert(number - 1u, POSTING_ALERT_WEEK_CHANGED, number, number);
        record->last_us = POSTING_VIEW_BENCH_BASE_US + (int64_t)((draw >> 16) % 6u) * 1000000;
        record->first_us = record->last_us - 1000000;
    }
}

static uint32_t posting_watch_page_seed_equal(uint64_t *seed) {
    const uint32_t count = 48u + (uint32_t)(posting_watch_page_rand(seed) % 40u);
    for (uint32_t number = 1u; number <= count; number++) {
        posting_alert_record *record;
        posting_watch_page_add_post(number, EDITORIAL_POST_DRAFT, POSTING_WATCH_PAGE_NOW_UTC + 86400,
                                    POSTING_VIEW_BENCH_BASE_US);
        record = posting_watch_page_add_alert(number - 1u, POSTING_ALERT_WEEK_CHANGED, number, number);
        record->last_us = POSTING_VIEW_BENCH_BASE_US;
        record->first_us = POSTING_VIEW_BENCH_BASE_US - 1000000;
    }
    return count;
}

static void posting_watch_page_seed_missed(uint64_t *seed) {
    const uint32_t count = 20u + (uint32_t)(posting_watch_page_rand(seed) % 30u);
    for (uint32_t number = 1u; number <= count; number++) {
        posting_alert_record *record;
        const int64_t start_utc = POSTING_WATCH_PAGE_NOW_UTC + (int64_t)(1u + (number % 3u)) * 86400;
        posting_watch_page_add_post(number, EDITORIAL_POST_SCHEDULED_STATE, start_utc,
                                    POSTING_VIEW_BENCH_BASE_US + (int64_t)number * 1000);
        record = posting_watch_page_add_alert(number - 1u, POSTING_ALERT_POST_MISSED, number, number);
        record->reason = 2u;
        record->due_utc = POSTING_WATCH_PAGE_NOW_UTC + 3600;
        record->limit_s = 3600u;
    }
}

static void posting_watch_page_seed_pubs(uint64_t *seed) {
    const uint32_t count = 12u + (uint32_t)(posting_watch_page_rand(seed) % 16u);
    for (uint32_t number = 1u; number <= count; number++) {
        const posting_view_bench_pub_spec spec = {.num = number, .channel = 1u,
                                                  .state = EDITORIAL_PUB_WAITS_PERSON_STATE,
                                                  .reason = EDITORIAL_WAIT_CHALLENGE,
                                                  .stamp_us = POSTING_VIEW_BENCH_BASE_US + (int64_t)number * 1000,
                                                  .url = "https://post.example.test/item"};
        posting_alert_record *record;
        posting_watch_page_add_post(number, EDITORIAL_POST_SCHEDULED_STATE,
                                    POSTING_WATCH_PAGE_NOW_UTC + 86400, POSTING_VIEW_BENCH_BASE_US + (int64_t)number * 1000000);
        posting_view_bench_seed_pub(&spec);
        posting_view_bench_pubs()->records[number - 1u].mode = EDITORIAL_MODE_API;
        posting_view_bench_pubs()->records[number - 1u].due_utc = POSTING_WATCH_PAGE_NOW_UTC + 3600;
        record = posting_watch_page_add_alert(number - 1u, POSTING_ALERT_PUB_ATTENTION, number, number);
        memcpy(record->subject, posting_view_bench_pubs()->records[number - 1u].pub_id, EDITORIAL_ID_BYTES);
        record->reason = POSTING_ALERT_REASON_ADDRESS;
    }
}

static void posting_watch_page_seed_fixed(uint32_t category, uint64_t *seed) {
    static const uint32_t COUNTS[5] = {1u, 40u, 41u, 42u, 512u};
    posting_watch_page_seed_alerts(COUNTS[category - 1u], seed);
}

static uint32_t posting_watch_page_category(uint32_t store) {
    const uint32_t category = store % 9u;
    if (category == 5u && store % 45u != 5u) return store % 5u;
    return category;
}

static void posting_watch_page_seed_store(uint32_t store, uint64_t *seed) {
    const uint32_t category = posting_watch_page_category(store);
    posting_watch_page_clear();
    if (category == 0u) return;
    if (category <= 5u) {
        posting_watch_page_seed_fixed(category, seed);
        return;
    }
    if (category == 6u) {
        (void)posting_watch_page_seed_equal(seed);
        return;
    }
    if (category == 7u) {
        posting_watch_page_seed_missed(seed);
        return;
    }
    posting_watch_page_seed_pubs(seed);
}

static void posting_watch_page_run(uint32_t offset, uint16_t limit) {
    watch_page_answer.revision = offset;
    watch_page_answer.count = limit;
    watch_page_blob_len = 0u;
    posting_watch_render_alerts(&watch_page_ctx);
}

static uint32_t posting_watch_page_gather(const posting_watch_ctx *ctx, posting_order_key *keys, uint32_t cap) {
    posting_watch_walk walk;
    posting_watch_walk_row row;
    uint32_t count = 0u;
    posting_watch_walk_open(&walk, ctx);
    while (posting_watch_walk_next(&walk, &row) && count < cap) {
        keys[count] = (posting_order_key){.rank = row.rank, .stamp = row.stamp, .slot = row.slot,
                                          .kind = row.alert_kind, .active = 1u};
        memcpy(keys[count].item_id, row.item_id, EDITORIAL_ID_BYTES);
        count += 1u;
    }
    return count;
}

static bool posting_watch_page_judge_next(uint32_t count, posting_order_key *cursor, posting_order_key *best) {
    *best = (posting_order_key){0};
    for (uint32_t index = 0u; index < count; index++) {
        posting_order_consider(&watch_page_pool[index], cursor, best);
    }
    if (best->active == 0u) return false;
    *cursor = *best;
    return true;
}

static uint32_t posting_watch_page_judge_sort(uint32_t count) {
    posting_order_key cursor = {0};
    posting_order_key best = {0};
    uint32_t sorted = 0u;
    while (posting_watch_page_judge_next(count, &cursor, &best)) {
        watch_page_sorted[sorted] = best;
        sorted += 1u;
    }
    return sorted;
}

static bool posting_watch_page_names(const uint8_t item_id[EDITORIAL_ID_BYTES]) {
    char hex[2u * EDITORIAL_ID_BYTES + 1u];
    for (uint32_t index = 0u; index < EDITORIAL_ID_BYTES; index++) {
        (void)snprintf(hex + (size_t)index * 2u, 3u, "%02x", (unsigned)item_id[index]);
    }
    return strstr(watch_page_text, hex) != NULL;
}

static bool posting_watch_page_names_row(const posting_order_key *expected) {
    if (posting_watch_page_names(expected->item_id)) return true;
    return expected->slot < POSTING_ALERTS_CAP && posting_watch_page_names(posting_view_bench_alerts()->records[expected->slot].post_id);
}

static void posting_watch_page_require_row(ctest_t *test, uint32_t offset, uint32_t count) {
    core_buf_t out_buf;
    if (!core_buf_init(&out_buf, watch_page_text, sizeof watch_page_text - 1u)) return;
    if (rows_render(watch_page_reply_tail, watch_page_fixed.bytes, &out_buf) != ROWS_RENDERED) return;
    watch_page_text[out_buf.len] = '\0';
    if (offset + 1u == count) CHECK(test, posting_watch_page_names_row(&watch_page_sorted[offset]));
    else if (offset + 1u < count) CHECK(test, watch_page_blob_len > 0u);
}

static void posting_watch_page_check_offset(ctest_t *test, uint32_t offset, uint32_t count) {
    const uint32_t index = offset % 41u;
    const posting_order_key *expected = &watch_page_sorted[offset];
    const posting_order_key *actual;
    posting_watch_page_run(offset, 1u);
    posting_watch_page_require_row(test, offset, count);
    actual = &watch_page_scratch.order.pages.keys[index];
    CHECK_EQ_U64(test, actual->slot, expected->slot);
    CHECK_EQ_MEM(test, actual->item_id, EDITORIAL_ID_BYTES, expected->item_id, EDITORIAL_ID_BYTES);
    CHECK_EQ_U64(test, actual->kind, expected->kind);
    CHECK_EQ_I64(test, actual->rank, expected->rank);
    CHECK_EQ_I64(test, actual->stamp, expected->stamp);
}

static void posting_watch_page_check_offsets(ctest_t *test, uint32_t count) {
    uint32_t offsets[7] = {0u, 1u, 40u, 41u, 42u, 0u, 0u};
    uint32_t total = 5u;
    if (count > 0u) offsets[total++] = count - 1u;
    if (count > 1u) offsets[total++] = count - 2u;
    for (uint32_t index = 0u; index < total; index++) {
        if (offsets[index] < count) posting_watch_page_check_offset(test, offsets[index], count);
    }
}

static void posting_watch_page_check_store(ctest_t *test, uint32_t store) {
    uint64_t seed = POSTING_WATCH_PAGE_SEED ^ ((uint64_t)(store + 1u) * POSTING_WATCH_PAGE_STEP);
    uint32_t count;
    posting_watch_page_seed_store(store, &seed);
    posting_watch_prepare(&watch_page_ctx);
    count = posting_watch_page_gather(&watch_page_ctx, watch_page_pool,
                                      (uint32_t)(sizeof watch_page_pool / sizeof watch_page_pool[0]));
    CHECK_EQ_U64(test, posting_watch_page_judge_sort(count), count);
    posting_watch_page_check_offsets(test, count);
}

static void posting_watch_page_run_range(ctest_t *test, uint32_t begin, uint32_t end) {
    posting_watch_page_open(test);
    for (uint32_t store = begin; store < end; store++) posting_watch_page_check_store(test, store);
}

static void posting_watch_page_t_stores_0_to_24(ctest_t *test) {
    posting_watch_page_run_range(test, 0u, 25u);
}

static void posting_watch_page_t_stores_25_to_49(ctest_t *test) {
    posting_watch_page_run_range(test, 25u, 50u);
}

static void posting_watch_page_t_stores_50_to_74(ctest_t *test) {
    posting_watch_page_run_range(test, 50u, 75u);
}

static void posting_watch_page_t_stores_75_to_99(ctest_t *test) {
    posting_watch_page_run_range(test, 75u, 100u);
}

static void posting_watch_page_t_stores_100_to_124(ctest_t *test) {
    posting_watch_page_run_range(test, 100u, 125u);
}

static void posting_watch_page_t_stores_125_to_149(ctest_t *test) {
    posting_watch_page_run_range(test, 125u, 150u);
}

static void posting_watch_page_t_stores_150_to_174(ctest_t *test) {
    posting_watch_page_run_range(test, 150u, 175u);
}

static void posting_watch_page_t_stores_175_to_199(ctest_t *test) {
    posting_watch_page_run_range(test, 175u, 200u);
}

static void posting_watch_page_t_stores_200_to_224(ctest_t *test) {
    posting_watch_page_run_range(test, 200u, 225u);
}

static void posting_watch_page_t_stores_225_to_249(ctest_t *test) {
    posting_watch_page_run_range(test, 225u, 250u);
}

static void posting_watch_page_t_stores_250_to_274(ctest_t *test) {
    posting_watch_page_run_range(test, 250u, 275u);
}

static void posting_watch_page_t_stores_275_to_299(ctest_t *test) {
    posting_watch_page_run_range(test, 275u, POSTING_WATCH_PAGE_STORES);
}

static void posting_watch_page_t_seam_store(ctest_t *test) {
    posting_watch_page_open(test);
    posting_watch_page_check_store(test, 4u);
}

static void posting_watch_page_t_last_key_store(ctest_t *test) {
    posting_watch_page_open(test);
    posting_watch_page_check_store(test, 3u);
}

static void posting_watch_page_check_slot_at(ctest_t *test, uint32_t offset, uint32_t slot, uint32_t count) {
    posting_watch_page_run(offset, 1u);
    posting_watch_page_require_row(test, offset, count);
    CHECK_EQ_U64(test, watch_page_scratch.order.pages.keys[offset % 41u].slot, slot);
}

static void posting_watch_page_t_equal_rank_store(ctest_t *test) {
    uint64_t seed = POSTING_WATCH_PAGE_SEED ^ (7u * POSTING_WATCH_PAGE_STEP);
    uint32_t count;
    posting_watch_page_open(test);
    posting_watch_page_clear();
    count = posting_watch_page_seed_equal(&seed);
    posting_watch_prepare(&watch_page_ctx);
    CHECK_EQ_U64(test, posting_watch_page_gather(&watch_page_ctx, watch_page_pool,
                                                 (uint32_t)(sizeof watch_page_pool / sizeof watch_page_pool[0])), count);
    CHECK_EQ_U64(test, posting_watch_page_judge_sort(count), count);
    posting_watch_page_check_slot_at(test, 0u, 0u, count);
    posting_watch_page_check_slot_at(test, 1u, 1u, count);
    posting_watch_page_check_slot_at(test, 40u, 40u, count);
    posting_watch_page_check_slot_at(test, 41u, 41u, count);
    posting_watch_page_check_slot_at(test, 42u, 42u, count);
    posting_watch_page_check_slot_at(test, count - 2u, count - 2u, count);
    posting_watch_page_check_slot_at(test, count - 1u, count - 1u, count);
}

static void posting_watch_page_seed_rank_mix(void) {
    static const int64_t DAYS[5] = {3, 1, 5, 2, 4};
    for (uint32_t number = 1u; number <= 5u; number++) {
        posting_watch_page_add_post(number, EDITORIAL_POST_DRAFT,
                                    POSTING_WATCH_PAGE_NOW_UTC + DAYS[number - 1u] * 86400,
                                    POSTING_VIEW_BENCH_BASE_US);
        (void)posting_watch_page_add_alert(number - 1u, POSTING_ALERT_WEEK_CHANGED, number, number);
    }
}

static void posting_watch_page_t_rank_order_store(ctest_t *test) {
    static const uint32_t EXPECTED[5] = {1u, 3u, 0u, 4u, 2u};
    posting_watch_page_open(test);
    posting_watch_page_clear();
    posting_watch_page_seed_rank_mix();
    posting_watch_prepare(&watch_page_ctx);
    CHECK_EQ_U64(test, posting_watch_page_gather(&watch_page_ctx, watch_page_pool,
                                                 (uint32_t)(sizeof watch_page_pool / sizeof watch_page_pool[0])), 5u);
    CHECK_EQ_U64(test, posting_watch_page_judge_sort(5u), 5u);
    for (uint32_t offset = 0u; offset < 5u; offset++) posting_watch_page_check_slot_at(test, offset, EXPECTED[offset], 5u);
}

static uint32_t posting_watch_page_seed_cost_store(void) {
    uint64_t state = 0x51a7b3c9d2e4f602ull;
    posting_watch_page_clear();
    posting_watch_page_seed_alerts(POSTING_WATCH_PAGE_FULL, &state);
    posting_watch_prepare(&watch_page_ctx);
    return posting_watch_page_gather(&watch_page_ctx, watch_page_pool,
                                     (uint32_t)(sizeof watch_page_pool / sizeof watch_page_pool[0]));
}

static void posting_watch_page_t_cost_full_store(ctest_t *test) {
    uint64_t first;
    uint64_t last;
    uint32_t count;
    posting_watch_page_open(test);
    count = posting_watch_page_seed_cost_store();
    CHECK_EQ_U64(test, count, 512u);
    watch_page_scratch.order.looked_at = 0u;
    posting_watch_page_run(0u, 16u);
    first = watch_page_scratch.order.looked_at;
    watch_page_scratch.order.looked_at = 0u;
    posting_watch_page_run(496u, 16u);
    last = watch_page_scratch.order.looked_at;
    CHECK_EQ_U64(test, first, 69280u);
    CHECK_EQ_U64(test, last, 360256u);
}

CTEST_SUITE("posting_watch_alerts_page",
            {"stores_0_to_24", posting_watch_page_t_stores_0_to_24},
            {"stores_25_to_49", posting_watch_page_t_stores_25_to_49},
            {"stores_50_to_74", posting_watch_page_t_stores_50_to_74},
            {"stores_75_to_99", posting_watch_page_t_stores_75_to_99},
            {"stores_100_to_124", posting_watch_page_t_stores_100_to_124},
            {"stores_125_to_149", posting_watch_page_t_stores_125_to_149},
            {"stores_150_to_174", posting_watch_page_t_stores_150_to_174},
            {"stores_175_to_199", posting_watch_page_t_stores_175_to_199},
            {"stores_200_to_224", posting_watch_page_t_stores_200_to_224},
            {"stores_225_to_249", posting_watch_page_t_stores_225_to_249},
            {"stores_250_to_274", posting_watch_page_t_stores_250_to_274},
            {"stores_275_to_299", posting_watch_page_t_stores_275_to_299},
            {"seam_store", posting_watch_page_t_seam_store},
            {"last_key_store", posting_watch_page_t_last_key_store},
            {"equal_rank_store", posting_watch_page_t_equal_rank_store},
            {"rank_order_store", posting_watch_page_t_rank_order_store},
            {"cost_full_store", posting_watch_page_t_cost_full_store})
