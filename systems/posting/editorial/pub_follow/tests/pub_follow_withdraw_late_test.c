#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/editorial/pub_follow/tests/pub_follow_bench.h"

static uint8_t late_post_id[EDITORIAL_ID_BYTES];
static uint8_t late_pub_id[EDITORIAL_ID_BYTES];
static uint8_t late_old_id[EDITORIAL_ID_BYTES];

static bool withdrawn_late_open(uint16_t flags, uint8_t post_state) {
    if (!pub_follow_bench_open()) return false;
    pub_follow_bench_id(late_post_id, 0x10u, 1u);
    pub_follow_bench_id(late_pub_id, 0x30u, 1u);
    pub_follow_bench_id(late_old_id, 0x30u, 2u);
    pub_follow_bench_set_channel(1u, flags);
    pub_follow_bench_seed_post(late_post_id, late_post_id, 1u, post_state);
    pub_follow_bench_posts()->entries[0].reason = EDITORIAL_WITHDRAW_EVENT_CANCELLED;
    pub_follow_bench_posts()->entries[0].actor = EDITORIAL_ORIGIN_SYSTEM;
    pub_follow_bench_seed_pub(late_pub_id, late_post_id, NULL);
    pub_follow_bench_pubs()->records[0].state = EDITORIAL_PUB_IN_FLIGHT_STATE;
    return true;
}

static bool withdrawn_told_live(uint8_t actor) {
    editorial_pub_live live = {.live_utc = 1800000000, .channel = 1u, .actor = actor, .remote_id_bytes = 10u,
                               .confirmed = actor == EDITORIAL_PUB_ACTOR_SYSTEM ? 1u : 0u};
    unsigned char bytes[sizeof live + 10u];
    memcpy(live.pub_id, late_pub_id, EDITORIAL_ID_BYTES);
    memcpy(bytes, &live, sizeof live);
    memcpy(bytes + sizeof live, "remote-one", 10u);
    return pub_follow_bench_step(EDITORIAL_PUB_LIVE, bytes, sizeof bytes) == EVTEST_OK;
}

static bool withdrawn_goes_live(void) {
    return withdrawn_told_live(EDITORIAL_PUB_ACTOR_SYSTEM);
}

static uint32_t withdrawn_outputs_of(uint16_t kind, unsigned char *bytes, uint32_t room) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < pub_follow_bench_outputs(); index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (!pub_follow_bench_output(index, &head, &payload) || head.kind != kind || head.len < room) continue;
        memcpy(bytes, payload, room);
        found++;
    }
    return found;
}

static bool withdrawn_fold_op(const uint8_t old_id[EDITORIAL_ID_BYTES], const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t operation) {
    editorial_pub_follow_op event = {.revision = 1u, .operation = operation, .channel = 1u, .remote_id_bytes = 6u};
    unsigned char bytes[sizeof event + 6u];
    memcpy(event.pub_id, pub_id, EDITORIAL_ID_BYTES);
    memcpy(event.old_pub_id, old_id, EDITORIAL_ID_BYTES);
    memcpy(event.post_id, late_post_id, EDITORIAL_ID_BYTES);
    memcpy(bytes, &event, sizeof event);
    memcpy(bytes + sizeof event, "remote", 6u);
    return pub_follow_bench_fold(EDITORIAL_PUB_FOLLOW_OP, bytes, sizeof bytes) == EVTEST_OK;
}

static bool withdrawn_fold_alert(const uint8_t pub_id[EDITORIAL_ID_BYTES]) {
    editorial_pub_follow_alert event = {.revision = 1u, .channel = 1u, .reason = EDITORIAL_FOLLOW_ALERT_CANCELLED};
    memcpy(event.pub_id, pub_id, EDITORIAL_ID_BYTES);
    memcpy(event.post_id, late_post_id, EDITORIAL_ID_BYTES);
    return pub_follow_bench_fold(EDITORIAL_PUB_FOLLOW_ALERT, &event, sizeof event) == EVTEST_OK;
}

