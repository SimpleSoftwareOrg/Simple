#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/editorial/pub_follow/tests/pub_follow_bench.h"

enum { EDITED_CAN_BOTH = 3, EDITED_CAN_EDIT = 1 };

static uint8_t edited_post_id[EDITORIAL_ID_BYTES];
static uint8_t edited_pub_id[EDITORIAL_ID_BYTES];
static uint8_t edited_old_id[EDITORIAL_ID_BYTES];

static bool edited_open(uint16_t flags, const char *remote) {
    if (!pub_follow_bench_open()) return false;
    pub_follow_bench_id(edited_post_id, 0x10u, 1u);
    pub_follow_bench_id(edited_pub_id, 0x30u, 1u);
    pub_follow_bench_id(edited_old_id, 0x30u, 2u);
    pub_follow_bench_set_channel(1u, flags);
    pub_follow_bench_seed_post(edited_post_id, edited_post_id, 1u, EDITORIAL_POST_WITHDRAWN_STATE);
    pub_follow_bench_posts()->entries[0].reason = EDITORIAL_WITHDRAW_EVENT_CANCELLED;
    pub_follow_bench_posts()->entries[0].actor = EDITORIAL_ORIGIN_SYSTEM;
    pub_follow_bench_seed_pub(edited_pub_id, edited_post_id, remote);
    return true;
}

static bool edited_fold_op(const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t operation) {
    editorial_pub_follow_op event = {.revision = 1u, .operation = operation, .channel = 1u, .remote_id_bytes = 6u};
    unsigned char bytes[sizeof event + 6u];
    memcpy(event.pub_id, pub_id, EDITORIAL_ID_BYTES);
    memcpy(event.old_pub_id, edited_old_id, EDITORIAL_ID_BYTES);
    memcpy(event.post_id, edited_post_id, EDITORIAL_ID_BYTES);
    memcpy(bytes, &event, sizeof event);
    memcpy(bytes + sizeof event, "edited", 6u);
    return pub_follow_bench_fold(EDITORIAL_PUB_FOLLOW_OP, bytes, sizeof bytes) == EVTEST_OK;
}

static bool edited_status(const uint8_t pub_id[EDITORIAL_ID_BYTES], uint8_t status) {
    pub_follow_state *follow = pub_follow_bench_follow();
    for (uint32_t index = 0; index < follow->action_count; index++) {
        if (memcmp(follow->actions[index].pub_id, pub_id, EDITORIAL_ID_BYTES) != 0) continue;
        follow->actions[index].status = status;
        return true;
    }
    return false;
}

static bool edited_fold_alert(uint8_t reason) {
    editorial_pub_follow_alert event = {.revision = 1u, .channel = 1u, .reason = reason};
    memcpy(event.pub_id, edited_pub_id, EDITORIAL_ID_BYTES);
    memcpy(event.post_id, edited_post_id, EDITORIAL_ID_BYTES);
    return pub_follow_bench_fold(EDITORIAL_PUB_FOLLOW_ALERT, &event, sizeof event) == EVTEST_OK;
}

static bool edited_approves(uint32_t revision) {
    editorial_pub_follow_op event = {.revision = revision, .operation = EDITORIAL_FOLLOW_OP_EDIT, .channel = 1u, .remote_id_bytes = 6u};
    unsigned char bytes[sizeof event + 6u];
    pub_follow_bench_id(event.pub_id, 0x40u, revision);
    memcpy(event.old_pub_id, edited_pub_id, EDITORIAL_ID_BYTES);
    memcpy(event.post_id, edited_post_id, EDITORIAL_ID_BYTES);
    memcpy(bytes, &event, sizeof event);
    memcpy(bytes + sizeof event, "edited", 6u);
    return pub_follow_bench_fold(EDITORIAL_PUB_FOLLOW_OP, bytes, sizeof bytes) == EVTEST_OK;
}

static bool edited_stands(void) {
    return pub_follow_withdrawal_stands(pub_follow_bench_follow(), edited_pub_id, 1u);
}

