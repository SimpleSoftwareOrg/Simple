#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/ds/checkrule/checkrule.h"
#include "lib/fmt/nameno/nameno.h"
#include "lib/mod/buildwork/catalog/buildwork_catalog.h"
#include "lib/mod/buildwork/catalog/buildwork_read.h"
#include "systems/factory_checks/book/catalog/book_read.h"
#include "systems/factory_checks/book/catalog/tests/book_kit.h"

typedef struct pair {
    uint32_t here;
    uint32_t there;
    uint32_t number;
} pair;

typedef struct named_check {
    const char *name;
    const char *digits;
    const char *line;
} named_check;

static void expect_pairs(ctest_t *test, const pair *pairs, size_t count) {
    for (size_t index = 0; index < count; index++) {
        CHECK_EQ_U64(test, pairs[index].here, pairs[index].number);
        CHECK_EQ_U64(test, pairs[index].there, pairs[index].number);
    }
}

static void t_groups_and_stages_are_those_of_the_rule(ctest_t *test) {
    static const pair pairs[] = {
        {BOOK_GROUP_NONE, CHECKRULE_NO_GROUP, 1},       {BOOK_GROUP_SECURITY, CHECKRULE_SECURITY, 2},
        {BOOK_GROUP_MEMORY, CHECKRULE_MEMORY, 3},       {BOOK_GROUP_LOST_DATA, CHECKRULE_LOST_DATA, 4},
        {BOOK_GROUP_SECRETS, CHECKRULE_SECRETS, 5},     {BOOK_GROUP_SANDBOX, CHECKRULE_SANDBOX, 6},
        {BOOK_GROUP_OLD_LOGS, CHECKRULE_OLD_LOGS, 7},   {BOOK_GROUP_WAY_BACK, CHECKRULE_WAY_BACK, 8},
        {BOOK_GROUP_INCIDENT, CHECKRULE_INCIDENT, 9},   {BOOK_STAGE_RECORD, CHECKRULE_RECORD, 1},
        {BOOK_STAGE_REPAIR, CHECKRULE_REPAIR, 2},       {BOOK_STAGE_ADD, CHECKRULE_ADD, 3},
        {BOOK_STAGE_SWITCH, CHECKRULE_SWITCH, 4},       {BOOK_EVERY_EDIT, CHECKRULE_EVERY_EDIT, 1000},
        {BOOK_DIGEST_BYTES, SHA256_BYTES, 32},          {BOOK_NAME_MOST, BUILDWORK_NAME_MOST, 160},
    };
    expect_pairs(test, pairs, sizeof pairs / sizeof pairs[0]);
}

static void t_two_states_have_other_numbers_than_in_the_rule(ctest_t *test) {
    CHECK_EQ_U64(test, BOOK_TRIAL, CHECKRULE_TRIAL);
    CHECK_EQ_U64(test, BOOK_ALWAYS, CHECKRULE_ALWAYS);
    CHECK_EQ_U64(test, BOOK_REMOVED, 3);
    CHECK_EQ_U64(test, CHECKRULE_DRAWN, 3);
    CHECK_EQ_U64(test, BOOK_DRAWN, 4);
    CHECK_EQ_U64(test, CHECKRULE_REMOVED, 4);
}

static void t_a_forgotten_group_is_protected(ctest_t *test) {
    static const unsigned char zeros[BOOK_KNOWN_BYTES];
    book_known forgotten;
    memcpy(&forgotten, zeros, sizeof forgotten);
    CHECK(test, book_group_protected(forgotten.group));
    for (uint32_t group = 0; group <= UINT8_MAX; group++) CHECK_EQ_I64(test, book_group_protected((uint8_t)group), group != BOOK_GROUP_NONE);
}

static void t_a_state_that_nobody_knows_is_always(ctest_t *test) {
    book_known known = {.state = BOOK_REMOVED, .yes = 1, .yes_form = BOOK_YES_COMMIT, .proof = {[BOOK_DIGEST_BYTES - 1] = 1}};
    CHECK_EQ_U64(test, book_state_listed(&known), BOOK_REMOVED);
    known.yes = 0;
    CHECK_EQ_U64(test, book_state_listed(&known), BOOK_ALWAYS);
    known = (book_known){.state = BOOK_REMOVED, .yes = 1, .yes_form = BOOK_YES_COMMIT};
    CHECK_EQ_U64(test, book_state_listed(&known), BOOK_ALWAYS);
    for (uint32_t state = 0; state <= UINT8_MAX; state++) {
        known.state = (uint8_t)state;
        CHECK_EQ_U64(test, book_state_listed(&known), state == BOOK_TRIAL ? BOOK_TRIAL : BOOK_ALWAYS);
    }
}

static void t_the_number_of_a_check_is_the_one_in_an_answer(ctest_t *test) {
    static const named_check named[] = {
        {"lib/ds/box:box_test", "33d164c362dd4a75", "1 missed check=n:shop:lib/ds/box:box_test"},
        {"lib/fmt/line:line_fuzz", "f03389ac3b2b365a", "1 missed check=n:shop:lib/fmt/line:line_fuzz"},
        {"check:structure", "c0c3ef5d07bdccf6", "1 missed check=n:shop:check:structure"},
    };
    static book_kit_record record;
    for (size_t index = 0; index < sizeof named / sizeof named[0]; index++) {
        buildwork_red red = {.status = BUILDWORK_STATUS_FAILED};
        book_missed missed;
        char digits[NAMENO_HEX_DIGITS];
        CHECK(test, buildwork_check_number(core_str_from_cstr("shop"), core_str_from_cstr(named[index].name), &red.check));
        CHECK(test, book_kit_read(core_str_from_cstr(named[index].line), &record));
        memcpy(&missed, record.bytes, sizeof missed);
        CHECK_EQ_U64(test, missed.check, red.check);
        nameno_hex(missed.check, digits);
        CHECK_EQ_MEM(test, digits, sizeof digits, named[index].digits, strlen(named[index].digits));
    }
}

CTEST_SUITE("book_codes",
            {"groups_and_stages_are_those_of_the_rule", t_groups_and_stages_are_those_of_the_rule},
            {"two_states_have_other_numbers_than_in_the_rule", t_two_states_have_other_numbers_than_in_the_rule},
            {"a_forgotten_group_is_protected", t_a_forgotten_group_is_protected},
            {"a_state_that_nobody_knows_is_always", t_a_state_that_nobody_knows_is_always},
            {"the_number_of_a_check_is_the_one_in_an_answer", t_the_number_of_a_check_is_the_one_in_an_answer})
