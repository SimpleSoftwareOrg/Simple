#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/assist/desk_jobs/tests/desk_jobs_helpers.h"

static desk_jobs_state desk_jobs_fold_refusal_state;
static desk_jobs_state desk_jobs_fold_refusal_saved;
static unsigned char desk_jobs_fold_refusal_payload[1024];

static void desk_jobs_fold_refusal_snapshot(void) {
    memcpy(&desk_jobs_fold_refusal_saved, &desk_jobs_fold_refusal_state,
           sizeof desk_jobs_fold_refusal_state);
}

static bool desk_jobs_fold_refusal_call(uint16_t kind, uint32_t len, const void *payload) {
    ev_head head;
    memset(&head, 0, sizeof head);
    head.kind = kind;
    head.len = len;
    head.seq = 1;
    return desk_jobs_fold(&desk_jobs_fold_refusal_state, &head, payload);
}

static void desk_jobs_fold_refusal_expect_false(ctest_t *test, bool result, uint32_t unapplied) {
    desk_jobs_fold_refusal_saved.unapplied = unapplied;
    CHECK(test, !result);
    CHECK_EQ_U64(test, desk_jobs_fold_refusal_state.unapplied, unapplied);
    CHECK(test, memcmp(&desk_jobs_fold_refusal_state, &desk_jobs_fold_refusal_saved,
                       sizeof desk_jobs_fold_refusal_state) == 0);
}

static void desk_jobs_fold_refusal_expect_true(ctest_t *test, bool result, uint32_t unapplied) {
    desk_jobs_fold_refusal_saved.unapplied = unapplied;
    CHECK(test, result);
    CHECK_EQ_U64(test, desk_jobs_fold_refusal_state.unapplied, unapplied);
    CHECK(test, memcmp(&desk_jobs_fold_refusal_state, &desk_jobs_fold_refusal_saved,
                       sizeof desk_jobs_fold_refusal_state) == 0);
}

static assist_playbook_set desk_jobs_fold_refusal_playbook_event(void) {
    assist_playbook_set event;
    memset(&event, 0, sizeof event);
    event.channel = HELPER_CHANNEL;
    event.name_bytes = 4;
    helper_fill_hash(event.playbook_hash, 0xAA);
    return event;
}

static uint32_t desk_jobs_fold_refusal_pack_playbook(const assist_playbook_set *event,
                                                     const char *name, uint32_t name_len) {
    memcpy(desk_jobs_fold_refusal_payload, event, sizeof *event);
    if (name_len > 0) memcpy(desk_jobs_fold_refusal_payload + sizeof *event, name, name_len);
    return (uint32_t)sizeof *event + name_len;
}

static assist_job_opened desk_jobs_fold_refusal_opened_event(uint32_t number) {
    assist_job_opened event;
    memset(&event, 0, sizeof event);
    helper_fill_id(event.job_id, 0x11, number);
    helper_fill_id(event.pub_id, 0x22, number);
    helper_fill_id(event.post_id, 0x33, number);
    event.due_utc = 1000;
    event.revision = 1;
    event.channel = HELPER_CHANNEL;
    event.playbook_name_bytes = 7;
    memcpy(event.playbook_name, "site_pb", 7);
    helper_fill_hash(event.approval_hash, 0x44);
    helper_fill_hash(event.playbook_hash, 0x55);
    return event;
}

static void desk_jobs_fold_refusal_opened_case(ctest_t *test, const assist_job_opened *event) {
    desk_jobs_init(&desk_jobs_fold_refusal_state);
    desk_jobs_fold_refusal_snapshot();
    bool folded = desk_jobs_fold_refusal_call(ASSIST_JOB_OPENED, (uint32_t)sizeof *event, event);
    desk_jobs_fold_refusal_expect_true(test, folded, 1);
}

static void desk_jobs_fold_refusal_playbook_case(ctest_t *test, const assist_playbook_set *event,
                                                 const char *name, uint32_t name_len) {
    uint32_t len = desk_jobs_fold_refusal_pack_playbook(event, name, name_len);
    desk_jobs_init(&desk_jobs_fold_refusal_state);
    desk_jobs_fold_refusal_snapshot();
    bool folded = desk_jobs_fold_refusal_call(ASSIST_PLAYBOOK_SET, len,
                                              desk_jobs_fold_refusal_payload);
    desk_jobs_fold_refusal_expect_true(test, folded, 1);
}

