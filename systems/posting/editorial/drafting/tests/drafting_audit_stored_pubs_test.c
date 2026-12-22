#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "drafting_audit_helpers.h"

static drafting_state drafting_audit_pub_state;
static unsigned char drafting_audit_pub_payload[40u + 640u];

static editorial_pub_due drafting_audit_pub_due_fact(uint32_t number, uint32_t revision, uint8_t channel) {
    editorial_pub_due event;
    memset(&event, 0, sizeof event);
    drafting_audit_fill_id(event.pub_id, number);
    drafting_audit_fill_id(event.post_id, number);
    event.due_utc = 1000;
    event.revision = revision;
    event.attempt = 0;
    event.channel = channel;
    event.mode = 1;
    return event;
}

static editorial_pub_live drafting_audit_pub_live_fact(uint32_t number, uint8_t channel) {
    editorial_pub_live event;
    memset(&event, 0, sizeof event);
    drafting_audit_fill_id(event.pub_id, number);
    event.live_utc = 1000;
    event.person = 1;
    event.channel = channel;
    event.actor = 1;
    event.confirmed = 1;
    return event;
}

static editorial_pub_attention drafting_audit_pub_attn_fact(uint32_t number, uint32_t revision) {
    editorial_pub_attention event;
    memset(&event, 0, sizeof event);
    drafting_audit_fill_id(event.pub_id, number);
    drafting_audit_fill_id(event.post_id, number + 1000u);
    event.revision = revision;
    event.channel = 1;
    event.reason = 1;
    return event;
}

static void t_pub_due_refusals(ctest_t *test) {
    editorial_pub_due event;
    drafting_init(&drafting_audit_pub_state);
    event = drafting_audit_pub_due_fact(1, 0, 1);
    drafting_audit_drop(test, &drafting_audit_pub_state, &(const drafting_audit_case){.kind = EDITORIAL_PUB_DUE, .len = sizeof event, .payload = &event});
    event = drafting_audit_pub_due_fact(1, 1, 0);
    drafting_audit_drop(test, &drafting_audit_pub_state, &(const drafting_audit_case){.kind = EDITORIAL_PUB_DUE, .len = sizeof event, .payload = &event});
    event = drafting_audit_pub_due_fact(1, 1, 17);
    drafting_audit_drop(test, &drafting_audit_pub_state, &(const drafting_audit_case){.kind = EDITORIAL_PUB_DUE, .len = sizeof event, .payload = &event});
    CHECK_EQ_U64(test, drafting_audit_pub_state.pub_count, 0);
}

static void t_pub_due_boundaries_accepted(ctest_t *test) {
    editorial_pub_due first = drafting_audit_pub_due_fact(1, 1, 1);
    editorial_pub_due second = drafting_audit_pub_due_fact(2, UINT32_MAX, 16);
    second.attempt = 100;
    second.mode = 3;
    drafting_init(&drafting_audit_pub_state);
    drafting_audit_accept(test, &drafting_audit_pub_state, &(const drafting_audit_case){.kind = EDITORIAL_PUB_DUE, .len = sizeof first, .payload = &first});
    drafting_audit_accept(test, &drafting_audit_pub_state, &(const drafting_audit_case){.kind = EDITORIAL_PUB_DUE, .len = sizeof second, .payload = &second});
    CHECK_EQ_U64(test, drafting_audit_pub_state.pub_count, 2);
    CHECK_EQ_U64(test, drafting_audit_pub_state.pubs[0].state, EDITORIAL_PUB_DUE_STATE);
    CHECK_EQ_U64(test, drafting_audit_pub_state.pubs[1].revision, UINT32_MAX);
    CHECK_EQ_U64(test, drafting_audit_pub_state.pubs[1].channel, 16);
}

static void t_stored_pub_due_bad_attempt_mode_refused(ctest_t *test) {
    editorial_pub_due first = drafting_audit_pub_due_fact(1, 1, 1);
    editorial_pub_due second = drafting_audit_pub_due_fact(2, 1, 1);
    editorial_pub_due third = drafting_audit_pub_due_fact(3, 1, 1);
    first.attempt = 101;
    second.mode = 4;
    third.mode = 0;
    drafting_init(&drafting_audit_pub_state);
    drafting_audit_drop(test, &drafting_audit_pub_state, &(const drafting_audit_case){.kind = EDITORIAL_PUB_DUE, .len = sizeof first, .payload = &first});
    drafting_audit_drop(test, &drafting_audit_pub_state, &(const drafting_audit_case){.kind = EDITORIAL_PUB_DUE, .len = sizeof second, .payload = &second});
    drafting_audit_drop(test, &drafting_audit_pub_state, &(const drafting_audit_case){.kind = EDITORIAL_PUB_DUE, .len = sizeof third, .payload = &third});
    CHECK_EQ_U64(test, drafting_audit_pub_state.pub_count, 0);
}

