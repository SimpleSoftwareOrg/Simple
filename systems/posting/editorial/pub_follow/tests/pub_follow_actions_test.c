#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/editorial/catalog/editorial_catalog.h"
#include "systems/posting/editorial/pub_follow/pub_follow.h"
#include "systems/posting/editorial/pub_follow/tests/pub_follow_bench.h"

static unsigned char action_payload[512];

static uint32_t outputs_of_kind(uint16_t kind) {
    uint32_t found = 0;
    uint32_t count = pub_follow_bench_outputs();
    for (uint32_t index = 0; index < count; index++) {
        ev_head head;
        const unsigned char *payload = NULL;
        if (pub_follow_bench_output(index, &head, &payload) && head.kind == kind) found += 1u;
    }
    return found;
}

static bool output_of_kind(uint16_t kind, uint32_t nth, ev_head *head, const unsigned char **payload) {
    uint32_t found = 0;
    uint32_t count = pub_follow_bench_outputs();
    for (uint32_t index = 0; index < count; index++) {
        ev_head current;
        const unsigned char *current_payload = NULL;
        if (!pub_follow_bench_output(index, &current, &current_payload)) continue;
        if (current.kind != kind) continue;
        if (found == nth) {
            *head = current;
            *payload = current_payload;
            return true;
        }
        found += 1u;
    }
    return false;
}

static void follow_identifier(uint8_t out[EDITORIAL_ID_BYTES], uint8_t tag, uint32_t number) {
    memset(out, 0, EDITORIAL_ID_BYTES);
    out[0] = tag;
    out[12] = (uint8_t)(number >> 24);
    out[13] = (uint8_t)(number >> 16);
    out[14] = (uint8_t)(number >> 8);
    out[15] = (uint8_t)number;
}

static bool fold_follow_op(const editorial_pub_follow_op *operation, const char *remote) {
    uint32_t length = operation->remote_id_bytes;
    uint32_t total = (uint32_t)sizeof *operation + length;
    memcpy(action_payload, operation, sizeof *operation);
    if (length > 0 && remote != NULL) memcpy(action_payload + sizeof *operation, remote, length);
    return pub_follow_bench_fold(EDITORIAL_PUB_FOLLOW_OP, action_payload, total) == EVTEST_OK;
}

static editorial_pub_follow_op make_follow_op(uint32_t pub_number, uint32_t old_number, uint8_t kind,
                                              const char *remote) {
    editorial_pub_follow_op operation;
    memset(&operation, 0, sizeof operation);
    follow_identifier(operation.pub_id, 0x30u, pub_number);
    follow_identifier(operation.old_pub_id, 0x30u, old_number);
    follow_identifier(operation.post_id, 0x10u, pub_number);
    operation.revision = 2u;
    operation.channel = 1u;
    operation.operation = kind;
    operation.remote_id_bytes = (uint16_t)(remote != NULL ? strlen(remote) : 0u);
    return operation;
}

static void t_attention_changed_emits_post_stale(ctest_t *test) {
    editorial_pub_attention attention;
    editorial_post_stale stale;
    ev_head head;
    const unsigned char *payload = NULL;
    uint8_t post_id[EDITORIAL_ID_BYTES], pub_id[EDITORIAL_ID_BYTES];
    CHECK(test, pub_follow_bench_open());
    follow_identifier(post_id, 0x10u, 1u);
    follow_identifier(pub_id, 0x30u, 1u);
    pub_follow_bench_seed_post(post_id, post_id, 1u, EDITORIAL_POST_APPROVED_STATE);
    pub_follow_bench_seed_pub(pub_id, post_id, "remote-old");
    memset(&attention, 0, sizeof attention);
    memcpy(attention.pub_id, pub_id, EDITORIAL_ID_BYTES);
    memcpy(attention.post_id, post_id, EDITORIAL_ID_BYTES);
    attention.revision = 1u;
    attention.channel = 1u;
    attention.reason = EDITORIAL_ATTENTION_EVENT_CHANGED;
    CHECK_EQ_I64(test, pub_follow_bench_step(EDITORIAL_PUB_ATTENTION_NEEDED, &attention, sizeof attention), EVTEST_OK);
    CHECK_EQ_U64(test, pub_follow_bench_outputs(), 1u);
    CHECK(test, output_of_kind(EDITORIAL_POST_STALE, 0u, &head, &payload));
    memcpy(&stale, payload, sizeof stale);
    CHECK_EQ_U64(test, head.len, sizeof stale);
    CHECK_EQ_U64(test, stale.reason, EDITORIAL_STALE_EVENT_CHANGED);
    CHECK_EQ_U64(test, stale.revision, 1u);
    CHECK_EQ_MEM(test, stale.post_id, EDITORIAL_ID_BYTES, post_id, EDITORIAL_ID_BYTES);
}

