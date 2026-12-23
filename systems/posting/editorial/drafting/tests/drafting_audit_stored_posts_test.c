#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "drafting_audit_helpers.h"

enum { DRAFTING_AUDIT_POST_BUFFER = 8500 };

static drafting_state drafting_audit_post_state;
static unsigned char drafting_audit_post_payload[DRAFTING_AUDIT_POST_BUFFER];

static editorial_post_drafted drafting_audit_post_fact(uint32_t number, uint32_t revision, uint32_t event_number) {
    static editorial_post_drafted event;
    memset(&event, 0, sizeof event);
    drafting_audit_fill_id(event.post_id, number);
    drafting_audit_fill_id(event.event_id, event_number);
    event.revision = revision;
    event.channel = 1;
    event.brand = 1;
    event.kind = 0;
    event.lang[0] = 'e';
    event.lang[1] = 'n';
    event.origin = 1;
    return event;
}

static void drafting_audit_post_drop(ctest_t *test, const editorial_post_drafted *event, uint32_t tail_len) {
    memset(drafting_audit_post_payload, 0, sizeof drafting_audit_post_payload);
    memcpy(drafting_audit_post_payload, event, sizeof *event);
    if (tail_len > 0) memset(drafting_audit_post_payload + sizeof *event, 't', tail_len);
    drafting_audit_drop(test, &drafting_audit_post_state,
                        &(const drafting_audit_case){.kind = EDITORIAL_POST_DRAFTED,
                                                    .len = (uint32_t)sizeof *event + tail_len,
                                                    .payload = drafting_audit_post_payload});
}

static void drafting_audit_post_seed(ctest_t *test, uint32_t revision) {
    static editorial_post_drafted event;
    event = drafting_audit_post_fact(1, revision, 1);
    drafting_init(&drafting_audit_post_state);
    CHECK(test, drafting_audit_fold_raw(&drafting_audit_post_state, EDITORIAL_POST_DRAFTED, sizeof event, &event));
}

static void t_post_drafted_scalar_refusals(ctest_t *test) {
    static editorial_post_drafted event;
    drafting_init(&drafting_audit_post_state);
    event = drafting_audit_post_fact(1, 0, 1);
    drafting_audit_post_drop(test, &event, 0);
    event = drafting_audit_post_fact(1, 1, 1);
    event.channel = 0;
    drafting_audit_post_drop(test, &event, 0);
    event = drafting_audit_post_fact(1, 1, 1);
    event.channel = 17;
    drafting_audit_post_drop(test, &event, 0);
    event = drafting_audit_post_fact(1, 1, 1);
    event.brand = 0;
    drafting_audit_post_drop(test, &event, 0);
    event = drafting_audit_post_fact(1, 1, 1);
    event.brand = 9;
    drafting_audit_post_drop(test, &event, 0);
    event = drafting_audit_post_fact(1, 1, 1);
    event.kind = 4;
    drafting_audit_post_drop(test, &event, 0);
}

static void t_post_drafted_language_and_padding_refusals(ctest_t *test) {
    static editorial_post_drafted event;
    drafting_init(&drafting_audit_post_state);
    event = drafting_audit_post_fact(1, 1, 1);
    event.lang[0] = 'E';
    drafting_audit_post_drop(test, &event, 0);
    event = drafting_audit_post_fact(1, 1, 1);
    event.lang[1] = '1';
    drafting_audit_post_drop(test, &event, 0);
    event = drafting_audit_post_fact(1, 1, 1);
    event.reserved[0] = 1;
    drafting_audit_post_drop(test, &event, 0);
}

static void t_post_drafted_text_refusals(ctest_t *test) {
    static editorial_post_drafted event;
    event = drafting_audit_post_fact(1, 1, 1);
    drafting_init(&drafting_audit_post_state);
    event.text_bytes = 8193;
    drafting_audit_post_drop(test, &event, 0);
    event = drafting_audit_post_fact(1, 1, 1);
    event.text_bytes = 4;
    drafting_audit_post_drop(test, &event, 0);
    event = drafting_audit_post_fact(1, 1, 1);
    event.text_bytes = 4;
    drafting_audit_post_drop(test, &event, 5);
}