static void desk_jobs_fold_refusal_module_due(const editorial_pub_due *event) {
    unsigned char payload[sizeof *event];
    ev_head head;
    memcpy(payload, event, sizeof *event);
    memset(&head, 0, sizeof head);
    head.kind = EV_SCOPE_SLOT * EV_SCOPE_KINDS + 0;
    head.len = sizeof *event;
    head.seq = 1;
    desk_jobs_module.selectors[0].folds[6].fold(&desk_jobs_fold_refusal_state, &head, payload);
}

static void t_desk_jobs_fold_refusal_null_arguments(ctest_t *test) {
    assist_job_opened event = desk_jobs_fold_refusal_opened_event(1);
    ev_head head = {.kind = ASSIST_JOB_OPENED, .len = sizeof event, .seq = 1};
    desk_jobs_init(&desk_jobs_fold_refusal_state);
    desk_jobs_fold_refusal_snapshot();
    CHECK(test, !desk_jobs_fold(NULL, &head, &event));
    CHECK(test, !desk_jobs_fold(&desk_jobs_fold_refusal_state, NULL, &event));
    head.len = 1;
    CHECK(test, !desk_jobs_fold(&desk_jobs_fold_refusal_state, &head, NULL));
    desk_jobs_fold_refusal_saved.unapplied = 0;
    CHECK(test, memcmp(&desk_jobs_fold_refusal_state, &desk_jobs_fold_refusal_saved,
                       sizeof desk_jobs_fold_refusal_state) == 0);
}

static void t_desk_jobs_fold_refusal_fixed_wrong_length(ctest_t *test) {
    static const uint16_t kinds[4] = {
        ASSIST_JOB_OPENED,
        ASSIST_JOB_CLAIMED,
        ASSIST_LEASE_EXPIRED,
        ASSIST_REJECTED,
    };
    for (size_t index = 0; index < 4; index++) {
        desk_jobs_init(&desk_jobs_fold_refusal_state);
        desk_jobs_fold_refusal_snapshot();
        bool folded = desk_jobs_fold_refusal_call(kinds[index], 0, NULL);
        desk_jobs_fold_refusal_expect_false(test, folded, 1);
    }
}

static void t_desk_jobs_fold_refusal_reported_length_bounds(ctest_t *test) {
    desk_jobs_init(&desk_jobs_fold_refusal_state);
    desk_jobs_fold_refusal_snapshot();
    bool folded = desk_jobs_fold_refusal_call(ASSIST_JOB_REPORTED, 55,
                                              desk_jobs_fold_refusal_payload);
    desk_jobs_fold_refusal_expect_false(test, folded, 1);
    desk_jobs_init(&desk_jobs_fold_refusal_state);
    desk_jobs_fold_refusal_snapshot();
    folded = desk_jobs_fold_refusal_call(ASSIST_JOB_REPORTED, 825, desk_jobs_fold_refusal_payload);
    desk_jobs_fold_refusal_expect_false(test, folded, 1);
}

static void t_desk_jobs_fold_refusal_playbook_length_bounds(ctest_t *test) {
    desk_jobs_init(&desk_jobs_fold_refusal_state);
    desk_jobs_fold_refusal_snapshot();
    bool folded = desk_jobs_fold_refusal_call(ASSIST_PLAYBOOK_SET, 39,
                                              desk_jobs_fold_refusal_payload);
    desk_jobs_fold_refusal_expect_false(test, folded, 1);
    desk_jobs_init(&desk_jobs_fold_refusal_state);
    desk_jobs_fold_refusal_snapshot();
    folded = desk_jobs_fold_refusal_call(ASSIST_PLAYBOOK_SET, 73, desk_jobs_fold_refusal_payload);
    desk_jobs_fold_refusal_expect_false(test, folded, 1);
}

static void t_desk_jobs_fold_refusal_opened_bad_channel(ctest_t *test) {
    assist_job_opened event = desk_jobs_fold_refusal_opened_event(1);
    event.channel = 0;
    desk_jobs_fold_refusal_opened_case(test, &event);
    event = desk_jobs_fold_refusal_opened_event(1);
    event.channel = 17;
    desk_jobs_fold_refusal_opened_case(test, &event);
}

static void t_desk_jobs_fold_refusal_opened_zero_rev_high_attempt(ctest_t *test) {
    assist_job_opened event = desk_jobs_fold_refusal_opened_event(1);
    event.revision = 0;
    desk_jobs_fold_refusal_opened_case(test, &event);
    event = desk_jobs_fold_refusal_opened_event(1);
    event.attempt = 101;
    desk_jobs_fold_refusal_opened_case(test, &event);
}

