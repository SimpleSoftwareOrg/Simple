#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "drafting_audit_helpers.h"
#include "systems/posting/foreign/posting_foreign.h"
static drafting_state drafting_audit_fold_state;
static unsigned char drafting_audit_fold_bytes[64];
static void t_stored_event_removed_unknown_id_counted_unapplied(ctest_t *test) {
    calendar_drop_event event;
    drafting_init(&drafting_audit_fold_state);
    drafting_audit_fill_id(event.event_id, 99);
    CHECK(test, drafting_audit_fold_raw(&drafting_audit_fold_state, POSTING_FOREIGN_CALENDAR_EVENT_REMOVED,
                                        sizeof event, &event));
    CHECK_EQ_U64(test, drafting_audit_fold_state.unapplied, 1);
    CHECK_EQ_U64(test, drafting_audit_fold_state.event_count, 0);
    CHECK_EQ_U64(test, posting_event_times_phase(&drafting_audit_fold_state.times, event.event_id), POSTING_EVENT_ENDED);
}

static void t_stored_fold_unknown_kind_and_wrong_length_refused(ctest_t *test) {
    unsigned char bytes[16] = {0};
    drafting_init(&drafting_audit_fold_state);
    drafting_audit_unhandled(test, &drafting_audit_fold_state,
                             &(const drafting_audit_case){.kind = 0xFFFFu, .len = 0, .payload = NULL});
    drafting_audit_unhandled(test, &drafting_audit_fold_state,
                             &(const drafting_audit_case){.kind = POSTING_FOREIGN_PEOPLE_ADDED, .len = 16,
                                                          .payload = bytes});
    drafting_audit_unhandled(test, &drafting_audit_fold_state,
                             &(const drafting_audit_case){.kind = POSTING_FOREIGN_CALENDAR_EVENT_SET,
                                                         .len = 39,
                                                         .payload = bytes});
    drafting_audit_unhandled(test, &drafting_audit_fold_state,
                             &(const drafting_audit_case){.kind = POSTING_FOREIGN_CALENDAR_EVENT_NAMED,
                                                         .len = 23,
                                                         .payload = bytes});
    drafting_audit_unhandled(test, &drafting_audit_fold_state,
                             &(const drafting_audit_case){.kind = POSTING_FOREIGN_CALENDAR_EVENT_REMOVED,
                                                         .len = 15,
                                                         .payload = bytes});
}

static void t_stored_fold_null_arguments_refused(ctest_t *test) {
    ev_head head = {.kind = POSTING_FOREIGN_CALENDAR_EVENT_SET, .len = sizeof(calendar_event_set)};
    drafting_init(&drafting_audit_fold_state);
    drafting_audit_snapshot(&drafting_audit_fold_state);
    CHECK(test, !drafting_fold(NULL, &head, drafting_audit_fold_bytes));
    CHECK(test, !drafting_fold(&drafting_audit_fold_state, NULL, drafting_audit_fold_bytes));
    CHECK(test, !drafting_fold(&drafting_audit_fold_state, &head, NULL));
    CHECK(test, drafting_audit_state_equal(&drafting_audit_fold_state));
}

CTEST_SUITE("drafting_audit_stored_fold",
            {"stored_event_removed_unknown_id_counted_unapplied",
             t_stored_event_removed_unknown_id_counted_unapplied},
            {"stored_fold_unknown_kind_and_wrong_length_refused",
             t_stored_fold_unknown_kind_and_wrong_length_refused},
            {"stored_fold_null_arguments_refused", t_stored_fold_null_arguments_refused})
