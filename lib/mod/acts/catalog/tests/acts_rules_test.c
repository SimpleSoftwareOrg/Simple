#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/acts/catalog/acts_rules.h"

enum { ANNA = 1, PROJECT = 70 };

static const int64_t minute_us = (int64_t)60 * 1000000;

static acts_waiting waiting;
static people_members members;
static people_teams teams;
static passkeys_keys keys;
static acts_open act;

static acts_rights clean(void) {
    memset(&act, 0, sizeof act);
    memset(&waiting, 0, sizeof waiting);
    memset(&members, 0, sizeof members);
    memset(&teams, 0, sizeof teams);
    memset(&keys, 0, sizeof keys);
    return (acts_rights){.members = &members, .teams = &teams, .keys = &keys};
}

static void t_a_count_past_a_table_is_read_as_the_table(ctest_t *test) {
    acts_rights rights = clean();
    act.kind = ACTS_NEW_VERSION;
    act.whose = PROJECT;
    waiting.count = UINT32_MAX;
    members.count = UINT32_MAX;
    teams.count = UINT32_MAX;
    keys.count = 1;
    keys.rows[0].key = 1;
    keys.rows[0].person = ANNA;
    CHECK_EQ_U64(test, acts_held(&waiting), ACTS_OPEN_MOST);
    CHECK(test, acts_of(&waiting, 5) == NULL && acts_listed(&waiting, ACTS_OPEN_MOST) == NULL);
    CHECK_EQ_I64(test, acts_may_agree(&rights, &act, ANNA), ACTS_NO_MEMBER);
    members.rows[PEOPLE_MOST - 1].person = ANNA;
    CHECK_EQ_I64(test, acts_may_agree(&rights, &act, ANNA), ACTS_NOT_THEIRS);
    teams.rows[PEOPLE_TEAM_ROWS_MOST - 1] = (people_team_row){.person = ANNA, .project = PROJECT};
    CHECK_EQ_I64(test, acts_may_agree(&rights, &act, ANNA), ACTS_COUNTS);
}

static void t_each_no_has_its_reason(ctest_t *test) {
    acts_rights rights = clean();
    acts_agreed yes = {.person = ANNA, .key = 1};
    act.kind = ACTS_DELETE;
    members.count = 1;
    members.rows[0].person = ANNA;
    CHECK_EQ_I64(test, acts_may_agree(&rights, &act, 0), ACTS_NO_MEMBER);
    CHECK_EQ_I64(test, acts_may_agree(&rights, &act, ANNA), ACTS_NOT_THEIRS);
    members.rows[0].owner = 1;
    CHECK_EQ_I64(test, acts_may_agree(&rights, &act, ANNA), ACTS_NOT_THEIR_PASSKEY);
    CHECK_EQ_I64(test, acts_yes_allowed(&rights, &act, &yes), ACTS_NOT_THEIR_PASSKEY);
    keys.count = 1;
    keys.rows[0].key = 1;
    keys.rows[0].person = ANNA;
    CHECK_EQ_I64(test, acts_yes_allowed(&rights, &act, &yes), ACTS_NEEDS_A_SECOND);
    act.kind = ACTS_NEW_PASSKEY;
    act.whose = ANNA;
    CHECK_EQ_I64(test, acts_yes_allowed(&rights, &act, &yes), ACTS_COUNTS);
}

static void t_an_end_stays_inside_its_range(ctest_t *test) {
    (void)clean();
    act.person = ANNA;
    act.until_us = 5;
    CHECK_EQ_I64(test, acts_end_asked(INT64_MAX, INT64_MAX - 1), INT64_MAX);
    CHECK_EQ_I64(test, acts_end_agreed(INT64_MAX - 1), INT64_MAX);
    CHECK_EQ_I64(test, acts_end_agreed(0), ACTS_USE_MINUTES * minute_us);
    CHECK(test, acts_yes_good(&act, 4) && !acts_yes_good(&act, 5) && !acts_yes_good(&act, INT64_MIN));
    CHECK(test, !acts_over(&act, 4) && acts_over(&act, 5) && !acts_over(&act, INT64_MIN));
    act.person = 0;
    CHECK(test, !acts_yes_good(&act, 1));
}

CTEST_SUITE("acts_rules", {"a_count_past_a_table_is_read_as_the_table", t_a_count_past_a_table_is_read_as_the_table},
            {"each_no_has_its_reason", t_each_no_has_its_reason},
            {"an_end_stays_inside_its_range", t_an_end_stays_inside_its_range})