static void t_post_drafted_scalar_boundaries_accepted(ctest_t *test) {
    static editorial_post_drafted event;
    event = drafting_audit_post_fact(1, 1, 1);
    drafting_init(&drafting_audit_post_state);
    drafting_audit_accept(test, &drafting_audit_post_state,
                          &(const drafting_audit_case){.kind = EDITORIAL_POST_DRAFTED,
                                                      .len = sizeof event,
                                                      .payload = &event});
    CHECK_EQ_U64(test, drafting_audit_post_state.post_count, 1);
    CHECK_EQ_U64(test, drafting_audit_post_state.posts[0].state, EDITORIAL_POST_DRAFT);
    event = drafting_audit_post_fact(2, UINT32_MAX, 2);
    event.channel = 16;
    event.brand = 8;
    event.kind = 3;
    event.lang[0] = 'z';
    event.lang[1] = 'z';
    event.image_count = 4;
    event.origin = 2;
    drafting_audit_accept(test, &drafting_audit_post_state,
                          &(const drafting_audit_case){.kind = EDITORIAL_POST_DRAFTED,
                                                      .len = sizeof event,
                                                      .payload = &event});
    CHECK_EQ_U64(test, drafting_audit_post_state.post_count, 2);
}

static void t_post_drafted_text_boundary_accepted(ctest_t *test) {
    static editorial_post_drafted event;
    event = drafting_audit_post_fact(3, 1, 3);
    event.text_bytes = 8192;
    memset(drafting_audit_post_payload, 0, sizeof drafting_audit_post_payload);
    memcpy(drafting_audit_post_payload, &event, sizeof event);
    memset(drafting_audit_post_payload + sizeof event, 't', 8192);
    drafting_init(&drafting_audit_post_state);
    drafting_audit_accept(test, &drafting_audit_post_state,
                          &(const drafting_audit_case){.kind = EDITORIAL_POST_DRAFTED,
                                                      .len = (uint32_t)sizeof event + 8192u,
                                                      .payload = drafting_audit_post_payload});
    CHECK_EQ_U64(test, drafting_audit_post_state.post_count, 1);
}

static void t_stored_post_image_count_five_refused(ctest_t *test) {
    static editorial_post_drafted event;
    event = drafting_audit_post_fact(1, 1, 1);
    event.image_count = 5;
    drafting_init(&drafting_audit_post_state);
    drafting_audit_post_drop(test, &event, 0);
    CHECK_EQ_U64(test, drafting_audit_post_state.post_count, 0);
}

static void t_stored_post_origin_outside_one_two_refused(ctest_t *test) {
    static editorial_post_drafted event;
    event = drafting_audit_post_fact(1, 1, 1);
    event.origin = 0;
    drafting_init(&drafting_audit_post_state);
    drafting_audit_post_drop(test, &event, 0);
    event.origin = 3;
    drafting_audit_post_drop(test, &event, 0);
    CHECK_EQ_U64(test, drafting_audit_post_state.post_count, 0);
}

static void t_post_drafted_capacity_2048_at_value_and_one_past(ctest_t *test) {
    static editorial_post_drafted extra;
    drafting_init(&drafting_audit_post_state);
    for (uint32_t number = 1; number <= 2048; number++) {
        static editorial_post_drafted event;
        event = drafting_audit_post_fact(number, 1, number);
        CHECK(test, drafting_audit_fold_raw(&drafting_audit_post_state, EDITORIAL_POST_DRAFTED, sizeof event, &event));
    }
    CHECK_EQ_U64(test, drafting_audit_post_state.post_count, 2048);
    CHECK_EQ_U64(test, drafting_audit_post_state.unapplied, 0);
    extra = drafting_audit_post_fact(2049, 1, 2049);
    drafting_audit_post_drop(test, &extra, 0);
    CHECK_EQ_U64(test, drafting_audit_post_state.post_count, 2048);
}

