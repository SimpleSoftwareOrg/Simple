#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_rights/posting_rights.h"

static posting_ask_access rights_book;

static bool rights_editor(uint32_t person, uint8_t role) {
    editorial_posting_editor_set event = {.person = person, .role = role};
    ev_head head = {.kind = EDITORIAL_POSTING_EDITOR_SET, .len = sizeof event, .seq = 1u};
    return posting_ask_fold(&rights_book, &head, &event);
}

static bool rights_approver(uint32_t person, uint8_t enabled) {
    editorial_posting_approver_set event = {.person = person, .enabled = enabled};
    ev_head head = {.kind = EDITORIAL_POSTING_APPROVER_SET, .len = sizeof event, .seq = 1u};
    return posting_ask_fold(&rights_book, &head, &event);
}

static void t_rights_are_given_and_taken(ctest_t *test) {
    posting_ask_init(&rights_book);
    CHECK_EQ_U64(test, posting_ask_role_of(&rights_book, 5u), POSTING_ROLE_NONE);
    CHECK(test, !posting_ask_is_approver(&rights_book, 5u));
    CHECK(test, rights_editor(5u, POSTING_ROLE_EDITOR));
    CHECK(test, rights_approver(5u, 1u));
    CHECK_EQ_U64(test, posting_ask_role_of(&rights_book, 5u), POSTING_ROLE_EDITOR);
    CHECK(test, posting_ask_is_approver(&rights_book, 5u));
    CHECK(test, rights_editor(5u, POSTING_ROLE_NONE));
    CHECK(test, rights_approver(5u, 0u));
    CHECK_EQ_U64(test, posting_ask_role_of(&rights_book, 5u), POSTING_ROLE_NONE);
    CHECK(test, !posting_ask_is_approver(&rights_book, 5u));
}

static void t_rights_stop_at_their_limits(ctest_t *test) {
    posting_ask_init(&rights_book);
    for (uint32_t person = 1u; person <= 129u; person++) {
        CHECK(test, rights_editor(person, POSTING_ROLE_READER));
    }
    for (uint32_t person = 1u; person <= 65u; person++) {
        CHECK(test, rights_approver(person, 1u));
    }
    CHECK_EQ_U64(test, posting_ask_editor_count(&rights_book), 128);
    CHECK_EQ_U64(test, posting_ask_approver_count(&rights_book), 64);
    CHECK_EQ_U64(test, posting_ask_unapplied_count(&rights_book), 2);
    CHECK(test, !posting_ask_is_approver(&rights_book, 65u));
}

static void t_rights_audit_ring_keeps_the_last(ctest_t *test) {
    editorial_posting_audited event = {.person = 5u, .outcome = POSTING_AUDIT_ALLOWED, .caller = CALL_CALLER_PERSON};
    ev_head head = {.kind = EDITORIAL_POSTING_AUDITED, .len = sizeof event, .seq = 1u};
    posting_ask_init(&rights_book);
    CHECK(test, posting_ask_audit_last(&rights_book) == NULL);
    for (uint32_t person = 1u; person <= 65u; person++) {
        event.person = person;
        CHECK(test, posting_ask_fold(&rights_book, &head, &event));
    }
    CHECK_EQ_U64(test, posting_ask_audit_total(&rights_book), 65);
    CHECK_EQ_U64(test, rights_book.audit_count, 64);
    CHECK_EQ_U64(test, posting_ask_audit_last(&rights_book)->person, 65);
}

CTEST_SUITE("posting_rights",
            {"are_given_and_taken", t_rights_are_given_and_taken},
            {"stop_at_their_limits", t_rights_stop_at_their_limits},
            {"audit_ring_keeps_the_last", t_rights_audit_ring_keeps_the_last})