static bool edited_withdraw(void) {
    editorial_post_withdrawn event = {.revision = 1u, .reason = EDITORIAL_WITHDRAW_EVENT_CANCELLED,
                                      .actor = EDITORIAL_ORIGIN_SYSTEM};
    memcpy(event.post_id, edited_post_id, EDITORIAL_ID_BYTES);
    return pub_follow_bench_step(EDITORIAL_POST_WITHDRAWN, &event, sizeof event) == EVTEST_OK;
}

static bool edited_goes_live(void) {
    editorial_pub_live live = {.live_utc = 1800000000, .channel = 1u, .actor = EDITORIAL_PUB_ACTOR_SYSTEM, .confirmed = 1u};
    memcpy(live.pub_id, edited_pub_id, EDITORIAL_ID_BYTES);
    return pub_follow_bench_step(EDITORIAL_PUB_LIVE, &live, sizeof live) == EVTEST_OK;
}

static uint32_t edited_outputs_of(uint16_t kind, void *bytes, uint32_t room) {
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

static uint32_t edited_deletes(void) {
    struct edited_seen {
        editorial_pub_follow_op event;
        char remote[6];
    } seen = {0};
    uint32_t found = edited_outputs_of(EDITORIAL_PUB_FOLLOW_OP, &seen, sizeof seen.event + sizeof seen.remote);
    if (found == 0u) return 0u;
    if (seen.event.operation != EDITORIAL_FOLLOW_OP_DELETE) return 100u;
    return memcmp(seen.event.pub_id, edited_pub_id, EDITORIAL_ID_BYTES) == 0 && memcmp(seen.remote, "edited", 6u) == 0 ? found : 100u;
}

static void t_edited_message_is_deleted_whatever_became_of_the_edit(ctest_t *test) {
    static const char *const remotes[2] = {"edited", NULL};
    for (uint8_t status = PUB_FOLLOW_STATUS_PENDING; status <= PUB_FOLLOW_STATUS_UNKNOWN; status++) {
        CHECK(test, edited_open(EDITED_CAN_BOTH, remotes[status % 2u]));
        CHECK(test, edited_fold_op(edited_pub_id, EDITORIAL_FOLLOW_OP_EDIT));
        CHECK(test, edited_status(edited_pub_id, status));
        CHECK(test, edited_withdraw());
        CHECK_EQ_U64(test, edited_deletes(), 1u);
        CHECK_EQ_U64(test, pub_follow_bench_outputs(), 1u);
        CHECK(test, edited_withdraw());
        CHECK_EQ_U64(test, pub_follow_bench_outputs(), 0u);
    }
}

static void t_edited_message_without_delete_is_told_to_a_person(ctest_t *test) {
    editorial_pub_follow_alert alert = {0};
    CHECK(test, edited_open(EDITED_CAN_EDIT, "edited"));
    CHECK(test, edited_fold_op(edited_pub_id, EDITORIAL_FOLLOW_OP_EDIT));
    CHECK(test, edited_status(edited_pub_id, PUB_FOLLOW_STATUS_APPLIED));
    CHECK(test, edited_withdraw());
    CHECK_EQ_U64(test, edited_outputs_of(EDITORIAL_PUB_FOLLOW_ALERT, &alert, sizeof alert), 1u);
    CHECK_EQ_U64(test, alert.reason, EDITORIAL_FOLLOW_ALERT_CANCELLED);
}

static void t_edited_alert_of_an_edit_does_not_stop_the_deletion(ctest_t *test) {
    static const uint32_t deletes[EDITORIAL_FOLLOW_ALERT_MAX + 1] = {0u, 1u, 0u, 0u, 1u, 0u, 1u, 1u};
    for (uint8_t reason = EDITORIAL_FOLLOW_ALERT_CHANGED; reason <= EDITORIAL_FOLLOW_ALERT_MAX; reason++) {
        CHECK(test, edited_open(EDITED_CAN_BOTH, "edited"));
        CHECK(test, edited_fold_alert(reason));
        CHECK(test, edited_withdraw());
        CHECK_EQ_U64(test, edited_deletes(), deletes[reason]);
    }
}

static uint8_t edited_left(void) {
    const pub_follow_facts facts = {.follow = pub_follow_bench_follow(), .pubs = pub_follow_bench_pubs(), .content = pub_follow_bench_content()};
    return pub_follow_left_deletion(&facts, &pub_follow_bench_posts()->entries[0]);
}

static void t_edited_what_became_of_the_deletion_is_told(ctest_t *test) {
    static const uint8_t told[] = {[PUB_FOLLOW_STATUS_PENDING] = PUB_FOLLOW_TAKEN_SOON, [PUB_FOLLOW_STATUS_IN_FLIGHT] = PUB_FOLLOW_TAKEN_SOON,
                                   [PUB_FOLLOW_STATUS_APPLIED] = PUB_FOLLOW_TAKEN_NOT, [PUB_FOLLOW_STATUS_FAILED] = PUB_FOLLOW_TAKEN_REFUSED,
                                   [PUB_FOLLOW_STATUS_UNKNOWN] = PUB_FOLLOW_TAKEN_UNKNOWN};
    CHECK(test, edited_open(EDITED_CAN_BOTH, "edited"));
    CHECK_EQ_U64(test, edited_left(), PUB_FOLLOW_TAKEN_NOT);
    CHECK(test, edited_fold_op(edited_pub_id, EDITORIAL_FOLLOW_OP_DELETE));
    for (uint8_t status = PUB_FOLLOW_STATUS_PENDING; status <= PUB_FOLLOW_STATUS_UNKNOWN; status++) {
        CHECK(test, edited_status(edited_pub_id, status));
        CHECK_EQ_U64(test, edited_left(), told[status]);
    }
}

static void t_edited_deletion_is_asked_once(ctest_t *test) {
    for (uint8_t status = PUB_FOLLOW_STATUS_PENDING; status <= PUB_FOLLOW_STATUS_WITHDRAWN; status++) {
        CHECK(test, edited_open(EDITED_CAN_BOTH, "edited"));
        CHECK(test, edited_fold_op(edited_pub_id, EDITORIAL_FOLLOW_OP_DELETE));
        CHECK(test, edited_status(edited_pub_id, status));
        CHECK(test, edited_withdraw());
        CHECK_EQ_U64(test, edited_deletes(), 0u);
        CHECK_EQ_U64(test, pub_follow_bench_outputs(), status == PUB_FOLLOW_STATUS_FAILED ? 1u : 0u);
    }
}

static void t_edited_given_up_deletion_is_told_after_every_withdrawal(ctest_t *test) {
    static const uint8_t reasons[] = {EDITORIAL_FOLLOW_ALERT_PERSON, EDITORIAL_FOLLOW_ALERT_PLACE_MOVED,
                                      EDITORIAL_FOLLOW_ALERT_CANNOT_DELETE};
    for (size_t index = 0; index < sizeof reasons; index++) {
        editorial_pub_follow_alert alert = {0};
        CHECK(test, edited_open(EDITED_CAN_BOTH, "edited"));
        CHECK(test, edited_fold_op(edited_pub_id, EDITORIAL_FOLLOW_OP_DELETE));
        CHECK(test, edited_fold_alert(reasons[index]));
        for (uint32_t round = 0; round < 2u; round++) {
            CHECK(test, edited_withdraw());
            CHECK_EQ_U64(test, pub_follow_bench_outputs(), 1u);
            CHECK_EQ_U64(test, edited_outputs_of(EDITORIAL_PUB_FOLLOW_ALERT, &alert, sizeof alert), 1u);
            CHECK_EQ_U64(test, alert.reason, reasons[index]);
        }
    }
}

static void t_edited_message_left_to_a_person_is_told_after_every_withdrawal(ctest_t *test) {
    CHECK(test, edited_open(EDITED_CAN_EDIT, "edited"));
    for (uint32_t round = 0; round < 3u; round++) {
        editorial_pub_follow_alert alert = {0};
        CHECK(test, edited_withdraw());
        CHECK_EQ_U64(test, edited_outputs_of(EDITORIAL_PUB_FOLLOW_ALERT, &alert, sizeof alert), 1u);
        CHECK_EQ_U64(test, alert.reason, EDITORIAL_FOLLOW_ALERT_CANCELLED);
    }
}

static void t_edited_late_edit_asks_for_what_the_first_deletion_missed(ctest_t *test) {
    static const uint32_t deletes[PUB_FOLLOW_STATUS_WITHDRAWN + 1] = {1u, 0u, 0u, 1u, 1u, 1u, 1u, 0u};
    for (uint8_t status = PUB_FOLLOW_STATUS_NONE; status <= PUB_FOLLOW_STATUS_WITHDRAWN; status++) {
        CHECK(test, edited_open(EDITED_CAN_BOTH, NULL));
        pub_follow_bench_pubs()->records[0].state = EDITORIAL_PUB_IN_FLIGHT_STATE;
        CHECK(test, edited_fold_op(edited_pub_id, EDITORIAL_FOLLOW_OP_EDIT));
        if (status != PUB_FOLLOW_STATUS_NONE) CHECK(test, edited_fold_op(edited_old_id, EDITORIAL_FOLLOW_OP_DELETE));
        if (status != PUB_FOLLOW_STATUS_NONE) CHECK(test, edited_status(edited_old_id, status));
        CHECK(test, edited_goes_live());
        CHECK_EQ_U64(test, edited_deletes(), deletes[status]);
    }
}

static bool edited_lands_beside(uint8_t deletion) {
    if (!edited_open(EDITED_CAN_BOTH, NULL)) return false;
    pub_follow_bench_pubs()->records[0].state = EDITORIAL_PUB_IN_FLIGHT_STATE;
    pub_follow_bench_posts()->entries[0].state = EDITORIAL_POST_DRAFT;
    if (!edited_fold_op(edited_pub_id, EDITORIAL_FOLLOW_OP_EDIT)) return false;
    if (deletion == PUB_FOLLOW_STATUS_NONE) return edited_goes_live();
    return edited_fold_op(edited_old_id, EDITORIAL_FOLLOW_OP_DELETE) && edited_status(edited_old_id, deletion) && edited_goes_live();
}

static bool edited_lands_after_withdrawal(void) {
    editorial_pub_follow_op event = {.revision = 2u, .operation = EDITORIAL_FOLLOW_OP_EDIT, .channel = 1u};
    editorial_pub_live live = {.live_utc = 1800000000, .channel = 1u, .actor = EDITORIAL_PUB_ACTOR_SYSTEM, .confirmed = 1u};
    pub_follow_state *follow = pub_follow_bench_follow();
    pub_follow_action *landing = &follow->actions[follow->action_count];
    pub_follow_bench_posts()->entries[0].state = EDITORIAL_POST_DRAFT;
    pub_follow_bench_seed_pub_rev(edited_old_id, edited_post_id, event.revision, NULL);
    pub_follow_bench_pubs()->records[1].state = EDITORIAL_PUB_IN_FLIGHT_STATE;
    *landing = (pub_follow_action){.revision = event.revision, .channel = 1u, .operation = CHANNELS_OP_EDIT, .status = PUB_FOLLOW_STATUS_IN_FLIGHT};
    memcpy(landing->pub_id, edited_old_id, EDITORIAL_ID_BYTES);
    memcpy(landing->old_pub_id, edited_pub_id, EDITORIAL_ID_BYTES);
    memcpy(landing->post_id, edited_post_id, EDITORIAL_ID_BYTES);
    follow->action_count += 1u;
    memcpy(live.pub_id, edited_old_id, EDITORIAL_ID_BYTES);
    return pub_follow_bench_step(EDITORIAL_PUB_LIVE, &live, sizeof live) == EVTEST_OK;
}

static void t_edited_change_that_lands_does_not_replace_a_message_that_goes(ctest_t *test) {
    for (uint8_t status = PUB_FOLLOW_STATUS_NONE; status <= PUB_FOLLOW_STATUS_IN_FLIGHT; status++) {
        const uint8_t *replaced = status != PUB_FOLLOW_STATUS_NONE ? edited_pub_id : edited_old_id;
        const uint8_t *kept = status != PUB_FOLLOW_STATUS_NONE ? edited_old_id : edited_pub_id;
        editorial_pub_follow_closed closed = {0};
        CHECK(test, edited_lands_beside(status));
        CHECK_EQ_U64(test, edited_outputs_of(EDITORIAL_PUB_FOLLOW_CLOSED, &closed, sizeof closed), 1u);
        CHECK_EQ_U64(test, closed.reason, EDITORIAL_FOLLOW_CLOSED_SUPERSEDED);
        CHECK_EQ_MEM(test, closed.pub_id, EDITORIAL_ID_BYTES, replaced, EDITORIAL_ID_BYTES);
        CHECK(test, pub_follow_mark_for(pub_follow_bench_follow(), replaced, 1u) != NULL);
        CHECK(test, pub_follow_mark_for(pub_follow_bench_follow(), kept, 1u) == NULL);
    }
}

static bool edited_ends(void) {
    channels_ended ended = {.operation = CHANNELS_OP_EDIT, .channel = 1u, .result = CHANNELS_RESULT_LIVE};
    memcpy(ended.pub_id, edited_pub_id, EDITORIAL_ID_BYTES);
    return pub_follow_bench_fold(CHANNELS_ENDED, &ended, sizeof ended) == EVTEST_OK;
}

static bool edited_deletion_is_given_up(void) {
    editorial_pub_follow_alert event = {.revision = 1u, .channel = 1u, .reason = EDITORIAL_FOLLOW_ALERT_CANNOT_DELETE};
    memcpy(event.pub_id, edited_old_id, EDITORIAL_ID_BYTES);
    memcpy(event.post_id, edited_post_id, EDITORIAL_ID_BYTES);
    return pub_follow_bench_fold(EDITORIAL_PUB_FOLLOW_ALERT, &event, sizeof event) == EVTEST_OK;
}

static void t_edited_alert_is_given_again_when_the_deletion_is_given_up_first(ctest_t *test) {
    editorial_pub_follow_alert alert = {0};
    CHECK(test, edited_open(EDITED_CAN_EDIT, NULL));
    pub_follow_bench_pubs()->records[0].state = EDITORIAL_PUB_IN_FLIGHT_STATE;
    CHECK(test, edited_fold_op(edited_pub_id, EDITORIAL_FOLLOW_OP_EDIT));
    CHECK(test, edited_fold_op(edited_old_id, EDITORIAL_FOLLOW_OP_DELETE));
    CHECK(test, edited_ends());
    CHECK(test, edited_deletion_is_given_up());
    CHECK(test, edited_goes_live());
    CHECK_EQ_U64(test, edited_outputs_of(EDITORIAL_PUB_FOLLOW_ALERT, &alert, sizeof alert), 1u);
    CHECK_EQ_MEM(test, alert.pub_id, EDITORIAL_ID_BYTES, edited_pub_id, EDITORIAL_ID_BYTES);
    CHECK_EQ_U64(test, alert.reason, EDITORIAL_FOLLOW_ALERT_CANCELLED);
    CHECK(test, pub_follow_mark_for(pub_follow_bench_follow(), edited_pub_id, 1u) == NULL);
    CHECK(test, pub_follow_mark_for(pub_follow_bench_follow(), edited_old_id, 1u) != NULL);
    CHECK(test, edited_stands());
}

static void t_edited_closed_change_stays_closed_when_the_deletion_is_given_up_later(ctest_t *test) {
    CHECK(test, edited_open(EDITED_CAN_EDIT, NULL));
    pub_follow_bench_pubs()->records[0].state = EDITORIAL_PUB_IN_FLIGHT_STATE;
    CHECK(test, edited_fold_op(edited_pub_id, EDITORIAL_FOLLOW_OP_EDIT));
    CHECK(test, edited_fold_op(edited_old_id, EDITORIAL_FOLLOW_OP_DELETE));
    CHECK(test, edited_goes_live());
    pub_follow_bench_pubs()->records[0].state = EDITORIAL_PUB_LIVE_STATE;
    CHECK(test, edited_deletion_is_given_up());
    CHECK(test, edited_withdraw());
    CHECK_EQ_U64(test, pub_follow_bench_outputs(), 0u);
    CHECK(test, pub_follow_mark_for(pub_follow_bench_follow(), edited_pub_id, 1u) != NULL);
}

static void t_edited_unknown_edit_goes_with_the_message(ctest_t *test) {
    static const uint32_t closes[PUB_FOLLOW_STATUS_UNKNOWN + 1] = {1u, 1u, 1u, 2u, 1u, 2u};
    channels_ended ended = {.operation = CHANNELS_OP_DELETE, .channel = 1u, .result = CHANNELS_RESULT_LIVE};
    editorial_pub_follow_closed closed;
    for (uint8_t status = PUB_FOLLOW_STATUS_PENDING; status <= PUB_FOLLOW_STATUS_UNKNOWN; status++) {
        CHECK(test, edited_open(EDITED_CAN_BOTH, NULL));
        CHECK(test, edited_fold_op(edited_pub_id, EDITORIAL_FOLLOW_OP_EDIT));
        CHECK(test, edited_status(edited_pub_id, status));
        CHECK(test, edited_fold_op(edited_old_id, EDITORIAL_FOLLOW_OP_DELETE));
        memcpy(ended.pub_id, edited_old_id, EDITORIAL_ID_BYTES);
        CHECK_EQ_I64(test, pub_follow_bench_step(CHANNELS_ENDED, &ended, sizeof ended), EVTEST_OK);
        CHECK_EQ_U64(test, edited_outputs_of(EDITORIAL_PUB_FOLLOW_CLOSED, &closed, sizeof closed), closes[status]);
    }
}

static void t_edited_deletion_closes_its_own_publication_once(ctest_t *test) {
    channels_ended ended = {.operation = CHANNELS_OP_DELETE, .channel = 1u, .result = CHANNELS_RESULT_LIVE};
    editorial_pub_follow_closed closed = {0};
    CHECK(test, edited_open(EDITED_CAN_BOTH, "edited"));
    CHECK(test, edited_fold_op(edited_pub_id, EDITORIAL_FOLLOW_OP_EDIT));
    CHECK(test, edited_status(edited_pub_id, PUB_FOLLOW_STATUS_APPLIED));
    CHECK(test, edited_withdraw());
    memcpy(ended.pub_id, edited_pub_id, EDITORIAL_ID_BYTES);
    CHECK_EQ_I64(test, pub_follow_bench_step(CHANNELS_ENDED, &ended, sizeof ended), EVTEST_OK);
    CHECK_EQ_U64(test, edited_outputs_of(EDITORIAL_PUB_FOLLOW_CLOSED, &closed, sizeof closed), 1u);
    CHECK_EQ_MEM(test, closed.pub_id, EDITORIAL_ID_BYTES, edited_pub_id, EDITORIAL_ID_BYTES);
}

static void edited_then(ctest_t *test, bool is_done, bool stands) {
    CHECK(test, is_done);
    CHECK_EQ_I64(test, edited_stands(), stands);
}

static void t_edited_only_a_new_approval_takes_the_withdrawal_back(ctest_t *test) {
    static const bool stands[EDITORIAL_FOLLOW_ALERT_MAX + 1] = {false, false, true, true, false, true, false, false, true, true};
    for (uint8_t reason = EDITORIAL_FOLLOW_ALERT_CHANGED; reason <= EDITORIAL_FOLLOW_ALERT_MAX; reason++) {
        CHECK(test, edited_open(EDITED_CAN_EDIT, "edited"));
        edited_then(test, edited_fold_alert(reason), stands[reason]);
        edited_then(test, edited_approves(2u), false);
        edited_then(test, edited_fold_alert(EDITORIAL_FOLLOW_ALERT_PERSON), true);
        edited_then(test, edited_approves(2u), true);
        edited_then(test, edited_approves(3u), false);
        CHECK(test, pub_follow_wanted_since_us(pub_follow_bench_follow(), edited_pub_id, 1u) != 0);
        edited_then(test, edited_fold_op(edited_pub_id, EDITORIAL_FOLLOW_OP_DELETE), false);
        CHECK_EQ_I64(test, pub_follow_wanted_since_us(pub_follow_bench_follow(), edited_pub_id, 1u), 0);
    }
}

static void t_edited_withdrawal_of_a_corrected_message_stands_too(ctest_t *test) {
    CHECK(test, edited_open(EDITED_CAN_EDIT, "edited"));
    edited_then(test, edited_fold_op(edited_pub_id, EDITORIAL_FOLLOW_OP_EDIT), false);
    edited_then(test, edited_withdraw(), true);
    edited_then(test, edited_approves(2u), false);
    edited_then(test, edited_withdraw(), true);
    edited_then(test, edited_fold_op(edited_pub_id, EDITORIAL_FOLLOW_OP_DELETE), false);
    edited_then(test, edited_fold_alert(EDITORIAL_FOLLOW_ALERT_PERSON), false);
}

static void t_edited_withdrawal_ends_when_the_message_is_said_to_be_gone(ctest_t *test) {
    for (uint8_t reason = EDITORIAL_FOLLOW_CLOSED_SUPERSEDED; reason <= EDITORIAL_FOLLOW_CLOSED_WITHDRAWN; reason++) {
        editorial_pub_follow_closed closed = {.channel = 1u, .reason = reason};
        const pub_follow_action *action;
        CHECK(test, edited_open(EDITED_CAN_EDIT, "edited"));
        CHECK(test, edited_withdraw());
        memcpy(closed.pub_id, edited_pub_id, EDITORIAL_ID_BYTES);
        memcpy(closed.post_id, edited_post_id, EDITORIAL_ID_BYTES);
        edited_then(test, pub_follow_bench_fold(EDITORIAL_PUB_FOLLOW_CLOSED, &closed, sizeof closed) == EVTEST_OK, false);
        action = pub_follow_action_for(pub_follow_bench_follow(), edited_pub_id, 1u);
        CHECK_EQ_I64(test, pub_follow_is_withdrawn(action), reason == EDITORIAL_FOLLOW_CLOSED_SUPERSEDED);
    }
}

static void t_edited_text_that_changes_nothing_leaves_the_withdrawal(ctest_t *test) {
    const pub_follow_action *action;
    CHECK(test, edited_open(EDITED_CAN_EDIT, "edited"));
    CHECK(test, edited_withdraw() && edited_fold_alert(EDITORIAL_FOLLOW_ALERT_CHANGED));
    action = pub_follow_action_for(pub_follow_bench_follow(), edited_pub_id, 1u);
    CHECK(test, edited_stands() && action->reason == EDITORIAL_FOLLOW_ALERT_CANCELLED);
    CHECK(test, edited_fold_alert(EDITORIAL_FOLLOW_ALERT_CHANGE_REFUSED) && !edited_stands());
}

static void t_edited_late_change_is_told_while_the_withdrawal_stands(ctest_t *test) {
    for (uint32_t approved = 0; approved < 2u; approved++) {
        editorial_pub_follow_alert alert = {0};
        CHECK(test, edited_open(EDITED_CAN_EDIT, NULL));
        CHECK(test, edited_fold_alert(EDITORIAL_FOLLOW_ALERT_REMOVED));
        CHECK(test, approved == 0u || edited_approves(3u));
        CHECK(test, edited_lands_after_withdrawal());
        CHECK_EQ_U64(test, edited_outputs_of(EDITORIAL_PUB_FOLLOW_ALERT, &alert, sizeof alert), approved == 0u ? 1u : 0u);
        if (approved != 0u) continue;
        CHECK_EQ_U64(test, alert.reason, EDITORIAL_FOLLOW_ALERT_REMOVED);
        CHECK_EQ_MEM(test, alert.pub_id, EDITORIAL_ID_BYTES, edited_old_id, EDITORIAL_ID_BYTES);
    }
}

static void t_edited_late_change_is_told_after_a_given_up_deletion(ctest_t *test) {
    static const uint8_t REASONS[] = {EDITORIAL_FOLLOW_ALERT_PERSON, EDITORIAL_FOLLOW_ALERT_CANNOT_DELETE, EDITORIAL_FOLLOW_ALERT_PLACE_MOVED};
    for (size_t index = 0; index < sizeof REASONS; index++) {
        editorial_pub_follow_alert alert = {0};
        CHECK(test, edited_open(EDITED_CAN_EDIT, NULL));
        CHECK(test, edited_fold_op(edited_pub_id, EDITORIAL_FOLLOW_OP_DELETE) && edited_fold_alert(REASONS[index]));
        CHECK(test, edited_lands_after_withdrawal());
        CHECK_EQ_U64(test, edited_outputs_of(EDITORIAL_PUB_FOLLOW_ALERT, &alert, sizeof alert), 1);
        CHECK_EQ_U64(test, alert.reason, REASONS[index]);
        CHECK_EQ_MEM(test, alert.pub_id, EDITORIAL_ID_BYTES, edited_old_id, EDITORIAL_ID_BYTES);
    }
}

static void t_edited_late_change_is_not_told_while_its_message_goes(ctest_t *test) {
    editorial_pub_follow_alert alert = {0};
    CHECK(test, edited_open(EDITED_CAN_EDIT, NULL));
    CHECK(test, edited_fold_op(edited_pub_id, EDITORIAL_FOLLOW_OP_DELETE));
    CHECK(test, edited_lands_after_withdrawal());
    CHECK_EQ_U64(test, edited_outputs_of(EDITORIAL_PUB_FOLLOW_ALERT, &alert, sizeof alert), 0);
}

CTEST_SUITE("pub_follow_withdraw_edited",
            {"what_became_of_the_deletion_is_told", t_edited_what_became_of_the_deletion_is_told},
            {"only_a_new_approval_takes_the_withdrawal_back", t_edited_only_a_new_approval_takes_the_withdrawal_back},
            {"withdrawal_of_a_corrected_message_stands_too", t_edited_withdrawal_of_a_corrected_message_stands_too},
            {"withdrawal_ends_when_the_message_is_said_to_be_gone", t_edited_withdrawal_ends_when_the_message_is_said_to_be_gone},
            {"text_that_changes_nothing_leaves_the_withdrawal", t_edited_text_that_changes_nothing_leaves_the_withdrawal},
            {"late_change_is_told_while_the_withdrawal_stands", t_edited_late_change_is_told_while_the_withdrawal_stands},
            {"late_change_is_told_after_a_given_up_deletion", t_edited_late_change_is_told_after_a_given_up_deletion},
            {"late_change_is_not_told_while_its_message_goes", t_edited_late_change_is_not_told_while_its_message_goes},
            {"message_is_deleted_whatever_became_of_the_edit", t_edited_message_is_deleted_whatever_became_of_the_edit},
            {"message_without_delete_is_told_to_a_person", t_edited_message_without_delete_is_told_to_a_person},
            {"alert_of_an_edit_does_not_stop_the_deletion", t_edited_alert_of_an_edit_does_not_stop_the_deletion},
            {"deletion_is_asked_once", t_edited_deletion_is_asked_once},
            {"late_edit_asks_for_what_the_first_deletion_missed", t_edited_late_edit_asks_for_what_the_first_deletion_missed},
            {"change_that_lands_does_not_replace_a_message_that_goes", t_edited_change_that_lands_does_not_replace_a_message_that_goes},
            {"alert_is_given_again_when_the_deletion_is_given_up_first",
             t_edited_alert_is_given_again_when_the_deletion_is_given_up_first},
            {"closed_change_stays_closed_when_the_deletion_is_given_up_later",
             t_edited_closed_change_stays_closed_when_the_deletion_is_given_up_later},
            {"unknown_edit_goes_with_the_message", t_edited_unknown_edit_goes_with_the_message},
            {"deletion_closes_its_own_publication_once", t_edited_deletion_closes_its_own_publication_once},
            {"given_up_deletion_is_told_after_every_withdrawal", t_edited_given_up_deletion_is_told_after_every_withdrawal},
            {"left_to_a_person_is_told_after_every_withdrawal", t_edited_message_left_to_a_person_is_told_after_every_withdrawal})
