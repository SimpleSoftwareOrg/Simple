#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/rows/rows.h"
#include "systems/posting/editorial/posting_columns/posting_columns.h"
#include "systems/posting/editorial/posting_view/src/posting_view_internal.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_show_kit.h"
#include "systems/posting/editorial/posting_view/tests/posting_view_waiting_kit.h"
#include "systems/posting/shared/posting_approval/posting_approval.h"

enum {
    PV_NOT_SENT_COUNT = 18,
    PV_NOT_SENT_HEX = 32
};

static const uint64_t pv_not_sent_look_conn = 13835058055282163719u;
static posting_view_bench pv_not_sent_bench;
static posting_view_order pv_not_sent_order;
static char pv_not_sent_digits[ROWS_DIGITS_BYTES];
static char pv_not_sent_unread[ROWS_DIGITS_BYTES];
static char pv_not_sent_room[1024];

static posting_view_facts pv_not_sent_facts(int64_t now_utc) {
    return (posting_view_facts){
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
        .order = &pv_not_sent_order,
        .now_utc = now_utc};
}

typedef struct pv_not_sent_seed {
    uint32_t num;
    uint32_t pub_rev;
    int64_t start_after_s;
    uint8_t post_state;
    uint8_t pub_state;
    uint8_t pub_channel;
    uint8_t reserved[5];
} pv_not_sent_seed;

static publications_record *pv_not_sent_seed_spec(const pv_not_sent_seed *spec) {
    publications_book *pubs = posting_view_bench_pubs();
    publications_record *rec;
    uint32_t slot;
    posting_view_wait_kit_channel(1u, "news", 1u, 0u);
    posting_view_wait_kit_post(spec->num, 1u, spec->post_state, spec->start_after_s);
    posting_view_wait_kit_pub(spec->num, spec->pub_channel, spec->pub_state, 0u);
    slot = pubs->count - 1u;
    rec = &pubs->records[slot];
    rec->revision = spec->pub_rev;
    rec->actor = EDITORIAL_PUB_ACTOR_PERSON;
    (void)publications_key(rec->post_id, rec->revision, rec->channel, rec->pub_id);
    (void)posting_pub_index_insert(pubs->index, rec->pub_id, slot);
    return rec;
}

static publications_record *pv_not_sent_seed_one(uint32_t num, uint8_t post_state, uint8_t pub_state,
                                                 int64_t start_after_s) {
    const pv_not_sent_seed spec = {
        .num = num, .pub_rev = 1u, .start_after_s = start_after_s,
        .post_state = post_state, .pub_state = pub_state, .pub_channel = 1u};
    return pv_not_sent_seed_spec(&spec);
}

static void pv_not_sent_t_post_states(ctest_t *test) {
    static const uint8_t states[6] = {
        EDITORIAL_POST_DRAFT, EDITORIAL_POST_STALE_STATE, EDITORIAL_POST_APPROVED_STATE,
        EDITORIAL_POST_SCHEDULED_STATE, EDITORIAL_POST_REJECTED_STATE, EDITORIAL_POST_WITHDRAWN_STATE};
    static const bool want[6] = {false, false, true, true, false, false};
    for (uint32_t idx = 0u; idx < 6u; idx++) {
        posting_view_facts facts;
        CHECK(test, posting_view_wait_kit_open(&pv_not_sent_bench));
        (void)pv_not_sent_seed_one(1u, states[idx], EDITORIAL_PUB_FAILED_STATE, POSTING_VIEW_WAIT_KIT_DAY);
        facts = pv_not_sent_facts(POSTING_VIEW_WAIT_KIT_NOW);
        CHECK_EQ_I64(test, posting_facts_not_sent(&facts, &facts.posts->entries[0]) ? 1 : 0, want[idx] ? 1 : 0);
    }
}

