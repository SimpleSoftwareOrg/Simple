#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/editorial/pub_follow/pub_follow.h"

static pub_follow_state fold_state;
static pub_follow_state replay_state;
static unsigned char fold_payload[256];

static void fold_identifier(uint8_t out[EDITORIAL_ID_BYTES], uint8_t tag, uint32_t number) {
    memset(out, 0, EDITORIAL_ID_BYTES);
    out[0] = tag;
    out[12] = (uint8_t)(number >> 24);
    out[13] = (uint8_t)(number >> 16);
    out[14] = (uint8_t)(number >> 8);
    out[15] = (uint8_t)number;
}

static editorial_pub_follow_op fold_make_op(uint32_t pub_number, uint32_t old_number, uint8_t operation,
                                            const char *remote) {
    editorial_pub_follow_op event;
    memset(&event, 0, sizeof event);
    fold_identifier(event.pub_id, 0x30u, pub_number);
    fold_identifier(event.old_pub_id, 0x30u, old_number);
    fold_identifier(event.post_id, 0x10u, pub_number);
    event.revision = 2u;
    event.channel = 1u;
    event.operation = operation;
    event.remote_id_bytes = (uint16_t)(remote != NULL ? strlen(remote) : 0u);
    return event;
}

static bool fold_op(pub_follow_state *state, const editorial_pub_follow_op *event, const char *remote) {
    ev_head head;
    uint32_t length = event->remote_id_bytes;
    memset(&head, 0, sizeof head);
    head.kind = EDITORIAL_PUB_FOLLOW_OP;
    head.len = (uint32_t)sizeof *event + length;
    memcpy(fold_payload, event, sizeof *event);
    if (length > 0 && remote != NULL) memcpy(fold_payload + sizeof *event, remote, length);
    return pub_follow_fold(state, &head, fold_payload);
}

static bool fold_fixed(pub_follow_state *state, uint16_t kind, const void *event, uint32_t length) {
    ev_head head;
    memset(&head, 0, sizeof head);
    head.kind = kind;
    head.len = length;
    return pub_follow_fold(state, &head, event);
}

static void t_fold_empty_and_null_accessors(ctest_t *test) {
    uint8_t identifier[EDITORIAL_ID_BYTES];
    fold_identifier(identifier, 0x30u, 1u);
    pub_follow_init(&fold_state);
    CHECK_EQ_U64(test, pub_follow_count(&fold_state), 0u);
    CHECK_EQ_U64(test, pub_follow_mark_count(&fold_state), 0u);
    CHECK_EQ_U64(test, pub_follow_dropped(&fold_state), 0u);
    CHECK(test, pub_follow_action_for(&fold_state, identifier, 1u) == NULL);
    CHECK(test, pub_follow_action_for_old(&fold_state, identifier, 1u) == NULL);
    CHECK(test, pub_follow_mark_for(&fold_state, identifier, 1u) == NULL);
    CHECK_EQ_U64(test, pub_follow_count(NULL), 0u);
    CHECK_EQ_U64(test, pub_follow_mark_count(NULL), 0u);
    CHECK_EQ_U64(test, pub_follow_dropped(NULL), 0u);
    CHECK(test, pub_follow_action_for(NULL, identifier, 1u) == NULL);
    CHECK(test, pub_follow_action_for(&fold_state, NULL, 1u) == NULL);
    CHECK(test, pub_follow_action_for_old(NULL, identifier, 1u) == NULL);
    CHECK(test, pub_follow_action_for_old(&fold_state, NULL, 1u) == NULL);
    CHECK(test, pub_follow_mark_for(NULL, identifier, 1u) == NULL);
    CHECK(test, pub_follow_mark_for(&fold_state, NULL, 1u) == NULL);
    pub_follow_init(NULL);
}

static void t_fold_an_empty_state_knows_no_lost_deletion(ctest_t *test) {
    uint8_t identifier[EDITORIAL_ID_BYTES];
    fold_identifier(identifier, 0x30u, 1u);
    pub_follow_init(&fold_state);
    CHECK(test, !pub_follow_deletion_lost(NULL, identifier, 1u));
    CHECK(test, !pub_follow_deletion_lost(&fold_state, identifier, 1u));
}