static void t_attention_ignores_other_reasons_and_missing_live(ctest_t *test) {
    editorial_pub_attention attention;
    uint8_t post_id[EDITORIAL_ID_BYTES], pub_id[EDITORIAL_ID_BYTES];
    CHECK(test, pub_follow_bench_open());
    follow_identifier(post_id, 0x10u, 1u);
    follow_identifier(pub_id, 0x30u, 1u);
    memset(&attention, 0, sizeof attention);
    memcpy(attention.pub_id, pub_id, EDITORIAL_ID_BYTES);
    memcpy(attention.post_id, post_id, EDITORIAL_ID_BYTES);
    attention.revision = 1u;
    attention.channel = 1u;
    attention.reason = EDITORIAL_ATTENTION_EVENT_CHANGED;
    CHECK_EQ_I64(test, pub_follow_bench_step(EDITORIAL_PUB_ATTENTION_NEEDED, &attention, sizeof attention), EVTEST_OK);
    CHECK_EQ_U64(test, pub_follow_bench_outputs(), 0u);
    pub_follow_bench_seed_post(post_id, post_id, 1u, EDITORIAL_POST_APPROVED_STATE);
    pub_follow_bench_seed_pub(pub_id, post_id, "remote-old");
    attention.reason = EDITORIAL_ATTENTION_EVENT_REMOVED;
    CHECK_EQ_I64(test, pub_follow_bench_step(EDITORIAL_PUB_ATTENTION_NEEDED, &attention, sizeof attention), EVTEST_OK);
    CHECK_EQ_U64(test, pub_follow_bench_outputs(), 0u);
}

static void t_attention_changed_emits_post_stale_and_edit_wanted(ctest_t *test) {
    editorial_pub_attention attention;
    editorial_draft_wanted request;
    ev_head head;
    const unsigned char *payload = NULL;
    uint8_t post_id[EDITORIAL_ID_BYTES], event_id[EDITORIAL_ID_BYTES], pub_id[EDITORIAL_ID_BYTES];
    CHECK(test, pub_follow_bench_open());
    follow_identifier(post_id, 0x10u, 1u);
    follow_identifier(event_id, 0x20u, 1u);
    follow_identifier(pub_id, 0x30u, 1u);
    pub_follow_bench_seed_post(post_id, event_id, 3u, EDITORIAL_POST_APPROVED_STATE);
    pub_follow_bench_seed_pub_rev(pub_id, post_id, 3u, "remote-old");
    pub_follow_bench_seed_draft(event_id, "Changed body");
    memset(&attention, 0, sizeof attention);
    memcpy(attention.pub_id, pub_id, EDITORIAL_ID_BYTES);
    memcpy(attention.post_id, post_id, EDITORIAL_ID_BYTES);
    attention.revision = 3u;
    attention.channel = 1u;
    attention.reason = EDITORIAL_ATTENTION_EVENT_CHANGED;
    CHECK_EQ_I64(test, pub_follow_bench_step(EDITORIAL_PUB_ATTENTION_NEEDED, &attention, sizeof attention), EVTEST_OK);
    CHECK_EQ_U64(test, pub_follow_bench_outputs(), 2u);
    CHECK(test, output_of_kind(EDITORIAL_EDIT_WANTED, 0u, &head, &payload));
    memcpy(&request, payload, sizeof request);
    CHECK_EQ_U64(test, request.revision, 4u);
    CHECK_EQ_MEM(test, request.post_id, EDITORIAL_ID_BYTES, post_id, EDITORIAL_ID_BYTES);
    CHECK_EQ_MEM(test, request.event_id, EDITORIAL_ID_BYTES, event_id, EDITORIAL_ID_BYTES);
    CHECK_EQ_U64(test, request.text_bytes, 12u);
    CHECK_EQ_MEM(test, payload + sizeof request, 12u, "Changed body", 12u);
}

