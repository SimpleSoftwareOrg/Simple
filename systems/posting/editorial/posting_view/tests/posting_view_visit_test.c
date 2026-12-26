#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/rows/rows.h"
#include "systems/posting/editorial/posting_columns/posting_columns.h"
#include "systems/posting/editorial/posting_view/posting_view_visit.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_show_kit.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_waiting_kit.h"

enum { VISIT_ALL = 40, VISIT_DRAFTS = 5 };

static const uint64_t visit_look_conn = 13835058055282163719u;

static posting_view_bench visit_bench;
static posting_view_scratch visit_scratch;

typedef struct visit_page {
    unsigned char bytes[ROWS_TAIL_MAX];
    uint32_t used;
    uint32_t visits;
} visit_page;

typedef struct visit_slice {
    uint8_t first[EDITORIAL_ID_BYTES];
    uint8_t last[EDITORIAL_ID_BYTES];
    uint32_t count;
    uint32_t offset;
    uint32_t total;
} visit_slice;

static visit_page visit_seen;

static posting_view_facts visit_facts(void) {
    return (posting_view_facts){.posts = posting_view_bench_posts(), .pubs = posting_view_bench_pubs(),
                                .drafting = posting_view_bench_drafting(), .alerts = posting_view_bench_alerts(),
                                .marks = posting_view_bench_marks(), .content = posting_view_bench_content(),
                                .follow = posting_view_bench_follow(), .rules = posting_view_bench_rules(),
                                .week_batch = posting_view_bench_week_batch(), .schedule = posting_view_bench_schedule(),
                                .messages = posting_view_bench_state(), .now_utc = POSTING_VIEW_SHOW_KIT_NOW};
}

static void visit_write(const rows_reply *reply, visit_page *page) {
    call_reply fixed = {.conn = visit_look_conn};
    page->visits += 1u;
    page->used = rows_prepare(reply, visit_look_conn, &fixed);
    if (page->used > sizeof page->bytes) page->used = 0u;
    rows_fill_asked(reply, &fixed, page->bytes);
}

static void visit_waiting(const posting_page_wait_source *source, const void *user) {
    const rows_reply reply = {.fill_data = posting_page_fill_wait, .subject = source, .table = &posting_columns_waiting_table};
    visit_page *const *page = user;
    visit_write(&reply, *page);
}

static void visit_show(const posting_page_show_source *source, const void *user) {
    const rows_reply reply = {.fill_data = posting_page_fill_show, .subject = source, .table = &posting_columns_show_table};
    visit_page *const *page = user;
    visit_write(&reply, *page);
}

static bool visit_reply(const editorial_posting_answered *answer, const unsigned char **tail, uint32_t *bytes) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (posting_view_bench_render(&visit_bench, answer, NULL, 0u) != EVTEST_OK) return false;
    if (evtest_output_count(&visit_bench.kit.bench) != 1u) return false;
    if (!evtest_output(&visit_bench.kit.bench, 0u, &head, &payload)) return false;
    if (head.kind != EDITORIAL_CALL_REPLY || head.len <= CALL_REPLY_BYTES) return false;
    *tail = payload + CALL_REPLY_BYTES;
    *bytes = head.len - CALL_REPLY_BYTES;
    return true;
}

static editorial_posting_answered visit_answer(uint8_t action) {
    return (editorial_posting_answered){.call = {.ticket = {.conn = visit_look_conn, .person = 1u, .caller = 1u},
                                                 .address = {.system = 1u, .slot = 1u}},
                                        .action = action, .outcome = 1u};
}

static void visit_check(ctest_t *test, const editorial_posting_answered *answer) {
    const unsigned char *tail = NULL;
    uint32_t bytes = 0u;
    const bool is_answered = visit_reply(answer, &tail, &bytes);
    CHECK_EQ_U64(test, visit_seen.visits, 1u);
    CHECK(test, is_answered);
    if (!is_answered) return;
    CHECK(test, bytes > 100u);
    CHECK_EQ_MEM(test, visit_seen.bytes, visit_seen.used, tail, bytes);
}

