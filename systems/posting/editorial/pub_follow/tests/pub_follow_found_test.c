#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/editorial/pub_follow/tests/pub_follow_bench.h"

enum { FOUND_CHANNEL = 1, FOUND_DUE = 1800000000 };

static void found_id(uint8_t tag, uint32_t revision, uint8_t out[EDITORIAL_ID_BYTES]) {
    pub_follow_bench_id(out, tag, revision);
}

static publications_record *found_pub(uint32_t revision, const char *number) {
    publications_book *book = pub_follow_bench_pubs();
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    uint8_t post_id[EDITORIAL_ID_BYTES];
    publications_record *record = &book->records[book->count];
    found_id(0x30u, revision, pub_id);
    found_id(0x10u, 1u, post_id);
    pub_follow_bench_seed_pub_rev(pub_id, post_id, revision, number);
    record->mode = EDITORIAL_MODE_API;
    record->actor = EDITORIAL_PUB_ACTOR_SYSTEM;
    record->due_utc = FOUND_DUE;
    return record;
}

static publications_record *found_typed(uint32_t revision, const char *number) {
    publications_record *record = found_pub(revision, number);
    record->is_number_typed = 1u;
    return record;
}

static publications_record *found_edit(uint32_t revision, const char *number) {
    publications_record *record = found_pub(revision, number);
    record->due_utc = 0;
    return record;
}

static publications_record *found_typed_edit(uint32_t revision, const char *number) {
    publications_record *record = found_edit(revision, number);
    record->is_number_typed = 1u;
    return record;
}

static bool found_is_typed(const publications_record *record) {
    return pub_follow_number_is_typed(pub_follow_bench_pubs(), record);
}

static void found_close(ctest_t *test, uint32_t revision, uint8_t reason) {
    editorial_pub_follow_closed closed = {.channel = FOUND_CHANNEL, .reason = reason};
    found_id(0x30u, revision, closed.pub_id);
    found_id(0x10u, 1u, closed.post_id);
    CHECK_EQ_I64(test, pub_follow_bench_fold(EDITORIAL_PUB_FOLLOW_CLOSED, &closed, sizeof closed), EVTEST_OK);
}

static void found_seed(ctest_t *test, uint8_t post_state) {
    uint8_t post_id[EDITORIAL_ID_BYTES];
    uint8_t event_id[EDITORIAL_ID_BYTES];
    CHECK(test, pub_follow_bench_open());
    found_id(0x10u, 1u, post_id);
    found_id(0x20u, 1u, event_id);
    pub_follow_bench_seed_post(post_id, event_id, 2u, post_state);
    pub_follow_bench_set_channel(FOUND_CHANNEL, EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE);
    (void)found_pub(1u, "42");
    found_close(test, 1u, EDITORIAL_FOLLOW_CLOSED_WITHDRAWN);
}

static evtest_rc found_reported(uint8_t actor, uint8_t confirmed) {
    editorial_pub_live live = {.live_utc = FOUND_DUE, .channel = FOUND_CHANNEL, .actor = actor, .confirmed = confirmed};
    found_id(0x30u, 1u, live.pub_id);
    return pub_follow_bench_step(EDITORIAL_PUB_LIVE, &live, sizeof live);
}

static uint32_t found_count(uint16_t kind) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < pub_follow_bench_outputs(); index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (pub_follow_bench_output(index, &head, &payload) && head.kind == kind) count += 1u;
    }
    return count;
}

static bool found_left_online(void) {
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    found_id(0x30u, 1u, pub_id);
    return pub_follow_left_online(pub_follow_bench_follow(), pub_follow_bench_pubs(), pub_id) != NULL;
}

static void t_found_the_flag_decides_not_the_number(ctest_t *test) {
    CHECK(test, pub_follow_bench_open());
    CHECK(test, found_is_typed(found_typed(1u, "@example_place:42")));
    CHECK(test, found_is_typed(found_typed_edit(2u, "-1009998887776:42")));
    found_close(test, 1u, EDITORIAL_FOLLOW_CLOSED_SUPERSEDED);
    CHECK(test, found_is_typed(&pub_follow_bench_pubs()->records[1]));
}

static void t_found_a_number_simple_got_itself_is_not_typed(ctest_t *test) {
    publications_record *edit;
    CHECK(test, pub_follow_bench_open());
    CHECK(test, !found_is_typed(found_pub(1u, "-1009998887776:42")));
    pub_follow_bench_pubs()->records[0].actor = EDITORIAL_PUB_ACTOR_PERSON;
    CHECK(test, !found_is_typed(&pub_follow_bench_pubs()->records[0]));
    edit = found_edit(2u, "-1009998887776:42");
    CHECK(test, !found_is_typed(edit));
    edit->actor = EDITORIAL_PUB_ACTOR_PERSON;
    CHECK(test, !found_is_typed(edit));
    CHECK(test, !found_is_typed(found_typed(3u, NULL)));
}

