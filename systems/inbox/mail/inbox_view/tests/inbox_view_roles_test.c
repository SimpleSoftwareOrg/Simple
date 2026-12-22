#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/mail/inbox_view/tests/inbox_view_bench.h"

static inbox_view_bench inbox_view_roles_b;

static bool inbox_view_roles_seed_two(void) {
    if (!inbox_view_bench_open(&inbox_view_roles_b)) return false;
    if (!inbox_view_bench_seed_owner(&inbox_view_roles_b, "Owner-Fake@Example.Invalid")) return false;
    if (!inbox_view_bench_add_person(&inbox_view_roles_b, 1, "Owner One", "owner-fake@example.invalid")) return false;
    return inbox_view_bench_add_person(&inbox_view_roles_b, 2, "Staff Two", "staff-fake@example.invalid");
}

static void t_inbox_view_roles_owner_case_insensitive_and_tombstone(ctest_t *test) {
    call_ticket owner_ticket = {.person = 1, .caller = 1};
    call_ticket staff_ticket = {.person = 2, .caller = 1};
    inbox_view_caller owner;
    inbox_view_caller staff;
    CHECK(test, inbox_view_roles_seed_two());
    owner = inbox_view_caller_of(inbox_view_bench_roles(&inbox_view_roles_b), &owner_ticket);
    staff = inbox_view_caller_of(inbox_view_bench_roles(&inbox_view_roles_b), &staff_ticket);
    CHECK(test, owner.active);
    CHECK_EQ_U64(test, owner.role, 2);
    CHECK(test, staff.active);
    CHECK_EQ_U64(test, staff.role, 1);
    evtest_set_source(&inbox_view_roles_b.kit.bench, 20);
    CHECK(test, inbox_view_bench_remove_person(&inbox_view_roles_b, 1));
    owner = inbox_view_caller_of(inbox_view_bench_roles(&inbox_view_roles_b), &owner_ticket);
    CHECK(test, !owner.active);
    CHECK_EQ_U64(test, owner.role, 0);
    evtest_set_source(&inbox_view_roles_b.kit.bench, 10);
    CHECK(test, inbox_view_bench_add_person(&inbox_view_roles_b, 1, "Owner Old", "owner-fake@example.invalid"));
    owner = inbox_view_caller_of(inbox_view_bench_roles(&inbox_view_roles_b), &owner_ticket);
    CHECK(test, !owner.active);
}

static void t_inbox_view_grants_off_by_default_and_scoped(ctest_t *test) {
    uint8_t thread_one[MAIL_ID_BYTES];
    uint8_t thread_two[MAIL_ID_BYTES];
    mail_access_set grant;
    memset(thread_one, 0x11, sizeof thread_one);
    memset(thread_two, 0x22, sizeof thread_two);
    CHECK(test, inbox_view_bench_open(&inbox_view_roles_b));
    CHECK(test, !inbox_view_has_grant(inbox_view_bench_access(&inbox_view_roles_b), 2, thread_one, 100));
    memset(&grant, 0, sizeof grant);
    memcpy(grant.thread_id, thread_one, MAIL_ID_BYTES);
    grant.end_utc = 200;
    grant.person = 2;
    grant.enabled = 1;
    CHECK(test, inbox_view_bench_step(&inbox_view_roles_b, MAIL_ACCESS_SET, &grant, sizeof grant));
    CHECK(test, inbox_view_has_grant(inbox_view_bench_access(&inbox_view_roles_b), 2, thread_one, 200));
    CHECK(test, !inbox_view_has_grant(inbox_view_bench_access(&inbox_view_roles_b), 2, thread_one, 201));
    CHECK(test, !inbox_view_has_grant(inbox_view_bench_access(&inbox_view_roles_b), 2, thread_two, 100));
    grant.enabled = 0;
    CHECK(test, inbox_view_bench_step(&inbox_view_roles_b, MAIL_ACCESS_SET, &grant, sizeof grant));
    CHECK(test, !inbox_view_has_grant(inbox_view_bench_access(&inbox_view_roles_b), 2, thread_one, 100));
    CHECK_EQ_U64(test, inbox_view_bench_access(&inbox_view_roles_b)->grant_count, 0);
}