static void t_fold_op_edit_stores_action_and_updates(ctest_t *test) {
    editorial_pub_follow_op first = fold_make_op(1u, 2u, EDITORIAL_FOLLOW_OP_EDIT, "remote-one");
    editorial_pub_follow_op second = fold_make_op(1u, 3u, EDITORIAL_FOLLOW_OP_EDIT, "remote-two");
    editorial_pub_follow_op third = fold_make_op(4u, 5u, EDITORIAL_FOLLOW_OP_DELETE, "remote-three");
    const pub_follow_action *action;
    pub_follow_init(&fold_state);
    CHECK(test, fold_op(&fold_state, &first, "remote-one"));
    CHECK_EQ_U64(test, pub_follow_count(&fold_state), 1u);
    action = pub_follow_action_for(&fold_state, first.pub_id, 1u);
    CHECK(test, action != NULL);
    if (action == NULL) return;
    CHECK_EQ_U64(test, action->operation, CHANNELS_OP_EDIT);
    CHECK_EQ_U64(test, action->status, PUB_FOLLOW_STATUS_PENDING);
    CHECK_EQ_U64(test, action->revision, 2u);
    CHECK_EQ_U64(test, action->remote_id_bytes, 10u);
    CHECK_EQ_MEM(test, action->remote_id, 10u, "remote-one", 10u);
    CHECK_EQ_MEM(test, action->old_pub_id, EDITORIAL_ID_BYTES, first.old_pub_id, EDITORIAL_ID_BYTES);
    CHECK(test, pub_follow_action_for_old(&fold_state, first.old_pub_id, 1u) == action);
    CHECK(test, pub_follow_action_for(&fold_state, first.pub_id, 2u) == NULL);
    CHECK(test, fold_op(&fold_state, &second, "remote-two"));
    CHECK_EQ_U64(test, pub_follow_count(&fold_state), 1u);
    action = pub_follow_action_for(&fold_state, first.pub_id, 1u);
    CHECK_EQ_U64(test, action->remote_id_bytes, 10u);
    CHECK_EQ_MEM(test, action->remote_id, 10u, "remote-two", 10u);
    CHECK_EQ_MEM(test, action->old_pub_id, EDITORIAL_ID_BYTES, second.old_pub_id, EDITORIAL_ID_BYTES);
    CHECK(test, fold_op(&fold_state, &third, "remote-three"));
    CHECK_EQ_U64(test, pub_follow_count(&fold_state), 2u);
    CHECK_EQ_U64(test, pub_follow_action_for(&fold_state, third.pub_id, 1u)->operation, CHANNELS_OP_DELETE);
}

static void check_invalid_op_fields(ctest_t *test) {
    editorial_pub_follow_op valid = fold_make_op(1u, 2u, EDITORIAL_FOLLOW_OP_EDIT, "remote");
    editorial_pub_follow_op bad;
    bad = valid;
    memset(bad.pub_id, 0, EDITORIAL_ID_BYTES);
    CHECK(test, fold_op(&fold_state, &bad, "remote"));
    bad = valid;
    bad.reserved[0] = 1u;
    CHECK(test, fold_op(&fold_state, &bad, "remote"));
    bad = valid;
    bad.channel = 0u;
    CHECK(test, fold_op(&fold_state, &bad, "remote"));
    bad = valid;
    bad.operation = 9u;
    CHECK(test, fold_op(&fold_state, &bad, "remote"));
    bad = valid;
    bad.revision = 0u;
    CHECK(test, fold_op(&fold_state, &bad, "remote"));
}