static void t_found_a_typed_number_ends_with_its_message(ctest_t *test) {
    CHECK(test, pub_follow_bench_open());
    (void)found_typed(1u, "42");
    found_close(test, 1u, EDITORIAL_FOLLOW_CLOSED_WITHDRAWN);
    CHECK(test, !found_is_typed(found_pub(2u, "43")));
    CHECK(test, !found_is_typed(found_edit(3u, "43")));
}

static bool found_change_of(ctest_t *test, uint32_t revision, const char *number, uint8_t is_number_typed) {
    CHECK(test, pub_follow_bench_open());
    (void)found_typed(2u, "42");
    (void)found_typed_edit(3u, "42");
    found_pub(revision, number)->is_number_typed = is_number_typed;
    (void)found_edit(6u, NULL);
    return found_is_typed(found_edit(8u, NULL));
}

static void t_found_a_change_without_a_number_has_that_of_its_message(ctest_t *test) {
    CHECK(test, !found_change_of(test, 5u, "43", 0u));
    CHECK(test, found_change_of(test, 5u, "43", 1u));
    CHECK(test, !found_change_of(test, 5u, NULL, 0u));
    CHECK(test, found_change_of(test, 1u, "43", 0u));
    CHECK(test, found_change_of(test, 9u, "43", 0u));
}

static void t_found_one_waiting_text_is_stopped(ctest_t *test) {
    static const uint8_t states[3] = {EDITORIAL_POST_DRAFT, EDITORIAL_POST_APPROVED_STATE, EDITORIAL_POST_SCHEDULED_STATE};
    for (uint32_t index = 0; index < 3u; index++) {
        found_seed(test, states[index]);
        CHECK(test, !found_left_online());
        CHECK_EQ_I64(test, found_reported(EDITORIAL_PUB_ACTOR_SYSTEM, 1u), EVTEST_OK);
        CHECK_EQ_U64(test, found_count(EDITORIAL_POST_STALE), index == 0u ? 0u : 1u);
        CHECK_EQ_U64(test, found_count(EDITORIAL_PUB_FOLLOW_ALERT), 1u);
        CHECK(test, found_left_online());
    }
}

static void t_found_only_what_the_system_saw_counts(ctest_t *test) {
    found_seed(test, EDITORIAL_POST_SCHEDULED_STATE);
    CHECK_EQ_I64(test, found_reported(EDITORIAL_PUB_ACTOR_SYSTEM, 0u), EVTEST_OK);
    CHECK_EQ_U64(test, pub_follow_bench_outputs(), 0u);
    CHECK_EQ_I64(test, found_reported(EDITORIAL_PUB_ACTOR_PERSON, 1u), EVTEST_OK);
    CHECK_EQ_U64(test, pub_follow_bench_outputs(), 0u);
    found_close(test, 1u, EDITORIAL_FOLLOW_CLOSED_SUPERSEDED);
    CHECK_EQ_I64(test, found_reported(EDITORIAL_PUB_ACTOR_SYSTEM, 1u), EVTEST_OK);
    CHECK(test, found_left_online() == (found_count(EDITORIAL_PUB_FOLLOW_ALERT) == 1u));
}

static void t_found_a_new_one_that_may_be_out_is_not_stopped(ctest_t *test) {
    static const uint8_t states[4] = {EDITORIAL_PUB_LIVE_STATE, EDITORIAL_PUB_IN_FLIGHT_STATE, EDITORIAL_PUB_UNKNOWN_STATE,
                                      EDITORIAL_PUB_FAILED_STATE};
    for (uint32_t index = 0; index < 4u; index++) {
        publications_record *old = pub_follow_bench_pubs()->records;
        bool is_out = states[index] != EDITORIAL_PUB_FAILED_STATE;
        found_seed(test, EDITORIAL_POST_SCHEDULED_STATE);
        found_pub(2u, NULL)->state = states[index];
        CHECK(test, pub_follow_newer_is_out(pub_follow_bench_follow(), pub_follow_bench_pubs(), old) == is_out);
        CHECK_EQ_I64(test, found_reported(EDITORIAL_PUB_ACTOR_SYSTEM, 1u), EVTEST_OK);
        CHECK_EQ_U64(test, found_count(EDITORIAL_POST_STALE), is_out ? 0u : 1u);
        CHECK_EQ_U64(test, found_count(EDITORIAL_PUB_FOLLOW_ALERT), 1u);
    }
}

