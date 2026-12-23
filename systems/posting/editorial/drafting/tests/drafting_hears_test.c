#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/drafting/tests/drafting_bench.h"
#include "systems/posting/editorial/drafting/tests/drafting_evict_kit.h"

enum { HEARS_MADE_S = 1800000000, HEARS_MADE_SEQ = 100, HEARS_WAYS = 3 };

static const uint8_t hears_reasons[HEARS_WAYS] = {
    EDITORIAL_WITHDRAW_EVENT_CANCELLED, EDITORIAL_WITHDRAW_EVENT_REMOVED, EDITORIAL_WITHDRAW_EVENT_REMOVED};

static void hears_at(uint64_t source_seq) {
    drafting_bench_set_source(source_seq);
    drafting_bench_set_time(HEARS_MADE_S + HEARS_MADE_SEQ - (int64_t)source_seq);
}

static evtest_rc hears_set(uint32_t number, uint8_t status, uint64_t source_seq) {
    calendar_event_set event = {.start_utc = HEARS_MADE_S + 86400, .end_utc = HEARS_MADE_S + 90000, .brand = 1};
    event.status = status;
    drafting_evict_id(event.event_id, number);
    hears_at(source_seq);
    return drafting_bench_put_event(&event);
}

static evtest_rc hears_other_event(void) {
    return hears_set(2, DRAFTING_STATUS_PUBLISHED, HEARS_MADE_SEQ);
}

static evtest_rc hears_call_off(uint32_t way, uint64_t source_seq) {
    uint8_t event_id[16];
    drafting_evict_id(event_id, 1);
    if (way == 0) return hears_set(1, DRAFTING_STATUS_CANCELLED, source_seq);
    if (way == 1) return hears_set(1, DRAFTING_STATUS_HIDDEN, source_seq);
    hears_at(source_seq);
    return drafting_bench_remove_event(event_id);
}

static evtest_rc hears_revision(uint32_t revision) {
    editorial_post_drafted post = {.revision = revision, .channel = 1, .brand = 1, .lang = {'e', 'n'},
                                   .origin = EDITORIAL_ORIGIN_PERSON};
    drafting_evict_id(post.event_id, 1);
    post.event_start_utc = HEARS_MADE_S + 86400;
    memset(post.post_id, 0x5A, sizeof post.post_id);
    drafting_bench_set_time(HEARS_MADE_S);
    return drafting_bench_fold(EDITORIAL_POST_DRAFTED, &post, sizeof post, true);
}

static evtest_rc hears_post(void) {
    return hears_revision(1);
}

static void hears_check_withdrawn(ctest_t *test, uint32_t way) {
    const unsigned char *payload = drafting_bench_record(EDITORIAL_WITHDRAW_WANTED, 0, NULL);
    editorial_note_wanted note;
    CHECK_EQ_U64(test, drafting_bench_total() - drafting_bench_count(EDITORIAL_CLOCK_WAKE), 1);
    CHECK(test, payload != NULL);
    if (payload == NULL) return;
    memcpy(&note, payload, sizeof note);
    CHECK_EQ_U64(test, note.reason, hears_reasons[way]);
    CHECK_EQ_U64(test, note.post_id[0], 0x5A);
}

static void t_what_happened_before_a_persons_post_leaves_it(ctest_t *test) {
    for (uint32_t way = 0; way < HEARS_WAYS; way++) {
        CHECK(test, drafting_bench_open());
        CHECK_EQ_I64(test, hears_other_event(), EVTEST_OK);
        CHECK_EQ_I64(test, hears_post(), EVTEST_OK);
        CHECK_EQ_I64(test, hears_set(1, DRAFTING_STATUS_PUBLISHED, 50), EVTEST_OK);
        CHECK_EQ_I64(test, hears_call_off(way, 60), EVTEST_OK);
        CHECK_EQ_U64(test, drafting_bench_total() - drafting_bench_count(EDITORIAL_CLOCK_WAKE), 0);
    }
}

static void t_the_number_known_at_the_making_leaves_a_persons_post(ctest_t *test) {
    for (uint32_t way = 0; way < HEARS_WAYS; way++) {
        CHECK(test, drafting_bench_open());
        CHECK_EQ_I64(test, hears_other_event(), EVTEST_OK);
        CHECK_EQ_I64(test, hears_post(), EVTEST_OK);
        CHECK_EQ_I64(test, hears_call_off(way, HEARS_MADE_SEQ), EVTEST_OK);
        CHECK_EQ_U64(test, drafting_bench_total(), 0);
    }
}