static void t_withdrawn_late_a_withdrawn_post_that_goes_live_is_deleted(ctest_t *test) {
    editorial_pub_follow_op operation = {0};
    CHECK(test, withdrawn_late_open(EDITORIAL_CHAN_CAN_DELETE, EDITORIAL_POST_WITHDRAWN_STATE));
    CHECK(test, withdrawn_goes_live());
    CHECK_EQ_U64(test, pub_follow_bench_outputs(), 1u);
    CHECK_EQ_U64(test, withdrawn_outputs_of(EDITORIAL_PUB_FOLLOW_OP, (unsigned char *)&operation, sizeof operation), 1u);
    CHECK_EQ_U64(test, operation.operation, EDITORIAL_FOLLOW_OP_DELETE);
    CHECK_EQ_MEM(test, operation.pub_id, EDITORIAL_ID_BYTES, late_pub_id, EDITORIAL_ID_BYTES);
    CHECK_EQ_U64(test, operation.remote_id_bytes, 10u);
}

static void t_withdrawn_late_a_number_a_person_types_is_not_deleted(ctest_t *test) {
    for (uint32_t index = 0; index < 2u; index++) {
        editorial_pub_follow_alert alert = {0};
        CHECK(test, withdrawn_late_open(EDITORIAL_CHAN_CAN_DELETE, EDITORIAL_POST_WITHDRAWN_STATE));
        pub_follow_bench_pubs()->records[0].due_utc = index == 0 ? 1800000000 : 0;
        pub_follow_bench_pubs()->records[0].state = EDITORIAL_PUB_UNKNOWN_STATE;
        CHECK(test, withdrawn_told_live(EDITORIAL_PUB_ACTOR_PERSON));
        CHECK_EQ_U64(test, pub_follow_bench_outputs(), 1u);
        CHECK_EQ_U64(test, withdrawn_outputs_of(EDITORIAL_PUB_FOLLOW_ALERT, (unsigned char *)&alert, sizeof alert), 1u);
    }
}

static void t_withdrawn_late_without_delete_a_person_gets_the_alert(ctest_t *test) {
    editorial_pub_follow_alert alert = {0};
    CHECK(test, withdrawn_late_open(EDITORIAL_CHAN_CAN_EDIT, EDITORIAL_POST_WITHDRAWN_STATE));
    CHECK(test, withdrawn_goes_live());
    CHECK_EQ_U64(test, pub_follow_bench_outputs(), 1u);
    CHECK_EQ_U64(test, withdrawn_outputs_of(EDITORIAL_PUB_FOLLOW_ALERT, (unsigned char *)&alert, sizeof alert), 1u);
    CHECK_EQ_U64(test, alert.reason, EDITORIAL_FOLLOW_ALERT_CANCELLED);
    CHECK_EQ_MEM(test, alert.pub_id, EDITORIAL_ID_BYTES, late_pub_id, EDITORIAL_ID_BYTES);
}

static void t_withdrawn_late_the_second_report_asks_for_nothing_more(ctest_t *test) {
    CHECK(test, withdrawn_late_open(EDITORIAL_CHAN_CAN_DELETE, EDITORIAL_POST_WITHDRAWN_STATE));
    CHECK(test, withdrawn_fold_op(late_pub_id, late_pub_id, EDITORIAL_FOLLOW_OP_DELETE));
    CHECK(test, withdrawn_goes_live());
    CHECK_EQ_U64(test, pub_follow_bench_outputs(), 0u);
    CHECK(test, withdrawn_late_open(EDITORIAL_CHAN_CAN_DELETE, EDITORIAL_POST_WITHDRAWN_STATE));
    pub_follow_bench_pubs()->records[0].state = EDITORIAL_PUB_LIVE_STATE;
    CHECK(test, withdrawn_goes_live());
    CHECK_EQ_U64(test, pub_follow_bench_outputs(), 0u);
}