static void check_invalid_alert_and_event(ctest_t *test) {
    editorial_pub_follow_op valid = fold_make_op(1u, 2u, EDITORIAL_FOLLOW_OP_EDIT, "remote");
    editorial_pub_follow_alert alert;
    ev_head head;
    memset(&alert, 0, sizeof alert);
    memcpy(alert.pub_id, valid.pub_id, EDITORIAL_ID_BYTES);
    memcpy(alert.post_id, valid.post_id, EDITORIAL_ID_BYTES);
    alert.reason = 0u;
    alert.channel = 1u;
    CHECK(test, fold_fixed(&fold_state, EDITORIAL_PUB_FOLLOW_ALERT, &alert, sizeof alert));
    memset(&head, 0, sizeof head);
    head.kind = 0xFFFFu;
    head.len = 0u;
    CHECK(test, !pub_follow_fold(&fold_state, &head, NULL));
    CHECK(test, !pub_follow_fold(NULL, &head, NULL));
}

static void t_fold_rejects_invalid_op_and_alert_records(ctest_t *test) {
    pub_follow_init(&fold_state);
    check_invalid_op_fields(test);
    check_invalid_alert_and_event(test);
    CHECK_EQ_U64(test, pub_follow_count(&fold_state), 0u);
    CHECK_EQ_U64(test, pub_follow_mark_count(&fold_state), 0u);
}

static void check_alert_creates_manual_action(ctest_t *test) {
    editorial_pub_follow_alert alert;
    memset(&alert, 0, sizeof alert);
    fold_identifier(alert.pub_id, 0x30u, 1u);
    fold_identifier(alert.post_id, 0x10u, 1u);
    fold_identifier(alert.event_id, 0x20u, 1u);
    alert.revision = 1u;
    alert.channel = 1u;
    alert.reason = EDITORIAL_FOLLOW_ALERT_REMOVED;
    CHECK(test, fold_fixed(&fold_state, EDITORIAL_PUB_FOLLOW_ALERT, &alert, sizeof alert));
    CHECK_EQ_U64(test, pub_follow_action_for(&fold_state, alert.pub_id, 1u)->status, PUB_FOLLOW_STATUS_MANUAL);
    CHECK_EQ_U64(test, pub_follow_action_for(&fold_state, alert.pub_id, 1u)->reason, EDITORIAL_FOLLOW_ALERT_REMOVED);
}

static void check_closed_marks_sticky(ctest_t *test) {
    editorial_pub_follow_closed closed;
    editorial_pub_follow_op edit = fold_make_op(3u, 4u, EDITORIAL_FOLLOW_OP_EDIT, "remote");
    const pub_follow_mark *mark;
    memset(&closed, 0, sizeof closed);
    fold_identifier(closed.pub_id, 0x30u, 4u);
    fold_identifier(closed.post_id, 0x10u, 3u);
    closed.channel = 1u;
    closed.reason = EDITORIAL_FOLLOW_CLOSED_SUPERSEDED;
    CHECK(test, fold_op(&fold_state, &edit, "remote"));
    CHECK(test, fold_fixed(&fold_state, EDITORIAL_PUB_FOLLOW_CLOSED, &closed, sizeof closed));
    mark = pub_follow_mark_for(&fold_state, closed.pub_id, 1u);
    CHECK(test, mark != NULL && mark->state == PUB_FOLLOW_MARK_SUPERSEDED);
    closed.reason = EDITORIAL_FOLLOW_CLOSED_WITHDRAWN;
    CHECK(test, fold_fixed(&fold_state, EDITORIAL_PUB_FOLLOW_CLOSED, &closed, sizeof closed));
    mark = pub_follow_mark_for(&fold_state, closed.pub_id, 1u);
    CHECK(test, mark != NULL && mark->state == PUB_FOLLOW_MARK_SUPERSEDED);
}