static void t_desk_jobs_fold_refusal_opened_zero_ids(ctest_t *test) {
    assist_job_opened event = desk_jobs_fold_refusal_opened_event(1);
    memset(event.job_id, 0, ASSIST_ID_BYTES);
    desk_jobs_fold_refusal_opened_case(test, &event);
    event = desk_jobs_fold_refusal_opened_event(1);
    memset(event.pub_id, 0, ASSIST_ID_BYTES);
    desk_jobs_fold_refusal_opened_case(test, &event);
    event = desk_jobs_fold_refusal_opened_event(1);
    memset(event.post_id, 0, ASSIST_ID_BYTES);
    desk_jobs_fold_refusal_opened_case(test, &event);
}

static void t_desk_jobs_fold_refusal_opened_zero_hashes(ctest_t *test) {
    assist_job_opened event = desk_jobs_fold_refusal_opened_event(1);
    memset(event.approval_hash, 0, ASSIST_HASH_BYTES);
    desk_jobs_fold_refusal_opened_case(test, &event);
    event = desk_jobs_fold_refusal_opened_event(1);
    memset(event.playbook_hash, 0, ASSIST_HASH_BYTES);
    desk_jobs_fold_refusal_opened_case(test, &event);
}

static void t_desk_jobs_fold_refusal_opened_bad_name(ctest_t *test) {
    assist_job_opened event = desk_jobs_fold_refusal_opened_event(1);
    memcpy(event.playbook_name, "BadName", 7);
    event.playbook_name_bytes = 7;
    desk_jobs_fold_refusal_opened_case(test, &event);
    event = desk_jobs_fold_refusal_opened_event(1);
    event.playbook_name_bytes = 0;
    desk_jobs_fold_refusal_opened_case(test, &event);
}

static void t_desk_jobs_fold_refusal_opened_full_cap(ctest_t *test) {
    uint8_t job_id[ASSIST_ID_BYTES];
    assist_job_opened extra = desk_jobs_fold_refusal_opened_event(65);
    desk_jobs_init(&desk_jobs_fold_refusal_state);
    CHECK(test, helper_set_playbook(&desk_jobs_fold_refusal_state, HELPER_CHANNEL, "site_pb", 0xAA));
    for (uint32_t number = 1; number <= 64; number++) {
        helper_job_spec spec = {.number = number, .channel = HELPER_CHANNEL, .due_utc = 1000};
        CHECK(test, helper_open_job(&desk_jobs_fold_refusal_state, spec, job_id));
    }
    desk_jobs_fold_refusal_snapshot();
    bool folded = desk_jobs_fold_refusal_call(ASSIST_JOB_OPENED, sizeof extra, &extra);
    desk_jobs_fold_refusal_expect_true(test, folded, 1);
}

static void t_desk_jobs_fold_refusal_playbook_bad_channel(ctest_t *test) {
    assist_playbook_set event = desk_jobs_fold_refusal_playbook_event();
    event.channel = 0;
    desk_jobs_fold_refusal_playbook_case(test, &event, "site", 4);
    event = desk_jobs_fold_refusal_playbook_event();
    event.channel = 17;
    desk_jobs_fold_refusal_playbook_case(test, &event, "site", 4);
}

static void t_desk_jobs_fold_refusal_playbook_reserved(ctest_t *test) {
    assist_playbook_set event = desk_jobs_fold_refusal_playbook_event();
    event.reserved[0] = 1;
    desk_jobs_fold_refusal_playbook_case(test, &event, "site", 4);
}

static void t_desk_jobs_fold_refusal_playbook_name_bytes(ctest_t *test) {
    assist_playbook_set event = desk_jobs_fold_refusal_playbook_event();
    event.name_bytes = 0;
    desk_jobs_fold_refusal_playbook_case(test, &event, "site", 4);
    event = desk_jobs_fold_refusal_playbook_event();
    event.name_bytes = 33;
    desk_jobs_fold_refusal_playbook_case(test, &event, "site", 4);
}

static void t_desk_jobs_fold_refusal_playbook_tail_mismatch(ctest_t *test) {
    assist_playbook_set event = desk_jobs_fold_refusal_playbook_event();
    desk_jobs_fold_refusal_playbook_case(test, &event, "sit", 3);
}

static void t_desk_jobs_fold_refusal_playbook_zero_hash(ctest_t *test) {
    assist_playbook_set event = desk_jobs_fold_refusal_playbook_event();
    memset(event.playbook_hash, 0, ASSIST_HASH_BYTES);
    desk_jobs_fold_refusal_playbook_case(test, &event, "site", 4);
}

static void t_desk_jobs_fold_refusal_playbook_bad_name(ctest_t *test) {
    assist_playbook_set event = desk_jobs_fold_refusal_playbook_event();
    event.name_bytes = 7;
    desk_jobs_fold_refusal_playbook_case(test, &event, "BadName", 7);
}