static void found_sent_anew(ctest_t *test, uint8_t state) {
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    uint8_t post_id[EDITORIAL_ID_BYTES];
    found_id(0x10u, 1u, post_id);
    CHECK(test, publications_key(post_id, 2u, FOUND_CHANNEL, pub_id));
    pub_follow_bench_seed_pub_rev(pub_id, post_id, 2u, NULL);
    pub_follow_bench_pubs()->records[1].state = state;
}

static void found_edit_waited(ctest_t *test, uint16_t flags, uint8_t new_state, uint32_t edits) {
    editorial_week_batch_released released = {.week_day = 20612, .total = 1, .channel = FOUND_CHANNEL};
    clock_tick tick = {.at_s = 700u};
    found_seed(test, EDITORIAL_POST_DRAFT);
    pub_follow_bench_set_channel(FOUND_CHANNEL, flags);
    CHECK_EQ_I64(test, found_reported(EDITORIAL_PUB_ACTOR_SYSTEM, 1u), EVTEST_OK);
    pub_follow_bench_posts()->entries[0].state = EDITORIAL_POST_APPROVED_STATE;
    if (new_state != 0u) found_sent_anew(test, new_state);
    for (uint32_t round = 0; round < 3u; round++) {
        CHECK_EQ_I64(test, pub_follow_bench_step(EDITORIAL_WEEK_BATCH_RELEASED, &released, sizeof released), EVTEST_OK);
        CHECK_EQ_U64(test, found_count(EDITORIAL_PUB_FOLLOW_OP), 0u);
        CHECK_EQ_I64(test, pub_follow_bench_step(EDITORIAL_CLOCK_TICK, &tick, sizeof tick), EVTEST_OK);
        CHECK_EQ_U64(test, found_count(EDITORIAL_PUB_FOLLOW_OP), round == 0u ? edits : 0u);
        CHECK_EQ_U64(test, found_count(EDITORIAL_PUB_FOLLOW_ALERT), 0u);
    }
}

static void t_found_a_text_the_batch_held_back_replaces_it_later(ctest_t *test) {
    found_edit_waited(test, EDITORIAL_CHAN_CAN_EDIT, 0u, 1u);
    found_edit_waited(test, EDITORIAL_CHAN_CAN_DELETE, 0u, 0u);
    found_edit_waited(test, EDITORIAL_CHAN_CAN_EDIT, EDITORIAL_PUB_LIVE_STATE, 0u);
    found_edit_waited(test, EDITORIAL_CHAN_CAN_EDIT, EDITORIAL_PUB_FAILED_STATE, 0u);
}

static void t_found_a_text_that_fits_leaves_its_message_open(ctest_t *test) {
    editorial_pub_follow_closed closed = {.channel = FOUND_CHANNEL};
    found_seed(test, EDITORIAL_POST_APPROVED_STATE);
    found_id(0x30u, 2u, closed.pub_id);
    found_close(test, 2u, EDITORIAL_FOLLOW_CLOSED_UNUSED);
    CHECK(test, pub_follow_mark_for(pub_follow_bench_follow(), closed.pub_id, FOUND_CHANNEL) == NULL);
    found_close(test, 2u, EDITORIAL_FOLLOW_CLOSED_TEXT_FITS);
    CHECK(test, pub_follow_mark_for(pub_follow_bench_follow(), closed.pub_id, FOUND_CHANNEL) == NULL);
}

CTEST_SUITE("pub_follow_found",
            {"a_text_the_batch_held_back_replaces_it_later", t_found_a_text_the_batch_held_back_replaces_it_later},
            {"the_flag_decides_not_the_number", t_found_the_flag_decides_not_the_number},
            {"a_number_simple_got_itself_is_not_typed", t_found_a_number_simple_got_itself_is_not_typed},
            {"a_typed_number_ends_with_its_message", t_found_a_typed_number_ends_with_its_message},
            {"a_change_without_a_number_has_that_of_its_message", t_found_a_change_without_a_number_has_that_of_its_message},
            {"one_waiting_text_is_stopped", t_found_one_waiting_text_is_stopped},
            {"only_what_the_system_saw_counts", t_found_only_what_the_system_saw_counts},
            {"a_new_one_that_may_be_out_is_not_stopped", t_found_a_new_one_that_may_be_out_is_not_stopped},
            {"a_text_that_fits_leaves_its_message_open", t_found_a_text_that_fits_leaves_its_message_open})