static void t_post_stale_and_approved_older_revision_refused(ctest_t *test) {
    editorial_post_stale stale = {0};
    editorial_post_approved approved = {0};
    drafting_audit_post_seed(test, 2);
    drafting_audit_fill_id(stale.post_id, 1);
    stale.revision = 1;
    stale.reason = 1;
    drafting_audit_drop(test, &drafting_audit_post_state, &(const drafting_audit_case){.kind = EDITORIAL_POST_STALE, .len = sizeof stale, .payload = &stale});
    memcpy(approved.post_id, stale.post_id, 16);
    approved.revision = 1;
    approved.person = 1;
    drafting_audit_drop(test, &drafting_audit_post_state,
                        &(const drafting_audit_case){.kind = EDITORIAL_POST_APPROVED,
                                                    .len = sizeof approved,
                                                    .payload = &approved});
}

static void t_post_scheduled_older_revision_refused(ctest_t *test) {
    editorial_post_scheduled scheduled = {0};
    drafting_audit_post_seed(test, 2);
    drafting_audit_fill_id(scheduled.post_id, 1);
    scheduled.revision = 1;
    scheduled.channel = 1;
    drafting_audit_drop(test, &drafting_audit_post_state,
                        &(const drafting_audit_case){.kind = EDITORIAL_POST_SCHEDULED,
                                                    .len = sizeof scheduled,
                                                    .payload = &scheduled});
}

static void t_post_rejected_withdrawn_older_revision_refused(ctest_t *test) {
    editorial_post_rejected rejected = {0};
    editorial_post_withdrawn withdrawn = {0};
    uint8_t post_id[16];
    drafting_audit_post_seed(test, 2);
    drafting_audit_fill_id(post_id, 1);
    memcpy(rejected.post_id, post_id, 16);
    rejected.revision = 1;
    rejected.person = 1;
    rejected.reason = 1;
    rejected.actor = 1;
    drafting_audit_drop(test, &drafting_audit_post_state,
                        &(const drafting_audit_case){.kind = EDITORIAL_POST_REJECTED,
                                                    .len = sizeof rejected,
                                                    .payload = &rejected});
    memcpy(withdrawn.post_id, post_id, 16);
    withdrawn.revision = 1;
    withdrawn.reason = 1;
    withdrawn.actor = 1;
    drafting_audit_drop(test, &drafting_audit_post_state,
                        &(const drafting_audit_case){.kind = EDITORIAL_POST_WITHDRAWN,
                                                    .len = sizeof withdrawn,
                                                    .payload = &withdrawn});
}

static void t_post_transition_unknown_id_refused(ctest_t *test) {
    editorial_post_stale stale;
    memset(&stale, 0, sizeof stale);
    drafting_audit_fill_id(stale.post_id, 99);
    stale.revision = 1;
    stale.reason = 1;
    drafting_init(&drafting_audit_post_state);
    drafting_audit_drop(test, &drafting_audit_post_state, &(const drafting_audit_case){.kind = EDITORIAL_POST_STALE, .len = sizeof stale, .payload = &stale});
}

static void t_post_stale_and_approved_states_accepted(ctest_t *test) {
    editorial_post_stale stale = {0};
    editorial_post_approved approved = {0};
    drafting_audit_post_seed(test, 1);
    drafting_audit_fill_id(stale.post_id, 1);
    stale.revision = 1;
    stale.reason = 1;
    drafting_audit_accept(test, &drafting_audit_post_state,
                          &(const drafting_audit_case){.kind = EDITORIAL_POST_STALE,
                                                      .len = sizeof stale,
                                                      .payload = &stale});
    CHECK_EQ_U64(test, drafting_audit_post_state.posts[0].state, EDITORIAL_POST_STALE_STATE);
    memcpy(approved.post_id, stale.post_id, 16);
    approved.revision = 1;
    approved.person = 1;
    drafting_audit_accept(test, &drafting_audit_post_state,
                          &(const drafting_audit_case){.kind = EDITORIAL_POST_APPROVED,
                                                      .len = sizeof approved,
                                                      .payload = &approved});
    CHECK_EQ_U64(test, drafting_audit_post_state.posts[0].state, EDITORIAL_POST_APPROVED_STATE);
}