static void pv_not_sent_t_pub_states(ctest_t *test) {
    static const uint8_t states[6] = {
        EDITORIAL_PUB_DUE_STATE, EDITORIAL_PUB_IN_FLIGHT_STATE, EDITORIAL_PUB_LIVE_STATE,
        EDITORIAL_PUB_FAILED_STATE, EDITORIAL_PUB_UNKNOWN_STATE, EDITORIAL_PUB_WAITS_PERSON_STATE};
    for (uint32_t idx = 0u; idx < 6u; idx++) {
        posting_view_facts facts;
        bool expect = states[idx] == EDITORIAL_PUB_FAILED_STATE;
        CHECK(test, posting_view_wait_kit_open(&pv_not_sent_bench));
        (void)pv_not_sent_seed_one(1u, EDITORIAL_POST_SCHEDULED_STATE, states[idx], POSTING_VIEW_WAIT_KIT_DAY);
        facts = pv_not_sent_facts(POSTING_VIEW_WAIT_KIT_NOW);
        CHECK_EQ_I64(test, posting_facts_not_sent(&facts, &facts.posts->entries[0]) ? 1 : 0, expect ? 1 : 0);
    }
}

static void pv_not_sent_t_null_and_mismatch(ctest_t *test) {
    posting_view_facts facts;
    const pv_not_sent_seed rev_spec = {
        .num = 1u, .pub_rev = 2u, .start_after_s = POSTING_VIEW_WAIT_KIT_DAY,
        .post_state = EDITORIAL_POST_SCHEDULED_STATE, .pub_state = EDITORIAL_PUB_FAILED_STATE, .pub_channel = 1u};
    const pv_not_sent_seed ch_spec = {
        .num = 1u, .pub_rev = 1u, .start_after_s = POSTING_VIEW_WAIT_KIT_DAY,
        .post_state = EDITORIAL_POST_SCHEDULED_STATE, .pub_state = EDITORIAL_PUB_FAILED_STATE, .pub_channel = 2u};
    CHECK(test, posting_view_wait_kit_open(&pv_not_sent_bench));
    (void)pv_not_sent_seed_spec(&rev_spec);
    facts = pv_not_sent_facts(POSTING_VIEW_WAIT_KIT_NOW);
    CHECK(test, !posting_facts_not_sent(NULL, &facts.posts->entries[0]));
    CHECK(test, !posting_facts_not_sent(&facts, NULL));
    CHECK(test, !posting_facts_not_sent(&facts, &facts.posts->entries[0]));
    facts.pubs = NULL;
    CHECK(test, !posting_facts_not_sent(&facts, &facts.posts->entries[0]));
    CHECK(test, posting_view_wait_kit_open(&pv_not_sent_bench));
    (void)pv_not_sent_seed_spec(&ch_spec);
    facts = pv_not_sent_facts(POSTING_VIEW_WAIT_KIT_NOW);
    CHECK(test, !posting_facts_not_sent(&facts, &facts.posts->entries[0]));
    CHECK(test, posting_view_wait_kit_open(&pv_not_sent_bench));
    posting_view_wait_kit_post(1u, 1u, EDITORIAL_POST_SCHEDULED_STATE, POSTING_VIEW_WAIT_KIT_DAY);
    facts = pv_not_sent_facts(POSTING_VIEW_WAIT_KIT_NOW);
    CHECK(test, !posting_facts_not_sent(&facts, &facts.posts->entries[0]));
}

static void pv_not_sent_t_event_timing_and_status(ctest_t *test) {
    posting_view_facts facts;
    CHECK(test, posting_view_wait_kit_open(&pv_not_sent_bench));
    (void)pv_not_sent_seed_one(1u, EDITORIAL_POST_SCHEDULED_STATE, EDITORIAL_PUB_FAILED_STATE, -60);
    facts = pv_not_sent_facts(POSTING_VIEW_WAIT_KIT_NOW);
    CHECK(test, !posting_facts_not_sent(&facts, &facts.posts->entries[0]));
    CHECK(test, posting_view_wait_kit_open(&pv_not_sent_bench));
    (void)pv_not_sent_seed_one(1u, EDITORIAL_POST_SCHEDULED_STATE, EDITORIAL_PUB_FAILED_STATE, -7200);
    posting_view_wait_kit_event(1u, -7200, "Ended");
    facts = pv_not_sent_facts(POSTING_VIEW_WAIT_KIT_NOW);
    CHECK(test, !posting_facts_not_sent(&facts, &facts.posts->entries[0]));
    CHECK(test, posting_view_wait_kit_open(&pv_not_sent_bench));
    (void)pv_not_sent_seed_one(1u, EDITORIAL_POST_SCHEDULED_STATE, EDITORIAL_PUB_FAILED_STATE,
                               POSTING_VIEW_WAIT_KIT_DAY);
    posting_approval_mark_no_event(posting_view_bench_posts()->entries[0].event_id);
    facts = pv_not_sent_facts(POSTING_VIEW_WAIT_KIT_NOW);
    CHECK(test, posting_facts_not_sent(&facts, &facts.posts->entries[0]));
}

