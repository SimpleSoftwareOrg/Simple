#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/assist/manual/tests/manual_helpers.h"

static manual_state link_state;
static manual_outcome link_outcome;
static manual_link_view link_answer;
static manual_history_view link_history;
static char long_url[520];

static void open_one(manual_state *state, uint8_t seed, uint8_t pub_id[ASSIST_ID_BYTES]) {
    manual_fx_spec spec = {.seed = seed, .channel = 6, .due_utc = 1700000000};
    (void)manual_fx_open_and_fold(state, &spec, pub_id);
}

static void t_link_shapes_accepted_and_refused(ctest_t *test) {
    static const char *const bad_urls[] = {
        "http://posts.sample.example/item/42",
        "https://",
        "https:///path",
        "https://?query=1",
        "https://:443/path",
        "https://posts.sample.example/a b",
        "https://posts.sample.example/\n",
        "HTTPS://posts.sample.example/a",
    };
    const char *good = "https://posts.sample.example/item/42";
    CHECK(test, manual_url_valid(good, (uint16_t)strlen(good)));
    for (size_t idx = 0; idx < sizeof bad_urls / sizeof bad_urls[0]; idx++) {
        CHECK(test, !manual_url_valid(bad_urls[idx], (uint16_t)strlen(bad_urls[idx])));
    }
    memset(long_url, 'a', sizeof long_url);
    memcpy(long_url, "https://x.example/", 18);
    CHECK(test, manual_url_valid(long_url, 512));
    CHECK(test, !manual_url_valid(long_url, 513));
}

static void t_record_link_marks_live_with_person_actor(ctest_t *test) {
    const char *url = "https://posts.sample.example/events/101";
    uint16_t url_len = (uint16_t)strlen(url);
    uint8_t pub_id[ASSIST_ID_BYTES];
    uint64_t seq = 10;
    manual_link_req req;
    editorial_pub_live live;
    manual_init(&link_state);
    open_one(&link_state, 1, pub_id);
    memset(&req, 0, sizeof req);
    memcpy(req.pub_id, pub_id, ASSIST_ID_BYTES);
    req.now_utc = 1700000500;
    req.person = 9;
    req.url = url;
    req.url_bytes = url_len;
    CHECK(test, manual_record_link(&link_state, &req, &link_answer, &link_outcome));
    CHECK_EQ_U64(test, link_outcome.status, 1);
    CHECK_EQ_U64(test, link_outcome.emit_count, 2);
    CHECK_EQ_U64(test, link_outcome.emits[0].kind, 16391);
    CHECK_EQ_U64(test, link_outcome.emits[1].kind, 4104);
    memcpy(&live, link_outcome.emits[1].payload, sizeof live);
    CHECK_EQ_U64(test, live.person, 9);
    CHECK_EQ_U64(test, live.actor, 2);
    CHECK_EQ_U64(test, live.confirmed, 0);
    CHECK_EQ_U64(test, live.url_bytes, url_len);
    CHECK_EQ_U64(test, memcmp(link_outcome.emits[1].payload + sizeof live, url, url_len), 0);
    manual_fx_fold_outcome(&link_state, &link_outcome, &seq);
    CHECK_EQ_U64(test, manual_open_count(&link_state), 0);
}

static void t_second_link_answered_with_first(ctest_t *test) {
    const char *first_url = "https://posts.sample.example/first";
    const char *second_url = "https://posts.sample.example/second";
    uint8_t pub_id[ASSIST_ID_BYTES];
    uint64_t seq = 20;
    manual_link_req req;
    manual_init(&link_state);
    open_one(&link_state, 2, pub_id);
    memset(&req, 0, sizeof req);
    memcpy(req.pub_id, pub_id, ASSIST_ID_BYTES);
    req.now_utc = 1700000100;
    req.person = 4;
    req.url = first_url;
    req.url_bytes = (uint16_t)strlen(first_url);
    CHECK(test, manual_record_link(&link_state, &req, &link_answer, &link_outcome));
    manual_fx_fold_outcome(&link_state, &link_outcome, &seq);
    req.now_utc = 1700000200;
    req.person = 8;
    req.url = second_url;
    req.url_bytes = (uint16_t)strlen(second_url);
    CHECK(test, manual_record_link(&link_state, &req, &link_answer, &link_outcome));
    CHECK_EQ_U64(test, link_outcome.status, 4);
    CHECK_EQ_U64(test, link_outcome.emit_count, 0);
    CHECK_EQ_U64(test, link_answer.person, 4);
    CHECK_EQ_U64(test, link_answer.url_bytes, strlen(first_url));
    CHECK_EQ_U64(test, memcmp(link_answer.url, first_url, strlen(first_url)), 0);
}