static void t_pub_due_capacity_4096_at_value_and_one_past(ctest_t *test) {
    editorial_pub_due extra;
    drafting_init(&drafting_audit_pub_state);
    for (uint32_t number = 1; number <= 4096; number++) {
        editorial_pub_due event = drafting_audit_pub_due_fact(number, 1, 1);
        CHECK(test, drafting_audit_fold_raw(&drafting_audit_pub_state, EDITORIAL_PUB_DUE, sizeof event, &event));
    }
    CHECK_EQ_U64(test, drafting_audit_pub_state.pub_count, 4096);
    CHECK_EQ_U64(test, drafting_audit_pub_state.unapplied, 0);
    extra = drafting_audit_pub_due_fact(4097, 1, 1);
    drafting_audit_drop(test, &drafting_audit_pub_state, &(const drafting_audit_case){.kind = EDITORIAL_PUB_DUE, .len = sizeof extra, .payload = &extra});
    CHECK_EQ_U64(test, drafting_audit_pub_state.pub_count, 4096);
}

static void t_pub_due_duplicate_id_ignored_without_unapplied(ctest_t *test) {
    editorial_pub_due first = drafting_audit_pub_due_fact(1, 1, 1);
    editorial_pub_due duplicate = drafting_audit_pub_due_fact(1, 2, 2);
    drafting_init(&drafting_audit_pub_state);
    drafting_audit_accept(test, &drafting_audit_pub_state, &(const drafting_audit_case){.kind = EDITORIAL_PUB_DUE, .len = sizeof first, .payload = &first});
    drafting_audit_snapshot(&drafting_audit_pub_state);
    CHECK(test, drafting_audit_fold_raw(&drafting_audit_pub_state, EDITORIAL_PUB_DUE, sizeof duplicate, &duplicate));
    CHECK(test, drafting_audit_state_equal(&drafting_audit_pub_state));
    CHECK_EQ_U64(test, drafting_audit_pub_state.pub_count, 1);
}

static void t_pub_live_refusals(ctest_t *test) {
    editorial_pub_live event;
    drafting_init(&drafting_audit_pub_state);
    event = drafting_audit_pub_live_fact(1, 0);
    drafting_audit_drop(test, &drafting_audit_pub_state, &(const drafting_audit_case){.kind = EDITORIAL_PUB_LIVE, .len = sizeof event, .payload = &event});
    event = drafting_audit_pub_live_fact(1, 17);
    drafting_audit_drop(test, &drafting_audit_pub_state, &(const drafting_audit_case){.kind = EDITORIAL_PUB_LIVE, .len = sizeof event, .payload = &event});
    CHECK_EQ_U64(test, drafting_audit_pub_state.pub_count, 0);
}

static void t_pub_live_boundaries_accepted(ctest_t *test) {
    editorial_pub_live first = drafting_audit_pub_live_fact(1, 1);
    editorial_pub_live second = drafting_audit_pub_live_fact(2, 16);
    drafting_init(&drafting_audit_pub_state);
    drafting_audit_accept(test, &drafting_audit_pub_state, &(const drafting_audit_case){.kind = EDITORIAL_PUB_LIVE, .len = sizeof first, .payload = &first});
    drafting_audit_accept(test, &drafting_audit_pub_state, &(const drafting_audit_case){.kind = EDITORIAL_PUB_LIVE, .len = sizeof second, .payload = &second});
    CHECK_EQ_U64(test, drafting_audit_pub_state.pub_count, 2);
    CHECK_EQ_U64(test, drafting_audit_pub_state.pubs[0].state, EDITORIAL_PUB_LIVE_STATE);
    CHECK_EQ_U64(test, drafting_audit_pub_state.pubs[1].channel, 16);
}

static void t_pub_live_updates_due_to_live(ctest_t *test) {
    editorial_pub_due due = drafting_audit_pub_due_fact(1, 1, 1);
    editorial_pub_live live = drafting_audit_pub_live_fact(1, 1);
    drafting_init(&drafting_audit_pub_state);
    drafting_audit_accept(test, &drafting_audit_pub_state, &(const drafting_audit_case){.kind = EDITORIAL_PUB_DUE, .len = sizeof due, .payload = &due});
    drafting_audit_accept(test, &drafting_audit_pub_state, &(const drafting_audit_case){.kind = EDITORIAL_PUB_LIVE, .len = sizeof live, .payload = &live});
    CHECK_EQ_U64(test, drafting_audit_pub_state.pub_count, 1);
    CHECK_EQ_U64(test, drafting_audit_pub_state.pubs[0].state, EDITORIAL_PUB_LIVE_STATE);
    CHECK_EQ_U64(test, drafting_audit_pub_state.pubs[0].revision, 1);
    CHECK_EQ_MEM(test, drafting_audit_pub_state.pubs[0].post_id, 16, due.post_id, 16);
    drafting_audit_accept(test, &drafting_audit_pub_state, &(const drafting_audit_case){.kind = EDITORIAL_PUB_LIVE, .len = sizeof live, .payload = &live});
    CHECK_EQ_U64(test, drafting_audit_pub_state.pub_count, 1);
}