static void pv_not_sent_t_hidden_and_removed_event(ctest_t *test) {
    posting_view_facts facts;
    posting_content_event *event;
    CHECK(test, posting_view_wait_kit_open(&pv_not_sent_bench));
    (void)pv_not_sent_seed_one(1u, EDITORIAL_POST_SCHEDULED_STATE, EDITORIAL_PUB_FAILED_STATE,
                               POSTING_VIEW_WAIT_KIT_DAY);
    posting_view_wait_kit_event(1u, POSTING_VIEW_WAIT_KIT_DAY, "Hidden");
    event = &posting_view_bench_content()->events[1];
    event->status = 4u;
    facts = pv_not_sent_facts(POSTING_VIEW_WAIT_KIT_NOW);
    CHECK(test, posting_facts_not_sent(&facts, &facts.posts->entries[0]));
    event->used = 0u;
    event->has_core = 0u;
    CHECK(test, posting_facts_not_sent(&facts, &facts.posts->entries[0]));
}

static void pv_not_sent_t_failed_group_takes_precedence(ctest_t *test) {
    publications_record *rec;
    posting_view_facts facts;
    CHECK(test, posting_view_wait_kit_open(&pv_not_sent_bench));
    rec = pv_not_sent_seed_one(1u, EDITORIAL_POST_SCHEDULED_STATE, EDITORIAL_PUB_FAILED_STATE,
                               POSTING_VIEW_WAIT_KIT_DAY);
    rec->actor = EDITORIAL_PUB_ACTOR_SYSTEM;
    facts = pv_not_sent_facts(POSTING_VIEW_WAIT_KIT_NOW);
    posting_view_note_waiting(&facts);
    CHECK_EQ_U64(test, facts.order->pub_waits[0], POSTING_VIEW_GROUP_FAILED);
    CHECK_EQ_U64(test, facts.order->post_waits[0], POSTING_VIEW_GROUP_NONE);
}

static bool pv_not_sent_render_all(ctest_t *test) {
    editorial_posting_answered answer = {
        .call = {.ticket = {.conn = 1u, .person = 1u, .caller = 1u},
                 .address = {.system = 1u, .slot = 1u}},
        .action = POSTING_TOOL_WAITING_ALL,
        .outcome = 1u};
    CHECK_EQ_I64(test, posting_view_bench_render(&pv_not_sent_bench, &answer, NULL, 0u), EVTEST_OK);
    return true;
}

