#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/pub_follow/tests/pub_follow_bench.h"

enum { LEFT_CHANNEL = 1, LEFT_OTHER_CHANNEL = 2, LEFT_DUE = 1800000000 };

static publications_record *left_send(uint32_t revision, const char *number) {
    publications_book *book = pub_follow_bench_pubs();
    publications_record *record = &book->records[book->count];
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    uint8_t post_id[EDITORIAL_ID_BYTES];
    pub_follow_bench_id(pub_id, 0x30u, revision);
    pub_follow_bench_id(post_id, 0x10u, 1u);
    pub_follow_bench_seed_pub_rev(pub_id, post_id, revision, number);
    record->mode = EDITORIAL_MODE_API;
    record->due_utc = LEFT_DUE;
    return record;
}

static void left_close(ctest_t *test, const publications_record *record) {
    editorial_pub_follow_closed closed = {.channel = LEFT_CHANNEL, .reason = EDITORIAL_FOLLOW_CLOSED_WITHDRAWN};
    memcpy(closed.pub_id, record->pub_id, EDITORIAL_ID_BYTES);
    memcpy(closed.post_id, record->post_id, EDITORIAL_ID_BYTES);
    CHECK_EQ_I64(test, pub_follow_bench_fold(EDITORIAL_PUB_FOLLOW_CLOSED, &closed, sizeof closed), EVTEST_OK);
}

static void left_alert(ctest_t *test, const publications_record *record, uint8_t reason) {
    editorial_pub_follow_alert alert = {.revision = record->revision, .channel = LEFT_CHANNEL, .reason = reason};
    memcpy(alert.pub_id, record->pub_id, EDITORIAL_ID_BYTES);
    memcpy(alert.post_id, record->post_id, EDITORIAL_ID_BYTES);
    pub_follow_bench_id(alert.event_id, 0x20u, 1u);
    CHECK_EQ_I64(test, pub_follow_bench_fold(EDITORIAL_PUB_FOLLOW_ALERT, &alert, sizeof alert), EVTEST_OK);
}

static const publications_record *left_online(const publications_record *record) {
    return pub_follow_left_online(pub_follow_bench_follow(), pub_follow_bench_pubs(), record->pub_id);
}

static bool left_newer(const publications_record *record) {
    return pub_follow_newer_is_out(pub_follow_bench_follow(), pub_follow_bench_pubs(), record);
}

static void t_a_number_typed_on_another_channel_says_nothing_here(ctest_t *test) {
    publications_record *typed;
    publications_record *edit;
    CHECK(test, pub_follow_bench_open());
    typed = left_send(1u, "42");
    typed->is_number_typed = 1u;
    edit = left_send(2u, "42");
    edit->due_utc = 0;
    CHECK(test, pub_follow_number_is_typed(pub_follow_bench_follow(), pub_follow_bench_pubs(), edit));
    typed->channel = LEFT_OTHER_CHANNEL;
    CHECK(test, !pub_follow_number_is_typed(pub_follow_bench_follow(), pub_follow_bench_pubs(), edit));
}

static void t_a_closed_message_has_no_typed_number_to_show(ctest_t *test) {
    publications_record *typed;
    core_str_t number;
    CHECK(test, pub_follow_bench_open());
    typed = left_send(1u, "42");
    typed->is_number_typed = 1u;
    number = pub_follow_typed_number(pub_follow_bench_follow(), pub_follow_bench_pubs(), typed->post_id);
    CHECK(test, number.len == 2 && memcmp(number.ptr, "42", 2) == 0);
    left_close(test, typed);
    number = pub_follow_typed_number(pub_follow_bench_follow(), pub_follow_bench_pubs(), typed->post_id);
    CHECK_EQ_U64(test, number.len, 0);
}

static void t_only_a_newer_message_that_nobody_closed_is_out(ctest_t *test) {
    publications_record *first;
    publications_record *second;
    CHECK(test, pub_follow_bench_open());
    first = left_send(1u, "42");
    second = left_send(2u, "43");
    CHECK(test, left_newer(first));
    CHECK(test, !left_newer(second));
    left_close(test, second);
    CHECK(test, !left_newer(first));
}

static void t_only_a_changed_post_of_the_api_is_left_online(ctest_t *test) {
    publications_record *record;
    CHECK(test, pub_follow_bench_open());
    record = left_send(1u, "42");
    CHECK(test, left_online(record) == NULL);
    left_alert(test, record, EDITORIAL_FOLLOW_ALERT_CHANGED);
    CHECK(test, left_online(record) == record);
    record->mode = EDITORIAL_MODE_DESK;
    CHECK(test, left_online(record) == NULL);
    CHECK(test, pub_follow_bench_open());
    record = left_send(1u, "42");
    left_alert(test, record, EDITORIAL_FOLLOW_ALERT_PERSON);
    CHECK(test, left_online(record) == NULL);
}

CTEST_SUITE("pub_follow_left", {"a_number_typed_on_another_channel_says_nothing_here", t_a_number_typed_on_another_channel_says_nothing_here},
            {"a_closed_message_has_no_typed_number_to_show", t_a_closed_message_has_no_typed_number_to_show},
            {"only_a_newer_message_that_nobody_closed_is_out", t_only_a_newer_message_that_nobody_closed_is_out},
            {"only_a_changed_post_of_the_api_is_left_online", t_only_a_changed_post_of_the_api_is_left_online})