static void t_withdrawn_late_a_post_that_is_still_wanted_stays(ctest_t *test) {
    CHECK(test, withdrawn_late_open(EDITORIAL_CHAN_CAN_DELETE, EDITORIAL_POST_SCHEDULED_STATE));
    CHECK(test, withdrawn_goes_live());
    CHECK_EQ_U64(test, pub_follow_bench_outputs(), 0u);
}

static void t_withdrawn_late_an_edit_keeps_the_alert_of_the_withdrawal(ctest_t *test) {
    editorial_pub_follow_alert alert = {0};
    CHECK(test, withdrawn_late_open(EDITORIAL_CHAN_CAN_EDIT, EDITORIAL_POST_WITHDRAWN_STATE));
    CHECK(test, withdrawn_fold_op(late_old_id, late_pub_id, EDITORIAL_FOLLOW_OP_EDIT));
    CHECK(test, withdrawn_fold_alert(late_old_id));
    CHECK(test, withdrawn_goes_live());
    CHECK_EQ_U64(test, pub_follow_bench_outputs(), 2u);
    CHECK_EQ_U64(test, withdrawn_outputs_of(EDITORIAL_PUB_FOLLOW_ALERT, (unsigned char *)&alert, sizeof alert), 1u);
    CHECK_EQ_MEM(test, alert.pub_id, EDITORIAL_ID_BYTES, late_pub_id, EDITORIAL_ID_BYTES);
}

static void t_withdrawn_late_a_delete_takes_the_edited_message_with_it(ctest_t *test) {
    channels_ended ended = {.operation = CHANNELS_OP_DELETE, .channel = 1u, .result = CHANNELS_RESULT_LIVE};
    editorial_pub_follow_closed closed = {0};
    CHECK(test, withdrawn_late_open(EDITORIAL_CHAN_CAN_DELETE, EDITORIAL_POST_WITHDRAWN_STATE));
    CHECK(test, withdrawn_fold_op(late_old_id, late_pub_id, EDITORIAL_FOLLOW_OP_EDIT));
    CHECK(test, withdrawn_fold_op(late_old_id, late_old_id, EDITORIAL_FOLLOW_OP_DELETE));
    CHECK(test, withdrawn_goes_live());
    CHECK_EQ_U64(test, pub_follow_bench_outputs(), 1u);
    memcpy(ended.pub_id, late_old_id, EDITORIAL_ID_BYTES);
    CHECK_EQ_I64(test, pub_follow_bench_step(CHANNELS_ENDED, &ended, sizeof ended), EVTEST_OK);
    CHECK_EQ_U64(test, withdrawn_outputs_of(EDITORIAL_PUB_FOLLOW_CLOSED, (unsigned char *)&closed, sizeof closed), 2u);
    CHECK_EQ_MEM(test, closed.pub_id, EDITORIAL_ID_BYTES, late_pub_id, EDITORIAL_ID_BYTES);
    CHECK_EQ_U64(test, closed.reason, EDITORIAL_FOLLOW_CLOSED_WITHDRAWN);
}

static void t_withdrawn_late_a_new_text_does_not_keep_the_first_send(ctest_t *test) {
    static const uint8_t reasons[] = {EDITORIAL_WITHDRAW_PERSON, EDITORIAL_WITHDRAW_EVENT_CANCELLED};
    static const uint8_t told[] = {EDITORIAL_FOLLOW_ALERT_PERSON, EDITORIAL_FOLLOW_ALERT_CANCELLED};
    for (size_t index = 0; index < sizeof reasons; index++) {
        for (uint32_t can_delete = 0; can_delete < 2u; can_delete++) {
            editorial_pub_follow_alert alert = {0};
            CHECK(test, withdrawn_late_open(can_delete != 0u ? EDITORIAL_CHAN_CAN_DELETE : EDITORIAL_CHAN_CAN_EDIT, EDITORIAL_POST_DRAFT));
            memcpy(pub_follow_bench_content()->pubs[0].pub_id, late_pub_id, EDITORIAL_ID_BYTES);
            pub_follow_bench_content()->pubs[0].used = 1u;
            pub_follow_bench_content()->pubs[0].sent.withdrawn_for = reasons[index];
            CHECK(test, withdrawn_goes_live());
            CHECK_EQ_U64(test, pub_follow_bench_outputs(), 1u);
            CHECK_EQ_U64(test, withdrawn_outputs_of(EDITORIAL_PUB_FOLLOW_ALERT, (unsigned char *)&alert, sizeof alert), 1u - can_delete);
            CHECK_EQ_U64(test, alert.reason, can_delete != 0u ? 0u : told[index]);
        }
    }
}