static void pv_not_sent_t_group_counts_zero_one_three(ctest_t *test) {
    char expected[160];
    char hex[PV_NOT_SENT_HEX + 1u];
    uint8_t oldest[EDITORIAL_ID_BYTES];
    CHECK(test, posting_view_wait_kit_open(&pv_not_sent_bench));
    CHECK(test, pv_not_sent_render_all(test));
    CHECK(test, strstr(pv_not_sent_bench.rendered, "posts_not_sent count=0 oldest_age_s=0 action=none\n") != NULL);
    (void)pv_not_sent_seed_one(2u, EDITORIAL_POST_SCHEDULED_STATE, EDITORIAL_PUB_FAILED_STATE,
                               POSTING_VIEW_WAIT_KIT_DAY);
    posting_view_bench_posts()->entries[0].updated_us = POSTING_VIEW_WAIT_KIT_NOW * 1000000LL - 10000000LL;
    CHECK(test, pv_not_sent_render_all(test));
    posting_view_bench_id(oldest, 0x10u, 2u);
    posting_view_bench_hex(oldest, EDITORIAL_ID_BYTES, hex);
    (void)snprintf(expected, sizeof expected, "posts_not_sent count=1 oldest_age_s=10 action=show post_id=%s\n", hex);
    CHECK(test, strstr(pv_not_sent_bench.rendered, expected) != NULL);
    (void)pv_not_sent_seed_one(3u, EDITORIAL_POST_SCHEDULED_STATE, EDITORIAL_PUB_FAILED_STATE,
                               POSTING_VIEW_WAIT_KIT_DAY);
    posting_view_bench_posts()->entries[1].updated_us = POSTING_VIEW_WAIT_KIT_NOW * 1000000LL - 30000000LL;
    (void)pv_not_sent_seed_one(1u, EDITORIAL_POST_SCHEDULED_STATE, EDITORIAL_PUB_FAILED_STATE,
                               POSTING_VIEW_WAIT_KIT_DAY);
    posting_view_bench_posts()->entries[2].updated_us = POSTING_VIEW_WAIT_KIT_NOW * 1000000LL - 30000000LL;
    CHECK(test, pv_not_sent_render_all(test));
    posting_view_bench_id(oldest, 0x10u, 1u);
    posting_view_bench_hex(oldest, EDITORIAL_ID_BYTES, hex);
    (void)snprintf(expected, sizeof expected, "posts_not_sent count=3 oldest_age_s=30 action=show post_id=%s\n", hex);
    CHECK(test, strstr(pv_not_sent_bench.rendered, expected) != NULL);
}

static uint32_t pv_not_sent_count_rows(const char *text) {
    uint32_t rows = 0u;
    const char *cursor = text;
    while (*cursor != '\0') {
        const char *end = strchr(cursor, '\n');
        if (strncmp(cursor, "post ", 5u) == 0) rows += 1u;
        if (end == NULL) break;
        cursor = end + 1u;
    }
    return rows;
}

static void pv_not_sent_t_full_page_and_cursor(ctest_t *test) {
    uint32_t first_rows;
    uint32_t second_rows;
    char more_needle[32];
    CHECK(test, posting_view_wait_kit_open(&pv_not_sent_bench));
    for (uint32_t num = 1u; num <= PV_NOT_SENT_COUNT; num++) {
        (void)pv_not_sent_seed_one(num, EDITORIAL_POST_SCHEDULED_STATE, EDITORIAL_PUB_FAILED_STATE,
                                   POSTING_VIEW_WAIT_KIT_DAY * (int64_t)num);
    }
    CHECK(test, posting_view_wait_kit_render(&pv_not_sent_bench, 0u, 16u));
    CHECK(test, strstr(pv_not_sent_bench.rendered, "waiting: 18\n") != NULL);
    first_rows = pv_not_sent_count_rows(pv_not_sent_bench.rendered);
    CHECK(test, first_rows > 0u && first_rows < PV_NOT_SENT_COUNT);
    (void)snprintf(more_needle, sizeof more_needle, "more=%u offset=%u",
                   (unsigned)(PV_NOT_SENT_COUNT - first_rows), (unsigned)first_rows);
    CHECK(test, strstr(pv_not_sent_bench.rendered, more_needle) != NULL);
    CHECK(test, posting_view_wait_kit_render(&pv_not_sent_bench, first_rows, 16u));
    second_rows = pv_not_sent_count_rows(pv_not_sent_bench.rendered);
    CHECK_EQ_U64(test, first_rows + second_rows, PV_NOT_SENT_COUNT);
    CHECK(test, strstr(pv_not_sent_bench.rendered, "more=") == NULL);
}