static void visit_check_waiting(ctest_t *test) {
    const posting_view_facts facts = visit_facts();
    const editorial_posting_answered answer = visit_answer(POSTING_TOOL_WAITING);
    visit_page *page = &visit_seen;
    const posting_view_waiting_ask ask = {.visit = visit_waiting, .user = &page, .rows = VISIT_ALL};
    memset(&visit_seen, 0, sizeof visit_seen);
    memset(&visit_scratch, 0x5a, sizeof visit_scratch);
    posting_view_visit_waiting(&facts, &visit_scratch, &ask);
    visit_check(test, &answer);
}

static void visit_waiting_is_the_answer(ctest_t *test) {
    CHECK(test, posting_view_wait_kit_open(&visit_bench));
    posting_view_wait_kit_text_row(1u, POSTING_VIEW_GROUP_PICTURES);
    posting_view_wait_kit_text_row(2u, POSTING_VIEW_GROUP_DRAFTS);
    posting_view_wait_kit_text_row(3u, POSTING_VIEW_GROUP_STALE);
    posting_view_wait_kit_state_row(4u, POSTING_VIEW_GROUP_NO_TIME);
    visit_check_waiting(test);
    CHECK(test, posting_view_wait_kit_open(&visit_bench));
    posting_view_wait_kit_seed_stopped(1u, POSTING_VIEW_WAIT_KIT_STOP_HALTED);
    visit_check_waiting(test);
}

static void visit_waiting_plans(ctest_t *test) {
    for (uint32_t kind = POSTING_VIEW_WAIT_KIT_PLAN_TIME; kind <= POSTING_VIEW_WAIT_KIT_PLAN_NO_TIME; kind++) {
        CHECK(test, posting_view_wait_kit_open(&visit_bench));
        posting_view_wait_kit_seed_plan((posting_view_wait_kit_plan)kind);
        visit_check_waiting(test);
    }
}

static void visit_note(const posting_page_wait_source *source, const void *user) {
    visit_slice *const *place = user;
    visit_slice *slice = *place;
    slice->count = source->chosen_count;
    slice->offset = (uint32_t)source->offset;
    slice->total = (uint32_t)source->total;
    if (source->chosen_count == 0u) return;
    memcpy(slice->first, source->chosen[0].item_id, EDITORIAL_ID_BYTES);
    memcpy(slice->last, source->chosen[source->chosen_count - 1u].item_id, EDITORIAL_ID_BYTES);
}

static visit_slice visit_two_after(const uint8_t *after) {
    const posting_view_facts facts = visit_facts();
    visit_slice slice = {0};
    visit_slice *place = &slice;
    const posting_view_waiting_ask ask = {.after = after, .visit = visit_note, .user = &place, .rows = 2u};
    posting_view_visit_waiting(&facts, &visit_scratch, &ask);
    return slice;
}

static void visit_seed_drafts(ctest_t *test) {
    CHECK(test, posting_view_wait_kit_open(&visit_bench));
    for (uint32_t number = 1u; number <= VISIT_DRAFTS; number++) {
        posting_view_wait_kit_post(number, 1u, EDITORIAL_POST_DRAFT, (int64_t)number * POSTING_VIEW_WAIT_KIT_DAY);
    }
}

static void visit_pages_follow(ctest_t *test) {
    static const uint32_t counts[] = {2u, 2u, 1u, 2u};
    static const uint32_t offsets[] = {0u, 2u, 4u, 0u};
    const uint8_t *after = NULL;
    uint8_t last[EDITORIAL_ID_BYTES];
    visit_slice slice;
    uint8_t want[EDITORIAL_ID_BYTES];
    visit_seed_drafts(test);
    for (uint32_t index = 0u; index < 4u; index++) {
        slice = visit_two_after(after);
        CHECK_EQ_U64(test, slice.count, counts[index]);
        CHECK_EQ_U64(test, slice.total, VISIT_DRAFTS);
        CHECK_EQ_U64(test, slice.offset, offsets[index]);
        posting_view_bench_id(want, 0x10u, offsets[index] + 1u);
        CHECK_EQ_MEM(test, slice.first, sizeof slice.first, want, sizeof want);
        memcpy(last, slice.last, sizeof last);
        after = last;
    }
}