static uint32_t withdrawn_stops_the_new_text(ctest_t *test, uint16_t flags, uint8_t post_state) {
    editorial_post_stale stale = {0};
    CHECK(test, withdrawn_late_open(flags, post_state));
    pub_follow_bench_posts()->entries[0].revision = 2u;
    memcpy(pub_follow_bench_content()->pubs[0].pub_id, late_pub_id, EDITORIAL_ID_BYTES);
    pub_follow_bench_content()->pubs[0].used = 1u;
    pub_follow_bench_content()->pubs[0].sent.withdrawn_for = EDITORIAL_WITHDRAW_PERSON;
    CHECK(test, withdrawn_goes_live());
    if (withdrawn_outputs_of(EDITORIAL_POST_STALE, (unsigned char *)&stale, sizeof stale) == 0u) return 0u;
    CHECK_EQ_MEM(test, stale.post_id, EDITORIAL_ID_BYTES, late_post_id, EDITORIAL_ID_BYTES);
    return stale.revision;
}

static void t_withdrawn_late_an_approved_new_text_waits_for_a_new_look(ctest_t *test) {
    const uint16_t both = EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE;
    CHECK_EQ_U64(test, withdrawn_stops_the_new_text(test, EDITORIAL_CHAN_CAN_EDIT, EDITORIAL_POST_APPROVED_STATE), 2u);
    CHECK_EQ_U64(test, withdrawn_stops_the_new_text(test, EDITORIAL_CHAN_CAN_EDIT, EDITORIAL_POST_SCHEDULED_STATE), 2u);
    CHECK_EQ_U64(test, withdrawn_stops_the_new_text(test, EDITORIAL_CHAN_CAN_EDIT, EDITORIAL_POST_DRAFT), 0u);
    CHECK_EQ_U64(test, withdrawn_stops_the_new_text(test, both, EDITORIAL_POST_APPROVED_STATE), 0u);
    CHECK_EQ_U64(test, withdrawn_stops_the_new_text(test, 0u, EDITORIAL_POST_APPROVED_STATE), 0u);
}

CTEST_SUITE("pub_follow_withdraw_late",
            {"an_approved_new_text_waits_for_a_new_look", t_withdrawn_late_an_approved_new_text_waits_for_a_new_look},
            {"a_new_text_does_not_keep_the_first_send", t_withdrawn_late_a_new_text_does_not_keep_the_first_send},
            {"a_withdrawn_post_that_goes_live_is_deleted", t_withdrawn_late_a_withdrawn_post_that_goes_live_is_deleted},
            {"a_number_a_person_types_is_not_deleted", t_withdrawn_late_a_number_a_person_types_is_not_deleted},
            {"without_delete_a_person_gets_the_alert", t_withdrawn_late_without_delete_a_person_gets_the_alert},
            {"the_second_report_asks_for_nothing_more", t_withdrawn_late_the_second_report_asks_for_nothing_more},
            {"a_post_that_is_still_wanted_stays", t_withdrawn_late_a_post_that_is_still_wanted_stays},
            {"an_edit_keeps_the_alert_of_the_withdrawal", t_withdrawn_late_an_edit_keeps_the_alert_of_the_withdrawal},
            {"a_delete_takes_the_edited_message_with_it", t_withdrawn_late_a_delete_takes_the_edited_message_with_it})