static void t_attention_missing_draft_emits_stale_only(ctest_t *test) {
    editorial_pub_attention attention;
    editorial_post_stale stale;
    ev_head head;
    const unsigned char *payload = NULL;
    uint8_t post_id[EDITORIAL_ID_BYTES], pub_id[EDITORIAL_ID_BYTES];
    CHECK(test, pub_follow_bench_open());
    follow_identifier(post_id, 0x10u, 1u);
    follow_identifier(pub_id, 0x30u, 1u);
    pub_follow_bench_seed_post(post_id, post_id, 1u, EDITORIAL_POST_SCHEDULED_STATE);
    pub_follow_bench_seed_pub(pub_id, post_id, "remote-old");
    memset(&attention, 0, sizeof attention);
    memcpy(attention.pub_id, pub_id, EDITORIAL_ID_BYTES);
    memcpy(attention.post_id, post_id, EDITORIAL_ID_BYTES);
    attention.revision = 1u;
    attention.channel = 1u;
    attention.reason = EDITORIAL_ATTENTION_EVENT_CHANGED;
    CHECK_EQ_I64(test, pub_follow_bench_step(EDITORIAL_PUB_ATTENTION_NEEDED, &attention, sizeof attention), EVTEST_OK);
    CHECK_EQ_U64(test, pub_follow_bench_outputs(), 1u);
    CHECK(test, output_of_kind(EDITORIAL_POST_STALE, 0u, &head, &payload));
    memcpy(&stale, payload, sizeof stale);
    CHECK_EQ_U64(test, stale.revision, 1u);
    CHECK_EQ_U64(test, outputs_of_kind(EDITORIAL_EDIT_WANTED), 0u);
}

static void check_pub_due(ctest_t *test, const uint8_t post_id[EDITORIAL_ID_BYTES], uint32_t revision) {
    editorial_pub_due due;
    ev_head head;
    const unsigned char *payload = NULL;
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    CHECK(test, output_of_kind(EDITORIAL_PUB_DUE, 0u, &head, &payload));
    memcpy(&due, payload, sizeof due);
    CHECK(test, publications_key(post_id, revision, 1u, pub_id));
    CHECK_EQ_MEM(test, due.pub_id, EDITORIAL_ID_BYTES, pub_id, EDITORIAL_ID_BYTES);
    CHECK_EQ_U64(test, due.revision, revision);
}

static void check_edit_operation(ctest_t *test, const char *remote) {
    editorial_pub_follow_op operation;
    ev_head head;
    const unsigned char *payload = NULL;
    uint32_t len = (uint32_t)strlen(remote);
    CHECK(test, output_of_kind(EDITORIAL_PUB_FOLLOW_OP, 0u, &head, &payload));
    memcpy(&operation, payload, sizeof operation);
    CHECK_EQ_U64(test, operation.operation, CHANNELS_OP_EDIT);
    CHECK_EQ_U64(test, operation.remote_id_bytes, len);
    CHECK_EQ_MEM(test, payload + sizeof operation, len, remote, len);
}

static void check_address_operation(ctest_t *test, const uint8_t post_id[EDITORIAL_ID_BYTES], const char *url) {
    channels_address address;
    ev_head head;
    const unsigned char *payload = NULL;
    uint8_t pub_id[EDITORIAL_ID_BYTES];
    uint32_t len = (uint32_t)strlen(url);
    CHECK(test, output_of_kind(CHANNELS_ADDRESS, 0u, &head, &payload));
    memcpy(&address, payload, sizeof address);
    CHECK(test, publications_key(post_id, 2u, 1u, pub_id));
    CHECK_EQ_MEM(test, address.pub_id, EDITORIAL_ID_BYTES, pub_id, EDITORIAL_ID_BYTES);
    CHECK_EQ_U64(test, head.len, sizeof address + len);
    CHECK_EQ_MEM(test, payload + sizeof address, len, url, len);
}

