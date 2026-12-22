#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/drafting/tests/drafting_bench.h"
#include "systems/posting/editorial/drafting/tests/drafting_evict_kit.h"

enum { HEARS_MADE_S = 1800000000, HEARS_WAYS = 3 };

static const uint8_t hears_reasons[HEARS_WAYS] = {
    EDITORIAL_WITHDRAW_EVENT_CANCELLED, EDITORIAL_WITHDRAW_EVENT_REMOVED, EDITORIAL_WITHDRAW_EVENT_REMOVED};

static evtest_rc hears_set(uint8_t status, int64_t time_s) {
    calendar_event_set event = {.start_utc = HEARS_MADE_S + 86400, .end_utc = HEARS_MADE_S + 90000, .brand = 1};
    event.status = status;
    drafting_evict_id(event.event_id, 1);
    drafting_bench_set_time(time_s);
    return drafting_bench_put_event(&event);
}

static evtest_rc hears_call_off(uint32_t way, int64_t time_s) {
    uint8_t event_id[16];
    drafting_evict_id(event_id, 1);
    if (way == 0) return hears_set(DRAFTING_STATUS_CANCELLED, time_s);
    if (way == 1) return hears_set(DRAFTING_STATUS_HIDDEN, time_s);
    drafting_bench_set_time(time_s);
    return drafting_bench_remove_event(event_id);
}

static evtest_rc hears_post(void) {
    editorial_post_drafted post = {.revision = 1, .channel = 1, .brand = 1, .lang = {'e', 'n'},
                                   .origin = EDITORIAL_ORIGIN_PERSON};
    drafting_evict_id(post.event_id, 1);
    post.event_start_utc = HEARS_MADE_S + 86400;
    memset(post.post_id, 0x5A, sizeof post.post_id);
    drafting_bench_set_time(HEARS_MADE_S);
    return drafting_bench_fold(EDITORIAL_POST_DRAFTED, &post, sizeof post, true);
}

static void hears_check_withdrawn(ctest_t *test, uint32_t way) {
    const unsigned char *payload = drafting_bench_record(EDITORIAL_WITHDRAW_WANTED, 0, NULL);
    editorial_note_wanted note;
    CHECK_EQ_U64(test, drafting_bench_total(), 1);
    CHECK(test, payload != NULL);
    if (payload == NULL) return;
    memcpy(&note, payload, sizeof note);
    CHECK_EQ_U64(test, note.reason, hears_reasons[way]);
    CHECK_EQ_U64(test, note.post_id[0], 0x5A);
}

static void t_what_happened_before_a_persons_post_leaves_it(ctest_t *test) {
    for (uint32_t way = 0; way < HEARS_WAYS; way++) {
        CHECK(test, drafting_bench_open());
        CHECK_EQ_I64(test, hears_post(), EVTEST_OK);
        CHECK_EQ_I64(test, hears_set(DRAFTING_STATUS_PUBLISHED, HEARS_MADE_S - 100), EVTEST_OK);
        CHECK_EQ_I64(test, hears_call_off(way, HEARS_MADE_S - 1), EVTEST_OK);
        CHECK_EQ_U64(test, drafting_bench_total(), 0);
    }
}

static void t_the_same_moment_withdraws_a_persons_post(ctest_t *test) {
    for (uint32_t way = 0; way < HEARS_WAYS; way++) {
        CHECK(test, drafting_bench_open());
        CHECK_EQ_I64(test, hears_post(), EVTEST_OK);
        CHECK_EQ_I64(test, hears_call_off(way, HEARS_MADE_S), EVTEST_OK);
        hears_check_withdrawn(test, way);
    }
}

static void t_what_happens_later_withdraws_a_persons_post(ctest_t *test) {
    for (uint32_t way = 0; way < HEARS_WAYS; way++) {
        CHECK(test, drafting_bench_open());
        CHECK_EQ_I64(test, hears_post(), EVTEST_OK);
        CHECK_EQ_I64(test, hears_set(DRAFTING_STATUS_PUBLISHED, HEARS_MADE_S - 100), EVTEST_OK);
        CHECK_EQ_I64(test, hears_call_off(way, HEARS_MADE_S + 1), EVTEST_OK);
        hears_check_withdrawn(test, way);
    }
}

static void t_post_on_a_known_event_hears_what_arrives_after_it(ctest_t *test) {
    for (uint32_t way = 0; way < HEARS_WAYS; way++) {
        CHECK(test, drafting_bench_open());
        CHECK_EQ_I64(test, hears_set(DRAFTING_STATUS_PUBLISHED, HEARS_MADE_S - 100), EVTEST_OK);
        CHECK_EQ_I64(test, hears_post(), EVTEST_OK);
        CHECK_EQ_I64(test, hears_call_off(way, HEARS_MADE_S - 50), EVTEST_OK);
        hears_check_withdrawn(test, way);
    }
}

static void t_a_call_off_older_than_the_known_event_is_silent(ctest_t *test) {
    for (uint32_t way = 0; way < HEARS_WAYS; way++) {
        CHECK(test, drafting_bench_open());
        CHECK_EQ_I64(test, hears_set(DRAFTING_STATUS_PUBLISHED, HEARS_MADE_S - 100), EVTEST_OK);
        CHECK_EQ_I64(test, hears_post(), EVTEST_OK);
        CHECK_EQ_I64(test, hears_call_off(way, HEARS_MADE_S - 101), EVTEST_OK);
        CHECK_EQ_U64(test, drafting_bench_total(), 0);
    }
}

CTEST_SUITE("drafting_hears",
            {"what_happened_before_a_persons_post_leaves_it", t_what_happened_before_a_persons_post_leaves_it},
            {"the_same_moment_withdraws_a_persons_post", t_the_same_moment_withdraws_a_persons_post},
            {"what_happens_later_withdraws_a_persons_post", t_what_happens_later_withdraws_a_persons_post},
            {"post_on_a_known_event_hears_what_arrives_after_it", t_post_on_a_known_event_hears_what_arrives_after_it},
            {"a_call_off_older_than_the_known_event_is_silent", t_a_call_off_older_than_the_known_event_is_silent})