static void t_what_happens_later_withdraws_a_persons_post(ctest_t *test) {
    for (uint32_t way = 0; way < HEARS_WAYS; way++) {
        CHECK(test, drafting_bench_open());
        CHECK_EQ_I64(test, hears_other_event(), EVTEST_OK);
        CHECK_EQ_I64(test, hears_post(), EVTEST_OK);
        CHECK_EQ_I64(test, hears_set(1, DRAFTING_STATUS_PUBLISHED, 50), EVTEST_OK);
        CHECK_EQ_I64(test, hears_call_off(way, HEARS_MADE_SEQ + 1), EVTEST_OK);
        hears_check_withdrawn(test, way);
    }
}

static void t_a_post_made_before_any_calendar_fact_hears_everything(ctest_t *test) {
    for (uint32_t way = 0; way < HEARS_WAYS; way++) {
        CHECK(test, drafting_bench_open());
        CHECK_EQ_I64(test, hears_post(), EVTEST_OK);
        CHECK_EQ_I64(test, hears_call_off(way, way), EVTEST_OK);
        hears_check_withdrawn(test, way);
    }
}

static void t_a_second_revision_keeps_the_number_of_the_making(ctest_t *test) {
    for (uint32_t way = 0; way < HEARS_WAYS; way++) {
        CHECK(test, drafting_bench_open());
        CHECK_EQ_I64(test, hears_other_event(), EVTEST_OK);
        CHECK_EQ_I64(test, hears_post(), EVTEST_OK);
        CHECK_EQ_I64(test, hears_set(2, DRAFTING_STATUS_PUBLISHED, 150), EVTEST_OK);
        CHECK_EQ_I64(test, hears_revision(2), EVTEST_OK);
        CHECK_EQ_I64(test, hears_call_off(way, 120), EVTEST_OK);
        hears_check_withdrawn(test, way);
    }
}

static void t_post_on_a_known_event_hears_what_arrives_after_it(ctest_t *test) {
    for (uint32_t way = 0; way < HEARS_WAYS; way++) {
        CHECK(test, drafting_bench_open());
        CHECK_EQ_I64(test, hears_other_event(), EVTEST_OK);
        CHECK_EQ_I64(test, hears_set(1, DRAFTING_STATUS_PUBLISHED, 50), EVTEST_OK);
        CHECK_EQ_I64(test, hears_post(), EVTEST_OK);
        CHECK_EQ_I64(test, hears_call_off(way, 60), EVTEST_OK);
        hears_check_withdrawn(test, way);
    }
}

static void t_a_call_off_older_than_the_known_event_is_silent(ctest_t *test) {
    for (uint32_t way = 0; way < HEARS_WAYS; way++) {
        CHECK(test, drafting_bench_open());
        CHECK_EQ_I64(test, hears_other_event(), EVTEST_OK);
        CHECK_EQ_I64(test, hears_set(1, DRAFTING_STATUS_PUBLISHED, 50), EVTEST_OK);
        CHECK_EQ_I64(test, hears_post(), EVTEST_OK);
        CHECK_EQ_I64(test, hears_call_off(way, 49), EVTEST_OK);
        CHECK_EQ_U64(test, drafting_bench_total(), 0);
    }
}

CTEST_SUITE("drafting_hears",
            {"what_happened_before_a_persons_post_leaves_it", t_what_happened_before_a_persons_post_leaves_it},
            {"the_number_known_at_the_making_leaves_a_persons_post",
             t_the_number_known_at_the_making_leaves_a_persons_post},
            {"what_happens_later_withdraws_a_persons_post", t_what_happens_later_withdraws_a_persons_post},
            {"a_post_made_before_any_calendar_fact_hears_everything",
             t_a_post_made_before_any_calendar_fact_hears_everything},
            {"a_second_revision_keeps_the_number_of_the_making",
             t_a_second_revision_keeps_the_number_of_the_making},
            {"post_on_a_known_event_hears_what_arrives_after_it",
             t_post_on_a_known_event_hears_what_arrives_after_it},
            {"a_call_off_older_than_the_known_event_is_silent", t_a_call_off_older_than_the_known_event_is_silent})