static void t_approved_with_edit_flag_emits_due_operation_and_address(ctest_t *test) {
    editorial_post_approved approved;
    uint8_t post_id[EDITORIAL_ID_BYTES], event_id[EDITORIAL_ID_BYTES], old_pub_id[EDITORIAL_ID_BYTES];
    static const char url[] = "https://example.test/p/1";
    CHECK(test, pub_follow_bench_open());
    follow_identifier(post_id, 0x10u, 1u);
    follow_identifier(event_id, 0x20u, 1u);
    follow_identifier(old_pub_id, 0x30u, 1u);
    pub_follow_bench_set_channel(1u, EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE);
    pub_follow_bench_seed_post(post_id, event_id, 2u, EDITORIAL_POST_APPROVED_STATE);
    pub_follow_bench_seed_pub(old_pub_id, post_id, "remote-old");
    memcpy(pub_follow_bench_pubs()->urls[0], url, sizeof url - 1u);
    pub_follow_bench_pubs()->records[0].url_bytes = (uint16_t)(sizeof url - 1u);
    memset(&approved, 0, sizeof approved);
    memcpy(approved.post_id, post_id, EDITORIAL_ID_BYTES);
    approved.revision = 2u;
    approved.person = 9u;
    CHECK_EQ_I64(test, pub_follow_bench_step(EDITORIAL_POST_APPROVED, &approved, sizeof approved), EVTEST_OK);
    CHECK_EQ_U64(test, outputs_of_kind(EDITORIAL_PUB_DUE), 1u);
    CHECK_EQ_U64(test, outputs_of_kind(EDITORIAL_PUB_FOLLOW_OP), 1u);
    CHECK_EQ_U64(test, outputs_of_kind(CHANNELS_ADDRESS), 1u);
    check_pub_due(test, post_id, 2u);
    check_edit_operation(test, "remote-old");
    check_address_operation(test, post_id, url);
}

static void t_approved_without_edit_capability_alerts(ctest_t *test) {
    editorial_post_approved approved;
    editorial_pub_follow_alert alert;
    ev_head head;
    const unsigned char *payload = NULL;
    uint8_t post_id[EDITORIAL_ID_BYTES];
    uint8_t event_id[EDITORIAL_ID_BYTES];
    uint8_t old_pub_id[EDITORIAL_ID_BYTES];
    CHECK(test, pub_follow_bench_open());
    follow_identifier(post_id, 0x10u, 1u);
    follow_identifier(event_id, 0x20u, 1u);
    follow_identifier(old_pub_id, 0x30u, 1u);
    pub_follow_bench_seed_post(post_id, event_id, 2u, EDITORIAL_POST_APPROVED_STATE);
    pub_follow_bench_seed_pub(old_pub_id, post_id, "remote-old");
    memset(&approved, 0, sizeof approved);
    memcpy(approved.post_id, post_id, EDITORIAL_ID_BYTES);
    approved.revision = 2u;
    approved.person = 9u;
    CHECK_EQ_I64(test, pub_follow_bench_step(EDITORIAL_POST_APPROVED, &approved, sizeof approved), EVTEST_OK);
    CHECK_EQ_U64(test, pub_follow_bench_outputs(), 1u);
    CHECK(test, pub_follow_bench_output(0u, &head, &payload));
    CHECK_EQ_U64(test, head.kind, EDITORIAL_PUB_FOLLOW_ALERT);
    CHECK(test, output_of_kind(EDITORIAL_PUB_FOLLOW_ALERT, 0u, &head, &payload));
    memcpy(&alert, payload, sizeof alert);
    CHECK_EQ_U64(test, alert.reason, EDITORIAL_FOLLOW_ALERT_CHANGED);
    CHECK_EQ_U64(test, alert.channel, 1u);
    CHECK_EQ_MEM(test, alert.pub_id, EDITORIAL_ID_BYTES, old_pub_id, EDITORIAL_ID_BYTES);
    CHECK_EQ_MEM(test, alert.post_id, EDITORIAL_ID_BYTES, post_id, EDITORIAL_ID_BYTES);
    CHECK_EQ_MEM(test, alert.event_id, EDITORIAL_ID_BYTES, event_id, EDITORIAL_ID_BYTES);
}