static void drafting_audit_pub_live_refuse(ctest_t *test, const editorial_pub_live *event, uint32_t tail_len) {
    memset(drafting_audit_pub_payload, 0, sizeof drafting_audit_pub_payload);
    memcpy(drafting_audit_pub_payload, event, sizeof *event);
    drafting_audit_drop(test, &drafting_audit_pub_state,
                        &(const drafting_audit_case){.kind = EDITORIAL_PUB_LIVE,
                                                    .len = (uint32_t)sizeof *event + tail_len,
                                                    .payload = drafting_audit_pub_payload});
}

static void t_stored_pub_live_over_long_parts_refused(ctest_t *test) {
    editorial_pub_live event = drafting_audit_pub_live_fact(1, 1);
    drafting_init(&drafting_audit_pub_state);
    event.remote_id_bytes = 129;
    drafting_audit_pub_live_refuse(test, &event, 129);
    event.remote_id_bytes = 0;
    event.url_bytes = 513;
    drafting_audit_pub_live_refuse(test, &event, 513);
    CHECK_EQ_U64(test, drafting_audit_pub_state.pub_count, 0);
}

static void t_stored_pub_live_longest_parts_accepted(ctest_t *test) {
    editorial_pub_live event = drafting_audit_pub_live_fact(1, 1);
    event.remote_id_bytes = 128;
    event.url_bytes = 512;
    memset(drafting_audit_pub_payload, 'r', sizeof drafting_audit_pub_payload);
    memcpy(drafting_audit_pub_payload, &event, sizeof event);
    drafting_init(&drafting_audit_pub_state);
    drafting_audit_accept(test, &drafting_audit_pub_state,
                          &(const drafting_audit_case){.kind = EDITORIAL_PUB_LIVE,
                                                      .len = (uint32_t)(sizeof event + 640u),
                                                      .payload = drafting_audit_pub_payload});
    CHECK_EQ_U64(test, drafting_audit_pub_state.pub_count, 1);
}

static void t_stored_pub_live_bad_actor_flag_or_padding_refused(ctest_t *test) {
    editorial_pub_live event = drafting_audit_pub_live_fact(1, 1);
    drafting_init(&drafting_audit_pub_state);
    event.actor = 0;
    drafting_audit_pub_live_refuse(test, &event, 0);
    event.actor = 4;
    drafting_audit_pub_live_refuse(test, &event, 0);
    event.actor = 3;
    event.confirmed = 2;
    drafting_audit_pub_live_refuse(test, &event, 0);
    event.confirmed = 1;
    event.reserved[4] = 1;
    drafting_audit_pub_live_refuse(test, &event, 0);
}

static void t_stored_pub_live_truncated_tail_refused(ctest_t *test) {
    editorial_pub_live event = drafting_audit_pub_live_fact(1, 1);
    event.remote_id_bytes = 10;
    drafting_init(&drafting_audit_pub_state);
    drafting_audit_pub_live_refuse(test, &event, 0);
    drafting_audit_pub_live_refuse(test, &event, 9);
    drafting_audit_pub_live_refuse(test, &event, 11);
    CHECK_EQ_U64(test, drafting_audit_pub_state.pub_count, 0);
}

static void t_pub_attention_revision_channel_refusals(ctest_t *test) {
    editorial_pub_attention event = drafting_audit_pub_attn_fact(1, 0);
    drafting_init(&drafting_audit_pub_state);
    drafting_audit_drop(test, &drafting_audit_pub_state,
                        &(const drafting_audit_case){.kind = EDITORIAL_PUB_ATTENTION_NEEDED,
                                                    .len = sizeof event,
                                                    .payload = &event});
    event = drafting_audit_pub_attn_fact(1, 1);
    event.channel = 0;
    drafting_audit_drop(test, &drafting_audit_pub_state,
                        &(const drafting_audit_case){.kind = EDITORIAL_PUB_ATTENTION_NEEDED,
                                                    .len = sizeof event,
                                                    .payload = &event});
    event.channel = 17;
    drafting_audit_drop(test, &drafting_audit_pub_state,
                        &(const drafting_audit_case){.kind = EDITORIAL_PUB_ATTENTION_NEEDED,
                                                    .len = sizeof event,
                                                    .payload = &event});
    CHECK_EQ_U64(test, drafting_audit_pub_state.pub_count, 0);
}