static void t_post_stale_by_a_persons_edit_accepted(ctest_t *test) {
    editorial_post_stale stale = {.revision = 1, .reason = EDITORIAL_STALE_PERSON_EDITS};
    drafting_audit_post_seed(test, 1);
    drafting_audit_fill_id(stale.post_id, 1);
    drafting_audit_accept(test, &drafting_audit_post_state,
                          &(const drafting_audit_case){.kind = EDITORIAL_POST_STALE, .len = sizeof stale, .payload = &stale});
    CHECK_EQ_U64(test, drafting_audit_post_state.posts[0].state, EDITORIAL_POST_STALE_STATE);
}

static void t_post_scheduled_state_accepted(ctest_t *test) {
    editorial_post_scheduled scheduled = {0};
    drafting_audit_post_seed(test, 1);
    drafting_audit_fill_id(scheduled.post_id, 1);
    scheduled.revision = 1;
    scheduled.channel = 1;
    drafting_audit_accept(test, &drafting_audit_post_state,
                          &(const drafting_audit_case){.kind = EDITORIAL_POST_SCHEDULED,
                                                      .len = sizeof scheduled,
                                                      .payload = &scheduled});
    CHECK_EQ_U64(test, drafting_audit_post_state.posts[0].state, EDITORIAL_POST_SCHEDULED_STATE);
}

static void t_post_rejected_withdrawn_states_accepted(ctest_t *test) {
    editorial_post_rejected rejected = {0};
    editorial_post_withdrawn withdrawn = {0};
    uint8_t post_id[16];
    drafting_audit_post_seed(test, 1);
    drafting_audit_fill_id(post_id, 1);
    memcpy(rejected.post_id, post_id, 16);
    rejected.revision = 1;
    rejected.person = 1;
    rejected.reason = 1;
    rejected.actor = 1;
    drafting_audit_accept(test, &drafting_audit_post_state,
                          &(const drafting_audit_case){.kind = EDITORIAL_POST_REJECTED,
                                                      .len = sizeof rejected,
                                                      .payload = &rejected});
    CHECK_EQ_U64(test, drafting_audit_post_state.posts[0].state, EDITORIAL_POST_REJECTED_STATE);
    memcpy(withdrawn.post_id, post_id, 16);
    withdrawn.revision = 1;
    withdrawn.reason = 1;
    withdrawn.actor = 1;
    drafting_audit_accept(test, &drafting_audit_post_state,
                          &(const drafting_audit_case){.kind = EDITORIAL_POST_WITHDRAWN,
                                                      .len = sizeof withdrawn,
                                                      .payload = &withdrawn});
    CHECK_EQ_U64(test, drafting_audit_post_state.posts[0].state, EDITORIAL_POST_WITHDRAWN_STATE);
}

static void drafting_audit_post_refuse(ctest_t *test, uint16_t kind, uint32_t len, const void *payload) {
    drafting_audit_drop(test, &drafting_audit_post_state,
                        &(const drafting_audit_case){.kind = kind, .len = len, .payload = payload});
}

static void t_post_stale_bad_reason_or_padding_refused(ctest_t *test) {
    editorial_post_stale stale = {0};
    drafting_audit_post_seed(test, 1);
    drafting_audit_fill_id(stale.post_id, 1);
    stale.revision = 1;
    drafting_audit_post_refuse(test, EDITORIAL_POST_STALE, sizeof stale, &stale);
    stale.reason = EDITORIAL_STALE_MAX + 1;
    drafting_audit_post_refuse(test, EDITORIAL_POST_STALE, sizeof stale, &stale);
    stale.reason = 5;
    stale.reserved[0] = 1;
    drafting_audit_post_refuse(test, EDITORIAL_POST_STALE, sizeof stale, &stale);
}