static void t_approved_without_remote_or_older_revision_alerts_once(ctest_t *test) {
    editorial_post_approved approved;
    uint8_t post_id[EDITORIAL_ID_BYTES];
    uint8_t event_id[EDITORIAL_ID_BYTES];
    uint8_t old_pub_id[EDITORIAL_ID_BYTES];
    CHECK(test, pub_follow_bench_open());
    follow_identifier(post_id, 0x10u, 1u);
    follow_identifier(event_id, 0x20u, 1u);
    follow_identifier(old_pub_id, 0x30u, 1u);
    pub_follow_bench_set_channel(1u, EDITORIAL_CHAN_CAN_EDIT);
    pub_follow_bench_seed_post(post_id, event_id, 2u, EDITORIAL_POST_APPROVED_STATE);
    pub_follow_bench_seed_pub(old_pub_id, post_id, "");
    memset(&approved, 0, sizeof approved);
    memcpy(approved.post_id, post_id, EDITORIAL_ID_BYTES);
    approved.revision = 2u;
    approved.person = 9u;
    CHECK_EQ_I64(test, pub_follow_bench_step(EDITORIAL_POST_APPROVED, &approved, sizeof approved), EVTEST_OK);
    CHECK_EQ_U64(test, outputs_of_kind(EDITORIAL_PUB_FOLLOW_ALERT), 1u);
    CHECK_EQ_U64(test, outputs_of_kind(EDITORIAL_PUB_FOLLOW_OP), 0u);
    approved.revision = 1u;
    CHECK_EQ_I64(test, pub_follow_bench_step(EDITORIAL_POST_APPROVED, &approved, sizeof approved), EVTEST_OK);
    CHECK_EQ_U64(test, pub_follow_bench_outputs(), 0u);
}

static void check_delete_operation(ctest_t *test, uint32_t nth, const uint8_t pub_id[EDITORIAL_ID_BYTES],
                                   const char *remote) {
    editorial_pub_follow_op operation;
    ev_head head;
    const unsigned char *payload = NULL;
    uint32_t len = (uint32_t)strlen(remote);
    CHECK(test, output_of_kind(EDITORIAL_PUB_FOLLOW_OP, nth, &head, &payload));
    memcpy(&operation, payload, sizeof operation);
    CHECK_EQ_U64(test, operation.operation, CHANNELS_OP_DELETE);
    CHECK_EQ_MEM(test, operation.pub_id, EDITORIAL_ID_BYTES, pub_id, EDITORIAL_ID_BYTES);
    CHECK_EQ_MEM(test, operation.old_pub_id, EDITORIAL_ID_BYTES, pub_id, EDITORIAL_ID_BYTES);
    CHECK_EQ_U64(test, operation.remote_id_bytes, len);
    CHECK_EQ_MEM(test, payload + sizeof operation, len, remote, len);
}

static void check_follow_channel(ctest_t *test, uint32_t nth, uint8_t channel) {
    editorial_pub_follow_op operation;
    ev_head head;
    const unsigned char *payload = NULL;
    CHECK(test, output_of_kind(EDITORIAL_PUB_FOLLOW_OP, nth, &head, &payload));
    memcpy(&operation, payload, sizeof operation);
    CHECK_EQ_U64(test, operation.channel, channel);
}