static void check_closed_mark_withdrawn_keeps_manual(ctest_t *test) {
    editorial_pub_follow_closed closed;
    const pub_follow_mark *mark;
    memset(&closed, 0, sizeof closed);
    fold_identifier(closed.pub_id, 0x30u, 1u);
    fold_identifier(closed.post_id, 0x10u, 1u);
    closed.channel = 1u;
    closed.reason = EDITORIAL_FOLLOW_CLOSED_WITHDRAWN;
    CHECK(test, fold_fixed(&fold_state, EDITORIAL_PUB_FOLLOW_CLOSED, &closed, sizeof closed));
    mark = pub_follow_mark_for(&fold_state, closed.pub_id, 1u);
    CHECK(test, mark != NULL && mark->state == PUB_FOLLOW_MARK_WITHDRAWN);
    CHECK_EQ_U64(test, pub_follow_action_for(&fold_state, closed.pub_id, 1u)->status, PUB_FOLLOW_STATUS_MANUAL);
}

static void t_fold_alert_and_closed_marks_are_sticky(ctest_t *test) {
    pub_follow_init(&fold_state);
    check_alert_creates_manual_action(test);
    check_closed_marks_sticky(test);
    check_closed_mark_withdrawn_keeps_manual(test);
}

static void t_fold_pub_events_track_action_status(ctest_t *test) {
    editorial_pub_follow_op edit = fold_make_op(10u, 11u, EDITORIAL_FOLLOW_OP_EDIT, "remote");
    editorial_pub_live live;
    editorial_pub_failed failed;
    editorial_pub_unknown unknown;
    pub_follow_init(&fold_state);
    CHECK(test, fold_op(&fold_state, &edit, "remote"));
    memset(&live, 0, sizeof live);
    memcpy(live.pub_id, edit.pub_id, EDITORIAL_ID_BYTES);
    live.channel = 1u;
    CHECK(test, fold_fixed(&fold_state, EDITORIAL_PUB_LIVE, &live, sizeof live));
    CHECK_EQ_U64(test, pub_follow_action_for(&fold_state, edit.pub_id, 1u)->status, PUB_FOLLOW_STATUS_APPLIED);
    CHECK_EQ_U64(test, pub_follow_mark_for(&fold_state, edit.old_pub_id, 1u)->state, PUB_FOLLOW_MARK_SUPERSEDED);
    edit = fold_make_op(12u, 13u, EDITORIAL_FOLLOW_OP_EDIT, "remote");
    CHECK(test, fold_op(&fold_state, &edit, "remote"));
    memset(&failed, 0, sizeof failed);
    memcpy(failed.pub_id, edit.pub_id, EDITORIAL_ID_BYTES);
    failed.channel = 1u;
    failed.outcome = 4u;
    CHECK(test, fold_fixed(&fold_state, EDITORIAL_PUB_FAILED, &failed, sizeof failed));
    CHECK_EQ_U64(test, pub_follow_action_for(&fold_state, edit.pub_id, 1u)->status, PUB_FOLLOW_STATUS_FAILED);
    edit = fold_make_op(14u, 15u, EDITORIAL_FOLLOW_OP_EDIT, "remote");
    CHECK(test, fold_op(&fold_state, &edit, "remote"));
    memset(&unknown, 0, sizeof unknown);
    memcpy(unknown.pub_id, edit.pub_id, EDITORIAL_ID_BYTES);
    unknown.channel = 1u;
    unknown.reason = 4u;
    CHECK(test, fold_fixed(&fold_state, EDITORIAL_PUB_UNKNOWN, &unknown, sizeof unknown));
    CHECK_EQ_U64(test, pub_follow_action_for(&fold_state, edit.pub_id, 1u)->status, PUB_FOLLOW_STATUS_UNKNOWN);
}