static bool pv_not_sent_show_data(ctest_t *test, rows_data *out_data, const unsigned char **tail,
                                  uint32_t *tail_bytes) {
    editorial_posting_answered answer = {
        .call = {.ticket = {.conn = pv_not_sent_look_conn, .person = 1u, .caller = 1u},
                 .address = {.system = 1u, .slot = 1u}},
        .action = POSTING_TOOL_SHOW,
        .outcome = 1u};
    uint32_t count;
    posting_view_bench_id(answer.post_id, 0x10u, 1u);
    CHECK_EQ_I64(test, posting_view_bench_render(&pv_not_sent_bench, &answer, NULL, 0u), EVTEST_OK);
    count = evtest_output_count(&pv_not_sent_bench.kit.bench);
    for (uint32_t idx = 0u; idx < count; idx++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (!evtest_output(&pv_not_sent_bench.kit.bench, idx, &head, &payload)) return false;
        if (head.kind != EDITORIAL_CALL_REPLY || head.len <= CALL_REPLY_BYTES) continue;
        *tail = payload + CALL_REPLY_BYTES;
        *tail_bytes = head.len - CALL_REPLY_BYTES;
        return rows_data_open(out_data, *tail, *tail_bytes, &posting_columns_show_table);
    }
    return false;
}

static void pv_not_sent_t_show_page_step_and_mark(ctest_t *test) {
    const unsigned char *tail = NULL;
    uint32_t tail_bytes = 0u;
    rows_data data;
    rows_place place = {0};
    core_str_t needs;
    core_str_t step_words;
    core_str_t can_approve;
    core_str_t unread;
    static const char want_needs[] = "a person reported that it was not posted";
    static const char want[] = "withdraw it, call edit, approve it and schedule it again; or only withdraw it";
    CHECK(test, posting_view_wait_kit_open(&pv_not_sent_bench));
    (void)pv_not_sent_seed_one(1u, EDITORIAL_POST_SCHEDULED_STATE, EDITORIAL_PUB_FAILED_STATE,
                               POSTING_VIEW_WAIT_KIT_DAY);
    posting_view_wait_kit_event(1u, POSTING_VIEW_WAIT_KIT_DAY, "Show Event");
    CHECK(test, pv_not_sent_show_data(test, &data, &tail, &tail_bytes));
    CHECK(test, rows_data_next(&data, &place));
    needs = rows_data_text(&data, place, core_str_from_cstr("needs"), pv_not_sent_digits);
    step_words = rows_data_text(&data, place, core_str_from_cstr("step"), pv_not_sent_digits);
    can_approve = rows_data_text(&data, place, core_str_from_cstr("can_approve"), pv_not_sent_digits);
    unread = rows_data_text(&data, place, core_str_from_cstr("unread"), pv_not_sent_unread);
    CHECK_EQ_MEM(test, needs.ptr, needs.len, want_needs, strlen(want_needs));
    CHECK_EQ_MEM(test, step_words.ptr, step_words.len, want, strlen(want));
    CHECK_EQ_MEM(test, can_approve.ptr, can_approve.len, "0", 1u);
    CHECK_EQ_MEM(test, unread.ptr, unread.len, "0", 1u);
}

static void pv_not_sent_seed_schedule_again(uint32_t rev) {
    schedule_state *sched = posting_view_bench_schedule();
    editorial_post_approved app = {.revision = rev, .person = 1u};
    editorial_post_scheduled first = {.revision = rev, .channel = 1u, .due_utc = POSTING_VIEW_WAIT_KIT_NOW + 300};
    editorial_post_scheduled again = {.revision = rev, .channel = 1u, .due_utc = POSTING_VIEW_WAIT_KIT_NOW + 600};
    editorial_pub_due due = {.revision = rev, .channel = 1u, .mode = EDITORIAL_MODE_API,
                             .due_utc = first.due_utc};
    schedule_missed_item miss = {.revision = rev, .channel = 1u, .due_utc = first.due_utc};
    ev_head head_app = {.len = sizeof app, .kind = EDITORIAL_POST_APPROVED, .seq = 1u};
    ev_head head_first = {.len = sizeof first, .kind = EDITORIAL_POST_SCHEDULED, .seq = 2u};
    ev_head head_due = {.len = sizeof due, .kind = EDITORIAL_PUB_DUE, .seq = 3u};
    ev_head head_again = {.len = sizeof again, .kind = EDITORIAL_POST_SCHEDULED, .seq = 4u};
    schedule_init(sched);
    posting_view_bench_id(app.post_id, 0x10u, 1u);
    posting_view_bench_id(first.post_id, 0x10u, 1u);
    posting_view_bench_id(again.post_id, 0x10u, 1u);
    posting_view_bench_id(due.post_id, 0x10u, 1u);
    posting_view_bench_id(miss.post_id, 0x10u, 1u);
    (void)publications_key(due.post_id, rev, 1u, due.pub_id);
    (void)schedule_fold(sched, &head_app, &app);
    (void)schedule_fold(sched, &head_first, &first);
    (void)schedule_fold(sched, &head_due, &due);
    (void)schedule_mark_missed(sched, &miss);
    (void)schedule_fold(sched, &head_again, &again);
}

