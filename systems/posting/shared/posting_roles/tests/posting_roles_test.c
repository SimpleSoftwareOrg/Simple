#include "ctest/ctest.h"
#include "systems/posting/shared/posting_roles/posting_roles.h"

static posting_roles_row role_rows[POSTING_ROLES_CAP];

static bool role_give(uint32_t person, uint8_t role) {
    return posting_roles_set(role_rows, person, role);
}

static void t_role_is_set_changed_and_taken_away(ctest_t *test) {
    role_rows[0] = (posting_roles_row){0};
    CHECK_EQ_U64(test, posting_roles_of(role_rows, 12), 0);
    CHECK(test, role_give(12, 2));
    CHECK(test, role_give(13, 1));
    CHECK_EQ_U64(test, posting_roles_of(role_rows, 12), 2);
    CHECK_EQ_U64(test, posting_roles_of(role_rows, 13), 1);
    CHECK(test, role_give(12, 1));
    CHECK_EQ_U64(test, posting_roles_of(role_rows, 12), 1);
    CHECK(test, role_give(12, 0));
    CHECK(test, role_give(12, 0));
    CHECK_EQ_U64(test, posting_roles_of(role_rows, 12), 0);
    CHECK_EQ_U64(test, posting_roles_of(role_rows, 13), 1);
    CHECK(test, role_give(13, 0));
}

static void t_wrong_role_facts_change_nothing(ctest_t *test) {
    CHECK(test, !role_give(0, 2));
    CHECK(test, !role_give(12, 3));
    CHECK(test, !posting_roles_set(NULL, 12, 2));
    CHECK_EQ_U64(test, posting_roles_of(role_rows, 12), 0);
    CHECK_EQ_U64(test, posting_roles_of(role_rows, 0), 0);
    CHECK_EQ_U64(test, posting_roles_of(NULL, 12), 0);
    role_rows[5] = (posting_roles_row){.person = 12, .role = 9, .used = 1};
    CHECK_EQ_U64(test, posting_roles_of(role_rows, 12), 0);
    role_rows[5] = (posting_roles_row){0};
}

static void t_person_129_gets_a_role_once_a_row_is_free(ctest_t *test) {
    for (uint32_t person = 1; person <= 128; person++) CHECK(test, role_give(person, 2));
    CHECK(test, !role_give(129, 2));
    CHECK(test, role_give(128, 1));
    CHECK_EQ_U64(test, posting_roles_of(role_rows, 129), 0);
    CHECK(test, role_give(64, 0));
    CHECK(test, role_give(129, 2));
    CHECK_EQ_U64(test, posting_roles_of(role_rows, 129), 2);
    CHECK_EQ_U64(test, posting_roles_of(role_rows, 1), 2);
}

CTEST_SUITE("posting_roles", {"role_is_set_changed_and_taken_away", t_role_is_set_changed_and_taken_away},
            {"wrong_role_facts_change_nothing", t_wrong_role_facts_change_nothing},
            {"person_129_gets_a_role_once_a_row_is_free", t_person_129_gets_a_role_once_a_row_is_free})