static void t_pub_attention_reason_padding_refusals(ctest_t *test) {
    editorial_pub_attention event = drafting_audit_pub_attn_fact(1, 1);
    drafting_init(&drafting_audit_pub_state);
    event.reason = 0;
    drafting_audit_drop(test, &drafting_audit_pub_state,
                        &(const drafting_audit_case){.kind = EDITORIAL_PUB_ATTENTION_NEEDED,
                                                    .len = sizeof event,
                                                    .payload = &event});
    event.reason = 5;
    drafting_audit_drop(test, &drafting_audit_pub_state,
                        &(const drafting_audit_case){.kind = EDITORIAL_PUB_ATTENTION_NEEDED,
                                                    .len = sizeof event,
                                                    .payload = &event});
    event = drafting_audit_pub_attn_fact(1, 1);
    event.reserved[0] = 1;
    drafting_audit_drop(test, &drafting_audit_pub_state,
                        &(const drafting_audit_case){.kind = EDITORIAL_PUB_ATTENTION_NEEDED,
                                                    .len = sizeof event,
                                                    .payload = &event});
    CHECK_EQ_U64(test, drafting_audit_pub_state.pub_count, 0);
}

static void t_pub_attention_reasons_accepted_and_mask(ctest_t *test) {
    drafting_init(&drafting_audit_pub_state);
    for (uint8_t reason = 1; reason <= 4; reason++) {
        editorial_pub_attention event = drafting_audit_pub_attn_fact(1, 1);
        event.reason = reason;
        drafting_audit_accept(test, &drafting_audit_pub_state,
                              &(const drafting_audit_case){.kind = EDITORIAL_PUB_ATTENTION_NEEDED,
                                                          .len = sizeof event,
                                                          .payload = &event});
    }
    CHECK_EQ_U64(test, drafting_audit_pub_state.pub_count, 1);
    CHECK_EQ_U64(test, drafting_audit_pub_state.pubs[0].attention_mask, 15);
    CHECK_EQ_U64(test, drafting_attention_count(&drafting_audit_pub_state), 1);
}

static void t_pub_attention_capacity_4096_at_value_and_one_past(ctest_t *test) {
    editorial_pub_attention extra;
    drafting_init(&drafting_audit_pub_state);
    for (uint32_t number = 1; number <= 4096; number++) {
        editorial_pub_attention event = drafting_audit_pub_attn_fact(number, 1);
        CHECK(test, drafting_audit_fold_raw(&drafting_audit_pub_state, EDITORIAL_PUB_ATTENTION_NEEDED,
                                            sizeof event, &event));
    }
    CHECK_EQ_U64(test, drafting_audit_pub_state.pub_count, 4096);
    CHECK_EQ_U64(test, drafting_audit_pub_state.unapplied, 0);
    extra = drafting_audit_pub_attn_fact(4097, 1);
    drafting_audit_drop(test, &drafting_audit_pub_state,
                        &(const drafting_audit_case){.kind = EDITORIAL_PUB_ATTENTION_NEEDED,
                                                    .len = sizeof extra,
                                                    .payload = &extra});
    CHECK_EQ_U64(test, drafting_audit_pub_state.pub_count, 4096);
}

CTEST_SUITE("drafting_audit_stored_pubs",
            {"pub_due_refusals", t_pub_due_refusals},
            {"pub_due_boundaries_accepted", t_pub_due_boundaries_accepted},
            {"stored_pub_due_bad_attempt_mode_refused", t_stored_pub_due_bad_attempt_mode_refused},
            {"pub_due_capacity_4096_at_value_and_one_past",
             t_pub_due_capacity_4096_at_value_and_one_past},
            {"pub_due_duplicate_id_ignored_without_unapplied",
             t_pub_due_duplicate_id_ignored_without_unapplied},
            {"pub_live_refusals", t_pub_live_refusals},
            {"pub_live_boundaries_accepted", t_pub_live_boundaries_accepted},
            {"pub_live_updates_due_to_live", t_pub_live_updates_due_to_live},
            {"stored_pub_live_over_long_parts_refused", t_stored_pub_live_over_long_parts_refused},
            {"stored_pub_live_longest_parts_accepted", t_stored_pub_live_longest_parts_accepted},
            {"stored_pub_live_bad_actor_flag_or_padding_refused", t_stored_pub_live_bad_actor_flag_or_padding_refused},
            {"stored_pub_live_truncated_tail_refused", t_stored_pub_live_truncated_tail_refused},
            {"pub_attention_revision_channel_refusals", t_pub_attention_revision_channel_refusals},
            {"pub_attention_reason_padding_refusals", t_pub_attention_reason_padding_refusals},
            {"pub_attention_reasons_accepted_and_mask", t_pub_attention_reasons_accepted_and_mask},
            {"pub_attention_capacity_4096_at_value_and_one_past",
             t_pub_attention_capacity_4096_at_value_and_one_past})