static void check_channel_delete_live_and_unknown(ctest_t *test) {
    editorial_pub_follow_op remove = fold_make_op(20u, 20u, EDITORIAL_FOLLOW_OP_DELETE, "remote");
    channels_started started;
    channels_ended ended;
    pub_follow_init(&fold_state);
    CHECK(test, fold_op(&fold_state, &remove, "remote"));
    memset(&started, 0, sizeof started);
    memcpy(started.pub_id, remove.pub_id, EDITORIAL_ID_BYTES);
    started.operation = CHANNELS_OP_DELETE; started.channel = 1u;
    CHECK(test, fold_fixed(&fold_state, CHANNELS_STARTED, &started, sizeof started));
    CHECK_EQ_U64(test, pub_follow_action_for(&fold_state, remove.pub_id, 1u)->status,
                 PUB_FOLLOW_STATUS_IN_FLIGHT);
    memset(&ended, 0, sizeof ended);
    memcpy(ended.pub_id, remove.pub_id, EDITORIAL_ID_BYTES);
    ended.operation = CHANNELS_OP_DELETE;
    ended.channel = 1u;
    ended.result = CHANNELS_RESULT_LIVE;
    CHECK(test, fold_fixed(&fold_state, CHANNELS_ENDED, &ended, sizeof ended));
    CHECK_EQ_U64(test, pub_follow_action_for(&fold_state, remove.pub_id, 1u)->status,
                 PUB_FOLLOW_STATUS_WITHDRAWN);
    CHECK_EQ_U64(test, pub_follow_mark_for(&fold_state, remove.pub_id, 1u)->state,
                 PUB_FOLLOW_MARK_WITHDRAWN);
    remove = fold_make_op(21u, 21u, EDITORIAL_FOLLOW_OP_DELETE, "remote");
    CHECK(test, fold_op(&fold_state, &remove, "remote"));
    memcpy(ended.pub_id, remove.pub_id, EDITORIAL_ID_BYTES);
    ended.result = CHANNELS_RESULT_UNKNOWN;
    ended.reason = 3u;
    CHECK(test, fold_fixed(&fold_state, CHANNELS_ENDED, &ended, sizeof ended));
    CHECK_EQ_U64(test, pub_follow_action_for(&fold_state, remove.pub_id, 1u)->status, PUB_FOLLOW_STATUS_UNKNOWN);
}

static void check_channel_delete_refused(ctest_t *test) {
    editorial_pub_follow_op remove = fold_make_op(22u, 22u, EDITORIAL_FOLLOW_OP_DELETE, "remote");
    channels_ended ended;
    CHECK(test, fold_op(&fold_state, &remove, "remote"));
    memset(&ended, 0, sizeof ended);
    memcpy(ended.pub_id, remove.pub_id, EDITORIAL_ID_BYTES);
    ended.operation = CHANNELS_OP_DELETE;
    ended.channel = 1u;
    ended.result = CHANNELS_RESULT_AUTH_REFUSED;
    CHECK(test, fold_fixed(&fold_state, CHANNELS_ENDED, &ended, sizeof ended));
    CHECK_EQ_U64(test, pub_follow_action_for(&fold_state, remove.pub_id, 1u)->status, PUB_FOLLOW_STATUS_PENDING);
    ended.result = CHANNELS_RESULT_CONTENT_REFUSED;
    CHECK(test, fold_fixed(&fold_state, CHANNELS_ENDED, &ended, sizeof ended));
    CHECK_EQ_U64(test, pub_follow_action_for(&fold_state, remove.pub_id, 1u)->status, PUB_FOLLOW_STATUS_FAILED);
    ended.operation = CHANNELS_OP_EDIT;
    CHECK(test, fold_fixed(&fold_state, CHANNELS_ENDED, &ended, sizeof ended));
    CHECK_EQ_U64(test, pub_follow_action_for(&fold_state, remove.pub_id, 1u)->status, PUB_FOLLOW_STATUS_FAILED);
}

static void t_fold_channel_events_track_delete_and_unknown(ctest_t *test) {
    check_channel_delete_live_and_unknown(test);
    check_channel_delete_refused(test);
}