static void t_desk_jobs_fold_refusal_rejected_bad_reason_or_reserved(ctest_t *test) {
    assist_rejected event;
    desk_jobs_init(&desk_jobs_fold_refusal_state);
    memset(&event, 0, sizeof event);
    event.reason = 0;
    desk_jobs_fold_refusal_snapshot();
    bool folded = desk_jobs_fold_refusal_call(ASSIST_REJECTED, sizeof event, &event);
    desk_jobs_fold_refusal_expect_true(test, folded, 1);
    desk_jobs_init(&desk_jobs_fold_refusal_state);
    event.reason = 13;
    desk_jobs_fold_refusal_snapshot();
    folded = desk_jobs_fold_refusal_call(ASSIST_REJECTED, sizeof event, &event);
    desk_jobs_fold_refusal_expect_true(test, folded, 1);
    desk_jobs_init(&desk_jobs_fold_refusal_state);
    event.reason = 1;
    event.reserved[0] = 1;
    desk_jobs_fold_refusal_snapshot();
    folded = desk_jobs_fold_refusal_call(ASSIST_REJECTED, sizeof event, &event);
    desk_jobs_fold_refusal_expect_true(test, folded, 1);
}

static void t_desk_jobs_fold_refusal_pub_due_non_desk(ctest_t *test) {
    editorial_pub_due event = helper_make_open(1, HELPER_CHANNEL, 1000).due;
    event.mode = EDITORIAL_MODE_API;
    desk_jobs_init(&desk_jobs_fold_refusal_state);
    desk_jobs_fold_refusal_snapshot();
    desk_jobs_fold_refusal_module_due(&event);
    CHECK_EQ_U64(test, desk_jobs_fold_refusal_state.pending_count, 0);
    CHECK(test, memcmp(&desk_jobs_fold_refusal_state, &desk_jobs_fold_refusal_saved,
                       sizeof desk_jobs_fold_refusal_state) == 0);
}

static void t_desk_jobs_fold_refusal_pub_due_full_queue(ctest_t *test) {
    desk_jobs_init(&desk_jobs_fold_refusal_state);
    for (uint32_t number = 1; number <= 64; number++) {
        editorial_pub_due event = helper_make_open(number, HELPER_CHANNEL, 1000).due;
        desk_jobs_fold_refusal_module_due(&event);
    }
    CHECK_EQ_U64(test, desk_jobs_fold_refusal_state.pending_count, 64);
    editorial_pub_due extra = helper_make_open(65, HELPER_CHANNEL, 1000).due;
    desk_jobs_fold_refusal_snapshot();
    desk_jobs_fold_refusal_module_due(&extra);
    desk_jobs_fold_refusal_expect_true(test, true, 1);
}

CTEST_SUITE("desk_jobs_fold_refusal",
            {"null_arguments", t_desk_jobs_fold_refusal_null_arguments},
            {"fixed_wrong_length", t_desk_jobs_fold_refusal_fixed_wrong_length},
            {"reported_length_bounds", t_desk_jobs_fold_refusal_reported_length_bounds},
            {"playbook_length_bounds", t_desk_jobs_fold_refusal_playbook_length_bounds},
            {"opened_bad_channel", t_desk_jobs_fold_refusal_opened_bad_channel},
            {"opened_zero_rev_high_attempt", t_desk_jobs_fold_refusal_opened_zero_rev_high_attempt},
            {"opened_zero_ids", t_desk_jobs_fold_refusal_opened_zero_ids},
            {"opened_zero_hashes", t_desk_jobs_fold_refusal_opened_zero_hashes},
            {"opened_bad_name", t_desk_jobs_fold_refusal_opened_bad_name},
            {"opened_full_cap", t_desk_jobs_fold_refusal_opened_full_cap},
            {"playbook_bad_channel", t_desk_jobs_fold_refusal_playbook_bad_channel},
            {"playbook_reserved", t_desk_jobs_fold_refusal_playbook_reserved},
            {"playbook_name_bytes", t_desk_jobs_fold_refusal_playbook_name_bytes},
            {"playbook_tail_mismatch", t_desk_jobs_fold_refusal_playbook_tail_mismatch},
            {"playbook_zero_hash", t_desk_jobs_fold_refusal_playbook_zero_hash},
            {"playbook_bad_name", t_desk_jobs_fold_refusal_playbook_bad_name},
            {"rejected_bad_reason_or_reserved",
             t_desk_jobs_fold_refusal_rejected_bad_reason_or_reserved},
            {"pub_due_non_desk", t_desk_jobs_fold_refusal_pub_due_non_desk},
            {"pub_due_full_queue", t_desk_jobs_fold_refusal_pub_due_full_queue})