static void t_post_approved_without_person_refused(ctest_t *test) {
    editorial_post_approved approved = {0};
    drafting_audit_post_seed(test, 1);
    drafting_audit_fill_id(approved.post_id, 1);
    approved.revision = 1;
    drafting_audit_post_refuse(test, EDITORIAL_POST_APPROVED, sizeof approved, &approved);
}

static void t_post_scheduled_bad_channel_or_padding_refused(ctest_t *test) {
    editorial_post_scheduled scheduled = {0};
    drafting_audit_post_seed(test, 1);
    drafting_audit_fill_id(scheduled.post_id, 1);
    scheduled.revision = 1;
    drafting_audit_post_refuse(test, EDITORIAL_POST_SCHEDULED, sizeof scheduled, &scheduled);
    scheduled.channel = 17;
    drafting_audit_post_refuse(test, EDITORIAL_POST_SCHEDULED, sizeof scheduled, &scheduled);
    scheduled.channel = 16;
    scheduled.reserved[0] = 1;
    drafting_audit_post_refuse(test, EDITORIAL_POST_SCHEDULED, sizeof scheduled, &scheduled);
}

static editorial_post_rejected drafting_audit_post_rejection(void) {
    editorial_post_rejected rejected = {.revision = 1, .person = 1, .reason = 1, .actor = 1};
    drafting_audit_fill_id(rejected.post_id, 1);
    return rejected;
}

static void t_post_rejected_bad_fields_refused(ctest_t *test) {
    editorial_post_rejected rejected = drafting_audit_post_rejection();
    drafting_audit_post_seed(test, 1);
    rejected.note_bytes = 5;
    drafting_audit_post_refuse(test, EDITORIAL_POST_REJECTED, sizeof rejected, &rejected);
    rejected = drafting_audit_post_rejection();
    rejected.reason = 0;
    drafting_audit_post_refuse(test, EDITORIAL_POST_REJECTED, sizeof rejected, &rejected);
    rejected = drafting_audit_post_rejection();
    rejected.actor = 3;
    drafting_audit_post_refuse(test, EDITORIAL_POST_REJECTED, sizeof rejected, &rejected);
    rejected = drafting_audit_post_rejection();
    rejected.reserved[0] = 1;
    drafting_audit_post_refuse(test, EDITORIAL_POST_REJECTED, sizeof rejected, &rejected);
}

static editorial_post_withdrawn drafting_audit_post_withdrawal(void) {
    editorial_post_withdrawn withdrawn = {.revision = 1, .reason = 1, .actor = 1};
    drafting_audit_fill_id(withdrawn.post_id, 1);
    return withdrawn;
}

static void t_post_withdrawn_bad_fields_refused(ctest_t *test) {
    editorial_post_withdrawn withdrawn = drafting_audit_post_withdrawal();
    drafting_audit_post_seed(test, 1);
    withdrawn.note_bytes = 512;
    drafting_audit_post_refuse(test, EDITORIAL_POST_WITHDRAWN, sizeof withdrawn, &withdrawn);
    withdrawn = drafting_audit_post_withdrawal();
    withdrawn.reason = 5;
    drafting_audit_post_refuse(test, EDITORIAL_POST_WITHDRAWN, sizeof withdrawn, &withdrawn);
    withdrawn = drafting_audit_post_withdrawal();
    withdrawn.actor = 0;
    drafting_audit_post_refuse(test, EDITORIAL_POST_WITHDRAWN, sizeof withdrawn, &withdrawn);
    withdrawn = drafting_audit_post_withdrawal();
    withdrawn.reserved[3] = 1;
    drafting_audit_post_refuse(test, EDITORIAL_POST_WITHDRAWN, sizeof withdrawn, &withdrawn);
}