static void pv_not_sent_seed_refused(void) {
    publications_record *rec = pv_not_sent_seed_one(1u, EDITORIAL_POST_SCHEDULED_STATE,
                                                    EDITORIAL_PUB_FAILED_STATE, POSTING_VIEW_WAIT_KIT_DAY);
    rec->actor = EDITORIAL_PUB_ACTOR_SYSTEM;
    posting_view_bench_posts()->entries[0].due_utc = POSTING_VIEW_WAIT_KIT_NOW + 600;
    rec->due_utc = POSTING_VIEW_WAIT_KIT_NOW + 300;
    posting_view_wait_kit_alert(1u, POSTING_ALERT_PUB_ATTENTION, 1u, POSTING_ALERT_REASON_CHANGE_REFUSED);
    memcpy(posting_view_bench_alerts()->records[1].subject, rec->pub_id, EDITORIAL_ID_BYTES);
}

static void pv_not_sent_t_rescheduled_neighbours(ctest_t *test) {
    publications_record *rec;
    posting_view_facts facts;
    CHECK(test, posting_view_wait_kit_open(&pv_not_sent_bench));
    rec = pv_not_sent_seed_one(1u, EDITORIAL_POST_SCHEDULED_STATE, EDITORIAL_PUB_FAILED_STATE,
                               POSTING_VIEW_WAIT_KIT_DAY);
    posting_view_bench_posts()->entries[0].due_utc = POSTING_VIEW_WAIT_KIT_NOW + 600;
    rec->due_utc = POSTING_VIEW_WAIT_KIT_NOW + 300;
    pv_not_sent_seed_schedule_again(1u);
    facts = pv_not_sent_facts(POSTING_VIEW_WAIT_KIT_NOW);
    posting_view_note_waiting(&facts);
    CHECK(test, posting_facts_leaves_again(&facts, &facts.posts->entries[0]));
    CHECK(test, !posting_facts_not_sent(&facts, &facts.posts->entries[0]));
    CHECK_EQ_U64(test, facts.order->post_waits[0], POSTING_VIEW_GROUP_NONE);
    CHECK(test, posting_view_wait_kit_open(&pv_not_sent_bench));
    pv_not_sent_seed_refused();
    facts = pv_not_sent_facts(POSTING_VIEW_WAIT_KIT_NOW);
    posting_view_note_waiting(&facts);
    CHECK(test, posting_facts_not_sent(&facts, &facts.posts->entries[0]));
    CHECK_EQ_U64(test, facts.order->post_waits[0], POSTING_VIEW_GROUP_NOT_SENT);
    CHECK(test, posting_view_wait_kit_open(&pv_not_sent_bench));
    rec = pv_not_sent_seed_one(1u, EDITORIAL_POST_SCHEDULED_STATE, EDITORIAL_PUB_FAILED_STATE,
                               POSTING_VIEW_WAIT_KIT_DAY);
    posting_view_bench_posts()->entries[0].due_utc = POSTING_VIEW_WAIT_KIT_NOW + 300;
    rec->due_utc = POSTING_VIEW_WAIT_KIT_NOW + 300;
    facts = pv_not_sent_facts(POSTING_VIEW_WAIT_KIT_NOW);
    posting_view_note_waiting(&facts);
    CHECK(test, posting_facts_not_sent(&facts, &facts.posts->entries[0]));
    CHECK_EQ_U64(test, facts.order->post_waits[0], POSTING_VIEW_GROUP_NOT_SENT);
}