static void t_link_without_open_pack_is_refused(ctest_t *test) {
    const char *url = "https://posts.sample.example/orphan";
    manual_link_req req;
    assist_rejected rejected;
    manual_init(&link_state);
    memset(&req, 0, sizeof req);
    manual_fx_fill_id(req.pub_id, 55);
    req.person = 3;
    req.url = url;
    req.url_bytes = (uint16_t)strlen(url);
    CHECK(test, !manual_record_link(&link_state, &req, &link_answer, &link_outcome));
    CHECK_EQ_U64(test, link_outcome.emit_count, 1);
    memcpy(&rejected, link_outcome.emits[0].payload, sizeof rejected);
    CHECK_EQ_U64(test, rejected.reason, 6);
}

static void t_close_unposted_fails_non_retryable_and_closes_pack(ctest_t *test) {
    uint8_t pub_id[ASSIST_ID_BYTES];
    uint64_t seq = 30;
    manual_close_req close_req;
    editorial_pub_failed failed;
    manual_init(&link_state);
    open_one(&link_state, 3, pub_id);
    memset(&close_req, 0, sizeof close_req);
    memcpy(close_req.pub_id, pub_id, ASSIST_ID_BYTES);
    close_req.now_utc = 1700000400;
    close_req.person = 5;
    close_req.close_reason = ASSIST_MANUAL_CLOSE_SKIPPED;
    CHECK(test, manual_close_unposted(&link_state, &close_req, &link_outcome));
    CHECK_EQ_U64(test, link_outcome.emit_count, 2);
    CHECK_EQ_U64(test, link_outcome.emits[0].kind, 16392);
    CHECK_EQ_U64(test, link_outcome.emits[1].kind, 4105);
    memcpy(&failed, link_outcome.emits[1].payload, sizeof failed);
    CHECK_EQ_U64(test, failed.person, 5);
    CHECK_EQ_U64(test, failed.actor, 2);
    CHECK_EQ_U64(test, failed.retryable, 0);
    CHECK_EQ_U64(test, failed.outcome, 0);
    manual_fx_fold_outcome(&link_state, &link_outcome, &seq);
    CHECK_EQ_U64(test, manual_open_count(&link_state), 0);
    CHECK(test, manual_history_of(&link_state, pub_id, &link_history));
    CHECK_EQ_U64(test, link_history.state, 3);
    CHECK_EQ_U64(test, link_history.close_reason, 2);
}

static void t_link_after_close_is_refused(ctest_t *test) {
    const char *url = "https://posts.sample.example/after-close";
    uint8_t pub_id[ASSIST_ID_BYTES];
    uint64_t seq = 40;
    manual_close_req close_req;
    manual_link_req link_req;
    manual_init(&link_state);
    open_one(&link_state, 4, pub_id);
    memset(&close_req, 0, sizeof close_req);
    memcpy(close_req.pub_id, pub_id, ASSIST_ID_BYTES);
    close_req.person = 5;
    close_req.close_reason = ASSIST_MANUAL_CLOSE_SKIPPED;
    CHECK(test, manual_close_unposted(&link_state, &close_req, &link_outcome));
    manual_fx_fold_outcome(&link_state, &link_outcome, &seq);
    memset(&link_req, 0, sizeof link_req);
    memcpy(link_req.pub_id, pub_id, ASSIST_ID_BYTES);
    link_req.person = 5;
    link_req.url = url;
    link_req.url_bytes = (uint16_t)strlen(url);
    CHECK(test, !manual_record_link(&link_state, &link_req, &link_answer, &link_outcome));
}

CTEST_SUITE("manual_link",
            {"link_shapes_accepted_and_refused", t_link_shapes_accepted_and_refused},
            {"record_link_marks_live_with_person_actor", t_record_link_marks_live_with_person_actor},
            {"second_link_answered_with_first", t_second_link_answered_with_first},
            {"link_without_open_pack_is_refused", t_link_without_open_pack_is_refused},
            {"close_unposted_fails_non_retryable_and_closes_pack",
             t_close_unposted_fails_non_retryable_and_closes_pack},
            {"link_after_close_is_refused", t_link_after_close_is_refused})