static void t_older_or_same_post_drafted_revision_refused(ctest_t *test) {
    static editorial_post_drafted event;
    drafting_audit_post_seed(test, 2);
    event = drafting_audit_post_fact(1, 1, 1);
    drafting_audit_post_drop(test, &event, 0);
    event = drafting_audit_post_fact(1, 2, 1);
    drafting_audit_post_drop(test, &event, 0);
    CHECK_EQ_U64(test, drafting_audit_post_state.posts[0].revision, 2);
    CHECK_EQ_U64(test, drafting_audit_post_state.post_count, 1);
}

static void t_post_drafted_duplicate_updates_without_second_slot(ctest_t *test) {
    static editorial_post_drafted first;
    first = drafting_audit_post_fact(1, 1, 1);
    static editorial_post_drafted second;
    second = drafting_audit_post_fact(1, 2, 1);
    drafting_init(&drafting_audit_post_state);
    drafting_audit_accept(test, &drafting_audit_post_state,
                          &(const drafting_audit_case){.kind = EDITORIAL_POST_DRAFTED,
                                                      .len = sizeof first,
                                                      .payload = &first});
    drafting_audit_accept(test, &drafting_audit_post_state,
                          &(const drafting_audit_case){.kind = EDITORIAL_POST_DRAFTED,
                                                      .len = sizeof second,
                                                      .payload = &second});
    CHECK_EQ_U64(test, drafting_audit_post_state.post_count, 1);
    CHECK_EQ_U64(test, drafting_audit_post_state.posts[0].revision, 2);
}

CTEST_SUITE("drafting_audit_stored_posts",
            {"post_drafted_scalar_refusals", t_post_drafted_scalar_refusals},
            {"post_drafted_language_and_padding_refusals", t_post_drafted_language_and_padding_refusals},
            {"post_drafted_text_refusals", t_post_drafted_text_refusals},
            {"post_drafted_scalar_boundaries_accepted", t_post_drafted_scalar_boundaries_accepted},
            {"post_drafted_text_boundary_accepted", t_post_drafted_text_boundary_accepted},
            {"stored_post_image_count_five_refused", t_stored_post_image_count_five_refused},
            {"stored_post_origin_outside_one_two_refused", t_stored_post_origin_outside_one_two_refused},
            {"post_drafted_capacity_2048_at_value_and_one_past", t_post_drafted_capacity_2048_at_value_and_one_past},
            {"post_stale_and_approved_older_revision_refused", t_post_stale_and_approved_older_revision_refused},
            {"post_scheduled_older_revision_refused", t_post_scheduled_older_revision_refused},
            {"post_rejected_withdrawn_older_revision_refused", t_post_rejected_withdrawn_older_revision_refused},
            {"post_transition_unknown_id_refused", t_post_transition_unknown_id_refused},
            {"post_stale_and_approved_states_accepted", t_post_stale_and_approved_states_accepted},
            {"post_stale_by_a_persons_edit_accepted", t_post_stale_by_a_persons_edit_accepted},
            {"post_scheduled_state_accepted", t_post_scheduled_state_accepted},
            {"post_rejected_withdrawn_states_accepted", t_post_rejected_withdrawn_states_accepted},
            {"post_stale_bad_reason_or_padding_refused", t_post_stale_bad_reason_or_padding_refused},
            {"post_approved_without_person_refused", t_post_approved_without_person_refused},
            {"post_scheduled_bad_channel_or_padding_refused", t_post_scheduled_bad_channel_or_padding_refused},
            {"post_rejected_bad_fields_refused", t_post_rejected_bad_fields_refused},
            {"post_withdrawn_bad_fields_refused", t_post_withdrawn_bad_fields_refused},
            {"older_or_same_post_drafted_revision_refused", t_older_or_same_post_drafted_revision_refused},
            {"post_drafted_duplicate_updates_without_second_slot", t_post_drafted_duplicate_updates_without_second_slot})