static void t_withdraw_delete_capability_emits_one_delete_per_live_pub(ctest_t *test) {
    editorial_post_withdrawn withdrawn;
    uint8_t post_id[EDITORIAL_ID_BYTES], other_post[EDITORIAL_ID_BYTES], first_pub[EDITORIAL_ID_BYTES],
        second_pub[EDITORIAL_ID_BYTES], other_pub[EDITORIAL_ID_BYTES];
    CHECK(test, pub_follow_bench_open());
    follow_identifier(post_id, 0x10u, 1u);
    follow_identifier(other_post, 0x10u, 2u);
    follow_identifier(first_pub, 0x30u, 1u);
    follow_identifier(second_pub, 0x30u, 2u);
    follow_identifier(other_pub, 0x30u, 3u);
    pub_follow_bench_set_channel(1u, EDITORIAL_CHAN_CAN_DELETE);
    pub_follow_bench_set_channel(2u, EDITORIAL_CHAN_CAN_DELETE);
    pub_follow_bench_seed_post(post_id, post_id, 1u, EDITORIAL_POST_SCHEDULED_STATE);
    pub_follow_bench_seed_pub(first_pub, post_id, "remote-one");
    pub_follow_bench_seed_pub_channel(second_pub, post_id, 2u, "remote-two");
    pub_follow_bench_seed_pub(other_pub, other_post, "remote-other");
    memset(&withdrawn, 0, sizeof withdrawn);
    memcpy(withdrawn.post_id, post_id, EDITORIAL_ID_BYTES);
    withdrawn.revision = 1u;
    withdrawn.reason = EDITORIAL_WITHDRAW_EVENT_CANCELLED;
    withdrawn.actor = EDITORIAL_ORIGIN_SYSTEM;
    CHECK_EQ_I64(test, pub_follow_bench_step(EDITORIAL_POST_WITHDRAWN, &withdrawn, sizeof withdrawn), EVTEST_OK);
    CHECK_EQ_U64(test, pub_follow_bench_outputs(), 2u);
    check_delete_operation(test, 0u, first_pub, "remote-one");
    check_delete_operation(test, 1u, second_pub, "remote-two");
    check_follow_channel(test, 1u, 2u);
}

static void t_withdraw_without_delete_alerts_with_reason(ctest_t *test) {
    editorial_post_withdrawn withdrawn;
    editorial_pub_follow_alert alert;
    ev_head head;
    const unsigned char *payload = NULL;
    uint8_t post_id[EDITORIAL_ID_BYTES], pub_id[EDITORIAL_ID_BYTES];
    CHECK(test, pub_follow_bench_open());
    follow_identifier(post_id, 0x10u, 1u);
    follow_identifier(pub_id, 0x30u, 1u);
    pub_follow_bench_set_channel(1u, EDITORIAL_CHAN_CAN_EDIT);
    pub_follow_bench_seed_post(post_id, post_id, 1u, EDITORIAL_POST_SCHEDULED_STATE);
    pub_follow_bench_seed_pub(pub_id, post_id, "remote-one");
    memset(&withdrawn, 0, sizeof withdrawn);
    memcpy(withdrawn.post_id, post_id, EDITORIAL_ID_BYTES);
    withdrawn.revision = 1u;
    withdrawn.reason = EDITORIAL_WITHDRAW_EVENT_REMOVED;
    withdrawn.actor = EDITORIAL_ORIGIN_SYSTEM;
    CHECK_EQ_I64(test, pub_follow_bench_step(EDITORIAL_POST_WITHDRAWN, &withdrawn, sizeof withdrawn), EVTEST_OK);
    CHECK_EQ_U64(test, pub_follow_bench_outputs(), 1u);
    CHECK(test, output_of_kind(EDITORIAL_PUB_FOLLOW_ALERT, 0u, &head, &payload));
    memcpy(&alert, payload, sizeof alert);
    CHECK_EQ_U64(test, alert.reason, EDITORIAL_FOLLOW_ALERT_REMOVED);
    CHECK_EQ_MEM(test, alert.pub_id, EDITORIAL_ID_BYTES, pub_id, EDITORIAL_ID_BYTES);
}

static void t_withdraw_person_reason_alerts_person(ctest_t *test) {
    editorial_post_withdrawn withdrawn;
    editorial_pub_follow_alert alert;
    ev_head head;
    const unsigned char *payload = NULL;
    uint8_t post_id[EDITORIAL_ID_BYTES], pub_id[EDITORIAL_ID_BYTES];
    CHECK(test, pub_follow_bench_open());
    follow_identifier(post_id, 0x10u, 1u);
    follow_identifier(pub_id, 0x30u, 1u);
    pub_follow_bench_seed_post(post_id, post_id, 1u, EDITORIAL_POST_SCHEDULED_STATE);
    pub_follow_bench_seed_pub(pub_id, post_id, "remote-one");
    memset(&withdrawn, 0, sizeof withdrawn);
    memcpy(withdrawn.post_id, post_id, EDITORIAL_ID_BYTES);
    withdrawn.revision = 1u;
    withdrawn.reason = EDITORIAL_WITHDRAW_SUPERSEDED;
    withdrawn.actor = EDITORIAL_ORIGIN_PERSON;
    CHECK_EQ_I64(test, pub_follow_bench_step(EDITORIAL_POST_WITHDRAWN, &withdrawn, sizeof withdrawn), EVTEST_OK);
    CHECK(test, output_of_kind(EDITORIAL_PUB_FOLLOW_ALERT, 0u, &head, &payload));
    memcpy(&alert, payload, sizeof alert);
    CHECK_EQ_U64(test, alert.reason, EDITORIAL_FOLLOW_ALERT_PERSON);
}