static void pv_not_sent_t_refused_closed_alert(ctest_t *test) {
    posting_view_facts facts;
    publications_record *rec;
    posting_view_buf buf = {.data = pv_not_sent_room, .cap = sizeof pv_not_sent_room - 1u};
    posting_order_key item = {.kind = POSTING_VIEW_ROW_POST, .slot = 0u};
    posting_when_plan plan = {0};
    CHECK(test, posting_view_wait_kit_open(&pv_not_sent_bench));
    rec = pv_not_sent_seed_one(1u, EDITORIAL_POST_SCHEDULED_STATE, EDITORIAL_PUB_FAILED_STATE,
                               POSTING_VIEW_WAIT_KIT_DAY);
    rec->actor = EDITORIAL_PUB_ACTOR_PERSON;
    posting_view_bench_posts()->entries[0].due_utc = POSTING_VIEW_WAIT_KIT_NOW + 600;
    rec->due_utc = POSTING_VIEW_WAIT_KIT_NOW + 300;
    facts = pv_not_sent_facts(POSTING_VIEW_WAIT_KIT_NOW);
    posting_view_note_waiting(&facts);
    CHECK(test, posting_facts_not_sent(&facts, &facts.posts->entries[0]));
    CHECK_EQ_U64(test, facts.order->post_waits[0], POSTING_VIEW_GROUP_NOT_SENT);
    memset(pv_not_sent_room, 0, sizeof pv_not_sent_room);
    posting_view_fill_wait_row(&facts, &item, &plan, &buf);
    CHECK(test, strstr(pv_not_sent_room, "a person reported that it was not posted") != NULL);
    CHECK(test, strstr(pv_not_sent_room, "action=withdraw") != NULL);
}

static void pv_not_sent_check_fired_modes(ctest_t *test, const posting_view_facts *facts,
                                          schedule_state *sched) {
    static const uint8_t fired_vals[4] = {
        SCHEDULE_NOT_FIRED, SCHEDULE_FIRED, SCHEDULE_FIRED_AGAIN, SCHEDULE_KEPT_BACK};
    static const int64_t want_fired[4] = {0, 0, 1, 0};
    for (uint32_t idx = 0u; idx < 4u; idx++) {
        sched->entries[0].fired = fired_vals[idx];
        sched->entries[0].missed = 0u;
        CHECK_EQ_I64(test, posting_facts_leaves_again(facts, &facts->posts->entries[0]) ? 1 : 0,
                     want_fired[idx]);
    }
}

static void pv_not_sent_t_leaves_again_edges(ctest_t *test) {
    posting_view_facts facts;
    schedule_state *sched = posting_view_bench_schedule();
    CHECK(test, posting_view_wait_kit_open(&pv_not_sent_bench));
    (void)pv_not_sent_seed_one(1u, EDITORIAL_POST_SCHEDULED_STATE, EDITORIAL_PUB_FAILED_STATE,
                               POSTING_VIEW_WAIT_KIT_DAY);
    facts = pv_not_sent_facts(POSTING_VIEW_WAIT_KIT_NOW);
    CHECK(test, !posting_facts_leaves_again(NULL, &facts.posts->entries[0]));
    CHECK(test, !posting_facts_leaves_again(&facts, NULL));
    facts.schedule = NULL;
    CHECK(test, !posting_facts_leaves_again(&facts, &facts.posts->entries[0]));
    facts.schedule = sched;
    pv_not_sent_seed_schedule_again(1u);
    pv_not_sent_check_fired_modes(test, &facts, sched);
    sched->entries[0].fired = SCHEDULE_FIRED_AGAIN;
    sched->entries[0].missed = 1u;
    CHECK(test, !posting_facts_leaves_again(&facts, &facts.posts->entries[0]));
    sched->entries[0].missed = 2u;
    CHECK(test, !posting_facts_leaves_again(&facts, &facts.posts->entries[0]));
    sched->entries[0].missed = 0u;
    sched->entries[0].revision = 0u;
    CHECK(test, !posting_facts_leaves_again(&facts, &facts.posts->entries[0]));
}