static void t_fold_capacity_clamps_and_drops(ctest_t *test) {
    editorial_pub_follow_op extra = fold_make_op(4000u, 4001u, EDITORIAL_FOLLOW_OP_EDIT, "remote");
    editorial_pub_follow_closed closed;
    pub_follow_init(&fold_state);
    fold_state.action_count = PUB_FOLLOW_ACTION_CAP;
    fold_state.mark_count = PUB_FOLLOW_MARK_CAP;
    CHECK(test, fold_op(&fold_state, &extra, "remote"));
    CHECK_EQ_U64(test, pub_follow_count(&fold_state), PUB_FOLLOW_ACTION_CAP);
    CHECK_EQ_U64(test, pub_follow_dropped(&fold_state), 1u);
    memset(&closed, 0, sizeof closed);
    memcpy(closed.pub_id, extra.pub_id, EDITORIAL_ID_BYTES);
    memcpy(closed.post_id, extra.post_id, EDITORIAL_ID_BYTES);
    closed.channel = 1u;
    closed.reason = EDITORIAL_FOLLOW_CLOSED_SUPERSEDED;
    CHECK(test, fold_fixed(&fold_state, EDITORIAL_PUB_FOLLOW_CLOSED, &closed, sizeof closed));
    CHECK_EQ_U64(test, pub_follow_mark_count(&fold_state), PUB_FOLLOW_MARK_CAP);
    CHECK_EQ_U64(test, pub_follow_dropped(&fold_state), 2u);
    fold_state.action_count = PUB_FOLLOW_ACTION_CAP + 10u;
    fold_state.mark_count = PUB_FOLLOW_MARK_CAP + 10u;
    CHECK_EQ_U64(test, pub_follow_count(&fold_state), PUB_FOLLOW_ACTION_CAP);
    CHECK_EQ_U64(test, pub_follow_mark_count(&fold_state), PUB_FOLLOW_MARK_CAP);
}

static bool fold_sequence(pub_follow_state *state) {
    editorial_pub_follow_op edit = fold_make_op(30u, 31u, EDITORIAL_FOLLOW_OP_EDIT, "remote");
    editorial_pub_follow_closed closed;
    editorial_pub_live live;
    if (!fold_op(state, &edit, "remote")) return false;
    memset(&live, 0, sizeof live);
    memcpy(live.pub_id, edit.pub_id, EDITORIAL_ID_BYTES);
    live.channel = 1u;
    if (!fold_fixed(state, EDITORIAL_PUB_LIVE, &live, sizeof live)) return false;
    memset(&closed, 0, sizeof closed);
    memcpy(closed.pub_id, edit.old_pub_id, EDITORIAL_ID_BYTES);
    memcpy(closed.post_id, edit.post_id, EDITORIAL_ID_BYTES);
    closed.channel = 1u;
    closed.reason = EDITORIAL_FOLLOW_CLOSED_SUPERSEDED;
    return fold_fixed(state, EDITORIAL_PUB_FOLLOW_CLOSED, &closed, sizeof closed);
}

static void t_fold_replay_rebuilds_same_state(ctest_t *test) {
    pub_follow_init(&fold_state);
    pub_follow_init(&replay_state);
    CHECK(test, fold_sequence(&fold_state));
    CHECK(test, fold_sequence(&replay_state));
    CHECK_EQ_U64(test, pub_follow_count(&fold_state), 1u);
    CHECK_EQ_U64(test, pub_follow_mark_count(&fold_state), 1u);
    CHECK(test, memcmp(&fold_state, &replay_state, sizeof fold_state) == 0);
}

CTEST_SUITE("pub_follow_fold",
            {"empty_and_null_accessors", t_fold_empty_and_null_accessors},
            {"an_empty_state_knows_no_lost_deletion", t_fold_an_empty_state_knows_no_lost_deletion},
            {"op_edit_stores_action_and_updates", t_fold_op_edit_stores_action_and_updates},
            {"rejects_invalid_op_and_alert_records", t_fold_rejects_invalid_op_and_alert_records},
            {"alert_and_closed_marks_are_sticky", t_fold_alert_and_closed_marks_are_sticky},
            {"pub_events_track_action_status", t_fold_pub_events_track_action_status},
            {"channel_events_track_delete_and_unknown", t_fold_channel_events_track_delete_and_unknown},
            {"capacity_clamps_and_drops", t_fold_capacity_clamps_and_drops},
            {"replay_rebuilds_same_state", t_fold_replay_rebuilds_same_state})