static void t_pub_live_edit_success_emits_closed_superseded(ctest_t *test) {
    editorial_pub_follow_op operation = make_follow_op(1u, 2u, EDITORIAL_FOLLOW_OP_EDIT, "remote");
    editorial_pub_live live;
    editorial_pub_follow_closed closed;
    ev_head head;
    const unsigned char *payload = NULL;
    uint8_t old_pub_id[EDITORIAL_ID_BYTES];
    CHECK(test, pub_follow_bench_open());
    follow_identifier(old_pub_id, 0x30u, 2u);
    CHECK(test, fold_follow_op(&operation, "remote"));
    memset(&live, 0, sizeof live);
    memcpy(live.pub_id, operation.pub_id, EDITORIAL_ID_BYTES);
    live.channel = 1u;
    live.live_utc = 1800000000;
    live.actor = EDITORIAL_PUB_ACTOR_SYSTEM;
    live.confirmed = 1u;
    CHECK_EQ_I64(test, pub_follow_bench_step(EDITORIAL_PUB_LIVE, &live, sizeof live), EVTEST_OK);
    CHECK_EQ_U64(test, pub_follow_bench_outputs(), 1u);
    CHECK(test, output_of_kind(EDITORIAL_PUB_FOLLOW_CLOSED, 0u, &head, &payload));
    memcpy(&closed, payload, sizeof closed);
    CHECK_EQ_U64(test, closed.reason, EDITORIAL_FOLLOW_CLOSED_SUPERSEDED);
    CHECK_EQ_MEM(test, closed.pub_id, EDITORIAL_ID_BYTES, old_pub_id, EDITORIAL_ID_BYTES);
}

static void t_chan_ended_delete_live_emits_closed_withdrawn(ctest_t *test) {
    editorial_pub_follow_op operation = make_follow_op(3u, 3u, EDITORIAL_FOLLOW_OP_DELETE, "remote");
    channels_ended ended;
    editorial_pub_follow_closed closed;
    ev_head head;
    const unsigned char *payload = NULL;
    CHECK(test, pub_follow_bench_open());
    CHECK(test, fold_follow_op(&operation, "remote"));
    memset(&ended, 0, sizeof ended);
    memcpy(ended.pub_id, operation.pub_id, EDITORIAL_ID_BYTES);
    ended.operation = CHANNELS_OP_DELETE;
    ended.channel = 1u;
    ended.result = CHANNELS_RESULT_LIVE;
    CHECK_EQ_I64(test, pub_follow_bench_step(CHANNELS_ENDED, &ended, sizeof ended), EVTEST_OK);
    CHECK_EQ_U64(test, pub_follow_bench_outputs(), 1u);
    CHECK(test, output_of_kind(EDITORIAL_PUB_FOLLOW_CLOSED, 0u, &head, &payload));
    memcpy(&closed, payload, sizeof closed);
    CHECK_EQ_U64(test, closed.reason, EDITORIAL_FOLLOW_CLOSED_WITHDRAWN);
    CHECK_EQ_MEM(test, closed.pub_id, EDITORIAL_ID_BYTES, operation.pub_id, EDITORIAL_ID_BYTES);
}