static void pv_not_sent_t_show_page_case_b(ctest_t *test) {
    const unsigned char *tail = NULL;
    uint32_t tail_bytes = 0u;
    rows_data data;
    rows_place place = {0};
    core_str_t step_words;
    core_str_t can_approve;
    static const char want[] =
        "delete it there by hand and call withdraw, then do what its answer says,"
        " then edit, approve and schedule it: it goes out as a new post";
    CHECK(test, posting_view_wait_kit_open(&pv_not_sent_bench));
    pv_not_sent_seed_refused();
    CHECK(test, pv_not_sent_show_data(test, &data, &tail, &tail_bytes));
    CHECK(test, rows_data_next(&data, &place));
    step_words = rows_data_text(&data, place, core_str_from_cstr("step"), pv_not_sent_digits);
    can_approve = rows_data_text(&data, place, core_str_from_cstr("can_approve"), pv_not_sent_digits);
    CHECK_EQ_MEM(test, step_words.ptr, step_words.len, want, strlen(want));
    CHECK_EQ_MEM(test, can_approve.ptr, can_approve.len, "0", 1u);
}

static void pv_not_sent_t_row_and_show_mark_step(ctest_t *test) {
    posting_parts parts = {0};
    posting_view_buf buf = {.data = pv_not_sent_room, .cap = sizeof pv_not_sent_room - 1u, .parts = &parts};
    posting_view_facts facts;
    posting_order_key item = {.kind = POSTING_VIEW_ROW_POST, .slot = 0u};
    posting_when_plan plan = {0};
    CHECK(test, posting_view_wait_kit_open(&pv_not_sent_bench));
    (void)pv_not_sent_seed_one(1u, EDITORIAL_POST_SCHEDULED_STATE, EDITORIAL_PUB_FAILED_STATE,
                               POSTING_VIEW_WAIT_KIT_DAY);
    facts = pv_not_sent_facts(POSTING_VIEW_WAIT_KIT_NOW);
    posting_view_note_waiting(&facts);
    posting_view_fill_wait_row(&facts, &item, &plan, &buf);
    CHECK_EQ_U64(test, parts.against_yes, POSTING_STEP_AGAINST_YES);
    parts = (posting_parts){0};
    buf = (posting_view_buf){.data = pv_not_sent_room, .cap = sizeof pv_not_sent_room - 1u, .parts = &parts};
    posting_view_put_lost_plan(&buf, &facts, &facts.posts->entries[0]);
    CHECK_EQ_U64(test, parts.against_yes, POSTING_STEP_AGAINST_YES);
}

CTEST_SUITE("posting_view_not_sent",
            {"post_states", pv_not_sent_t_post_states},
            {"pub_states", pv_not_sent_t_pub_states},
            {"null_and_mismatch", pv_not_sent_t_null_and_mismatch},
            {"event_timing_and_status", pv_not_sent_t_event_timing_and_status},
            {"hidden_and_removed_event", pv_not_sent_t_hidden_and_removed_event},
            {"failed_group_takes_precedence", pv_not_sent_t_failed_group_takes_precedence},
            {"group_counts_zero_one_three", pv_not_sent_t_group_counts_zero_one_three},
            {"full_page_and_cursor", pv_not_sent_t_full_page_and_cursor},
            {"show_page_step_and_mark", pv_not_sent_t_show_page_step_and_mark},
            {"show_page_case_b", pv_not_sent_t_show_page_case_b},
            {"rescheduled_neighbours", pv_not_sent_t_rescheduled_neighbours},
            {"refused_closed_alert", pv_not_sent_t_refused_closed_alert},
            {"leaves_again_edges", pv_not_sent_t_leaves_again_edges},
            {"row_and_show_mark_step", pv_not_sent_t_row_and_show_mark_step})