static void t_inbox_view_access_and_erased_capacities_pinned(ctest_t *test) {
    CHECK(test, inbox_view_bench_open(&inbox_view_roles_b));
    CHECK_EQ_U64(test, INBOX_VIEW_PEOPLE_CAP, 128);
    CHECK_EQ_U64(test, INBOX_VIEW_OWNERS_MAX, 4);
    CHECK_EQ_U64(test, INBOX_VIEW_GRANTS_CAP, 64);
    CHECK_EQ_U64(test, INBOX_VIEW_ERASED_CAP, 256);
    CHECK_EQ_U64(test, sizeof(inbox_view_state), 260432);
    for (uint32_t index = 1; index <= 65; index++) {
        mail_access_set grant = {.end_utc = 0, .person = index, .enabled = 1};
        CHECK(test, inbox_view_bench_step(&inbox_view_roles_b, MAIL_ACCESS_SET, &grant, sizeof grant));
    }
    CHECK_EQ_U64(test, inbox_view_bench_access(&inbox_view_roles_b)->grant_count, 64);
    CHECK_EQ_U64(test, inbox_view_bench_access(&inbox_view_roles_b)->unapplied, 1);
}

static void t_inbox_view_erased_tombstone_blocks_visibility(ctest_t *test) {
    uint8_t thread_key[MAIL_HASH_BYTES];
    uint8_t thread_id[MAIL_ID_BYTES];
    mail_thread_erased erased;
    call_ticket owner_ticket = {.person = 1, .caller = 1};
    inbox_view_caller owner;
    CHECK(test, inbox_view_bench_open(&inbox_view_roles_b));
    CHECK(test, inbox_view_bench_seed_owner(&inbox_view_roles_b, "owner-fake@example.invalid"));
    CHECK(test, inbox_view_bench_add_person(&inbox_view_roles_b, 1, "Owner", "owner-fake@example.invalid"));
    CHECK(test, inbox_view_bench_receive_msg(&inbox_view_roles_b, 3, 0x15, 24));
    memset(thread_key, 0x15, sizeof thread_key);
    CHECK(test, mail_messages_derive_thread_id(3, thread_key, thread_id));
    owner = inbox_view_caller_of(inbox_view_bench_roles(&inbox_view_roles_b), &owner_ticket);
    CHECK_EQ_U64(test, inbox_view_thread_verdict(inbox_view_bench_messages(&inbox_view_roles_b),
                                                 inbox_view_bench_access(&inbox_view_roles_b),
                                                 &owner, thread_id), 1);
    memset(&erased, 0, sizeof erased);
    memcpy(erased.thread_id, thread_id, MAIL_ID_BYTES);
    erased.erased_utc = 1769940000;
    erased.person = 1;
    CHECK(test, inbox_view_bench_step(&inbox_view_roles_b, MAIL_THREAD_ERASED, &erased, sizeof erased));
    CHECK(test, inbox_view_thread_erased(inbox_view_bench_access(&inbox_view_roles_b), thread_id));
    CHECK_EQ_U64(test, inbox_view_thread_verdict(inbox_view_bench_messages(&inbox_view_roles_b),
                                                 inbox_view_bench_access(&inbox_view_roles_b),
                                                 &owner, thread_id), 3);
}

CTEST_SUITE("inbox_view_roles",
            {"inbox_view_roles_owner_case_insensitive_and_tombstone",
             t_inbox_view_roles_owner_case_insensitive_and_tombstone},
            {"inbox_view_grants_off_by_default_and_scoped", t_inbox_view_grants_off_by_default_and_scoped},
            {"inbox_view_access_and_erased_capacities_pinned", t_inbox_view_access_and_erased_capacities_pinned},
            {"inbox_view_erased_tombstone_blocks_visibility", t_inbox_view_erased_tombstone_blocks_visibility})