static void visit_unknown_place(ctest_t *test) {
    uint8_t unknown[EDITORIAL_ID_BYTES];
    uint8_t want[EDITORIAL_ID_BYTES];
    visit_slice slice;
    visit_seed_drafts(test);
    posting_view_bench_id(unknown, 0x10u, 99u);
    posting_view_bench_id(want, 0x10u, 1u);
    slice = visit_two_after(unknown);
    CHECK_EQ_U64(test, slice.offset, 0u);
    CHECK_EQ_U64(test, slice.count, 2u);
    CHECK_EQ_MEM(test, slice.first, sizeof slice.first, want, sizeof want);
}

static void visit_check_show(ctest_t *test, uint32_t number) {
    const posting_view_facts facts = visit_facts();
    editorial_posting_answered answer = visit_answer(POSTING_TOOL_SHOW);
    visit_page *page = &visit_seen;
    posting_view_show_ask ask = {.post_id = answer.post_id, .visit = visit_show, .user = &page};
    answer.has_blob = 1u;
    posting_view_bench_id(answer.post_id, 0x10u, number);
    memset(&visit_seen, 0, sizeof visit_seen);
    memset(&visit_scratch, 0x5a, sizeof visit_scratch);
    CHECK(test, posting_view_visit_show(&facts, &visit_scratch, &ask));
    visit_check(test, &answer);
}

static void visit_show_is_the_answer(ctest_t *test) {
    CHECK(test, posting_view_show_kit_open(&visit_bench));
    for (uint32_t which = SHOW_KIT_DRAFT_READY; which < SHOW_KIT_COUNT; which++) {
        if (which == SHOW_KIT_UNKNOWN_ID) continue;
        posting_view_show_kit_again(&visit_bench);
        posting_view_show_kit_seed((posting_view_show_kit_case)which);
        visit_check_show(test, POSTING_VIEW_SHOW_KIT_POST);
    }
}

static void visit_show_plans(ctest_t *test) {
    for (uint32_t kind = POSTING_VIEW_WAIT_KIT_PLAN_TIME; kind <= POSTING_VIEW_WAIT_KIT_PLAN_NO_TIME; kind++) {
        CHECK(test, posting_view_wait_kit_open(&visit_bench));
        posting_view_wait_kit_seed_plan((posting_view_wait_kit_plan)kind);
        visit_check_show(test, 1u);
    }
}

static void visit_unknown_post(ctest_t *test) {
    const posting_view_facts facts = visit_facts();
    uint8_t post_id[EDITORIAL_ID_BYTES];
    visit_page *page = &visit_seen;
    posting_view_show_ask ask = {.post_id = post_id, .visit = visit_show, .user = &page};
    CHECK(test, posting_view_show_kit_open(&visit_bench));
    posting_view_show_kit_seed(SHOW_KIT_DRAFT_READY);
    memset(&visit_seen, 0, sizeof visit_seen);
    posting_view_bench_id(post_id, 0x10u, 99u);
    CHECK(test, !posting_view_visit_show(&facts, &visit_scratch, &ask));
    CHECK_EQ_U64(test, visit_seen.visits, 0u);
}

CTEST_SUITE("posting_view_visit",
            {"visit_waiting_is_the_answer", visit_waiting_is_the_answer},
            {"visit_waiting_plans", visit_waiting_plans},
            {"visit_pages_follow", visit_pages_follow},
            {"visit_unknown_place", visit_unknown_place},
            {"visit_show_is_the_answer", visit_show_is_the_answer},
            {"visit_show_plans", visit_show_plans},
            {"visit_unknown_post", visit_unknown_post})