static void t_chan_ended_edit_refused_and_unknown_alerts(ctest_t *test) {
    editorial_pub_follow_op operation = make_follow_op(4u, 5u, EDITORIAL_FOLLOW_OP_EDIT, "remote");
    channels_ended ended;
    editorial_pub_follow_alert alert;
    ev_head head;
    const unsigned char *payload = NULL;
    uint8_t old_pub_id[EDITORIAL_ID_BYTES];
    CHECK(test, pub_follow_bench_open());
    follow_identifier(old_pub_id, 0x30u, 5u);
    CHECK(test, fold_follow_op(&operation, "remote"));
    memset(&ended, 0, sizeof ended);
    memcpy(ended.pub_id, operation.pub_id, EDITORIAL_ID_BYTES);
    ended.operation = CHANNELS_OP_EDIT;
    ended.channel = 1u;
    ended.result = CHANNELS_RESULT_CONTENT_REFUSED;
    CHECK_EQ_I64(test, pub_follow_bench_step(CHANNELS_ENDED, &ended, sizeof ended), EVTEST_OK);
    CHECK(test, output_of_kind(EDITORIAL_PUB_FOLLOW_ALERT, 0u, &head, &payload));
    memcpy(&alert, payload, sizeof alert);
    CHECK_EQ_U64(test, alert.reason, EDITORIAL_FOLLOW_ALERT_FAILED);
    CHECK_EQ_MEM(test, alert.pub_id, EDITORIAL_ID_BYTES, old_pub_id, EDITORIAL_ID_BYTES);
    ended.result = CHANNELS_RESULT_UNKNOWN;
    CHECK_EQ_I64(test, pub_follow_bench_step(CHANNELS_ENDED, &ended, sizeof ended), EVTEST_OK);
    CHECK_EQ_U64(test, pub_follow_bench_outputs(), 0u);
}

static void t_chan_ended_ignores_other_operation_or_missing_pending(ctest_t *test) {
    channels_ended ended;
    CHECK(test, pub_follow_bench_open());
    memset(&ended, 0, sizeof ended);
    ended.operation = CHANNELS_OP_EDIT;
    ended.channel = 1u;
    ended.result = CHANNELS_RESULT_LIVE;
    CHECK_EQ_I64(test, pub_follow_bench_step(CHANNELS_ENDED, &ended, sizeof ended), EVTEST_OK);
    CHECK_EQ_U64(test, pub_follow_bench_outputs(), 0u);
    ended.operation = CHANNELS_OP_SEND;
    CHECK_EQ_I64(test, pub_follow_bench_step(CHANNELS_ENDED, &ended, sizeof ended), EVTEST_OK);
    CHECK_EQ_U64(test, pub_follow_bench_outputs(), 0u);
}

CTEST_SUITE("pub_follow_actions",
            {"attention_changed_emits_post_stale", t_attention_changed_emits_post_stale},
            {"attention_ignores_other_reasons_and_missing_live", t_attention_ignores_other_reasons_and_missing_live},
            {"attention_changed_emits_post_stale_and_edit_wanted",
             t_attention_changed_emits_post_stale_and_edit_wanted},
            {"attention_missing_draft_emits_stale_only", t_attention_missing_draft_emits_stale_only},
            {"approved_with_edit_flag_emits_due_operation_and_address",
             t_approved_with_edit_flag_emits_due_operation_and_address},
            {"approved_without_edit_capability_alerts", t_approved_without_edit_capability_alerts},
            {"approved_without_remote_or_older_revision_alerts_once",
             t_approved_without_remote_or_older_revision_alerts_once},
            {"withdraw_delete_capability_emits_one_delete_per_live_pub",
             t_withdraw_delete_capability_emits_one_delete_per_live_pub},
            {"withdraw_without_delete_alerts_with_reason", t_withdraw_without_delete_alerts_with_reason},
            {"withdraw_person_reason_alerts_person", t_withdraw_person_reason_alerts_person},
            {"pub_live_edit_success_emits_closed_superseded", t_pub_live_edit_success_emits_closed_superseded},
            {"chan_ended_delete_live_emits_closed_withdrawn", t_chan_ended_delete_live_emits_closed_withdrawn},
            {"chan_ended_edit_refused_and_unknown_alerts", t_chan_ended_edit_refused_and_unknown_alerts},
            {"chan_ended_ignores_other_operation_or_missing_pending",
             t_chan_ended_ignores_other_operation_or_missing_pending})
