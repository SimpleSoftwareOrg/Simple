#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/acts/catalog/acts_catalog.h"
#include "lib/mod/members/catalog/members_rules.h"

enum { ANNA = 1, BEN = 2, CARL = 3, KEY = 3, NEXT_KEY = 4 };

static const int64_t noon_us = 1798106400000000;
static const int64_t week_us = 604800000000;
static people_members members;
static people_teams teams;
static people_invites invites;
static people_owners owners;
static passkeys_keys keys;
static const people_lists lists = {&members, &teams, &invites, &owners};

static void put_digest(uint8_t digest[PEOPLE_DIGEST_BYTES], uint8_t address) {
    memset(digest, address, PEOPLE_DIGEST_BYTES);
}

static void three_people(void) {
    memset(&members, 0, sizeof members);
    memset(&teams, 0, sizeof teams);
    memset(&invites, 0, sizeof invites);
    memset(&owners, 0, sizeof owners);
    memset(&keys, 0, sizeof keys);
    members.count = members.last = CARL;
    for (uint8_t person = ANNA; person <= CARL; person++) {
        members.rows[person - 1] = (people_person){.person = person, .digest_key = KEY, .owner = person == ANNA};
        put_digest(members.rows[person - 1].address_digest, person);
    }
    owners.count = 2;
    owners.digest_key = KEY;
    put_digest(owners.rows[0].address_digest, ANNA);
    put_digest(owners.rows[1].address_digest, BEN);
}

static void t_an_address_is_the_same_only_with_its_number(ctest_t *test) {
    uint8_t one[PEOPLE_DIGEST_BYTES];
    uint8_t other[PEOPLE_DIGEST_BYTES];
    put_digest(one, 5);
    put_digest(other, 5);
    CHECK(test, people_address_same((people_address){one, KEY}, (people_address){other, KEY}));
    CHECK(test, !people_address_same((people_address){one, KEY}, (people_address){other, NEXT_KEY}));
    CHECK(test, !people_address_same((people_address){one, 0}, (people_address){other, 0}));
    other[PEOPLE_DIGEST_BYTES - 1] = 6;
    CHECK(test, !people_address_same((people_address){one, KEY}, (people_address){other, KEY}));
    memset(one, 0, sizeof one);
    CHECK(test, !people_address_same((people_address){one, KEY}, (people_address){one, KEY}));
}

static void t_who_may_become_an_owner(ctest_t *test) {
    three_people();
    CHECK_EQ_U64(test, people_may_own(&lists, BEN, PEOPLE_BY_TOUCH), PEOPLE_ALLOWED);
    CHECK_EQ_U64(test, people_may_own(&lists, BEN, PEOPLE_BY_CODE), PEOPLE_SOMEBODY_IS_OWNER);
    CHECK_EQ_U64(test, people_may_own(&lists, CARL, PEOPLE_BY_TOUCH), PEOPLE_NOT_ON_THE_LIST);
    CHECK_EQ_U64(test, people_may_own(&lists, ANNA, PEOPLE_BY_TOUCH), PEOPLE_OWNER_ALREADY);
    CHECK_EQ_U64(test, people_may_own(&lists, CARL + 1, PEOPLE_BY_TOUCH), PEOPLE_NOT_HERE);
    members.rows[0].owner = 0;
    CHECK_EQ_U64(test, people_may_own(&lists, BEN, PEOPLE_BY_CODE), PEOPLE_ALLOWED);
    owners.digest_key = NEXT_KEY;
    CHECK_EQ_U64(test, people_may_own(&lists, BEN, PEOPLE_BY_CODE), PEOPLE_NOT_ON_THE_LIST);
}

static void t_the_last_owner_who_can_sign_in_stays(ctest_t *test) {
    three_people();
    CHECK_EQ_U64(test, people_may_remove(&members, &keys, CARL), PEOPLE_ALLOWED);
    CHECK_EQ_U64(test, people_may_remove(&members, &keys, CARL + 1), PEOPLE_NOT_HERE);
    CHECK_EQ_U64(test, people_may_remove(&members, &keys, ANNA), PEOPLE_LAST_OWNER);
    members.rows[1].owner = 1;
    keys.count = 2;
    keys.rows[0].person = ANNA;
    keys.rows[1].person = CARL;
    CHECK_EQ_U64(test, people_may_remove(&members, &keys, ANNA), PEOPLE_LAST_OWNER);
    CHECK_EQ_U64(test, people_may_remove(&members, &keys, BEN), PEOPLE_ALLOWED);
    keys.rows[1].person = BEN;
    CHECK_EQ_U64(test, people_may_remove(&members, &keys, ANNA), PEOPLE_ALLOWED);
}

static void t_teams_have_room_for_1024_rows(ctest_t *test) {
    three_people();
    CHECK_EQ_U64(test, people_may_join(&lists, BEN, 0), PEOPLE_NO_PROJECT);
    CHECK_EQ_U64(test, people_may_join(&lists, CARL + 1, 7), PEOPLE_NOT_HERE);
    CHECK_EQ_U64(test, people_may_join(&lists, ANNA, 7), PEOPLE_IN_TEAM_ALREADY);
    CHECK_EQ_U64(test, people_may_join(&lists, BEN, 7), PEOPLE_ALLOWED);
    teams.count = PEOPLE_TEAM_ROWS_MOST;
    CHECK_EQ_U64(test, people_may_join(&lists, BEN, 7), PEOPLE_TEAMS_FULL);
    teams.rows[0] = (people_team_row){.person = BEN, .project = 7};
    CHECK(test, people_in_team(&lists, BEN, 7) && !people_in_team(&lists, BEN, 8));
    CHECK(test, people_asker_in_team(&lists, (people_asker){BEN, ACTS_ASKER_PERSON}, 7));
    CHECK(test, !people_asker_in_team(&lists, (people_asker){BEN, ACTS_ASKER_AGENT}, 7));
}

static void t_who_may_invite_whom(ctest_t *test) {
    people_invite_made event = {.until_us = INT64_MAX, .invite = 1, .by_person = ANNA, .digest_key = KEY};
    three_people();
    put_digest(event.address_digest, 9);
    CHECK_EQ_U64(test, people_may_invite(&lists, &event, noon_us), PEOPLE_ALLOWED);
    CHECK_EQ_U64(test, people_may_invite(&lists, &event, INT64_MIN), PEOPLE_INVITATION_OVER);
    event.by_person = BEN;
    CHECK_EQ_U64(test, people_may_invite(&lists, &event, noon_us), PEOPLE_NOT_AN_OWNER);
    event.by_person = ANNA;
    put_digest(event.address_digest, CARL);
    CHECK_EQ_U64(test, people_may_invite(&lists, &event, noon_us), PEOPLE_HERE_ALREADY);
}

static void t_only_an_owner_changes_an_invitation(ctest_t *test) {
    people_invite_sealed event = {.invite = 1, .by_person = ANNA, .digest_key = KEY, .why = PEOPLE_NEW_TEXT};
    three_people();
    put_digest(event.address_digest, 9);
    CHECK_EQ_U64(test, people_may_seal_invite(&lists, &event), PEOPLE_NO_INVITATION);
    invites.count = invites.last = 1;
    invites.rows[0] = (people_invite){.invite = 1, .by_person = ANNA, .digest_key = KEY};
    put_digest(invites.rows[0].address_digest, 8);
    CHECK_EQ_U64(test, people_may_seal_invite(&lists, &event), PEOPLE_ALLOWED);
    event.by_person = BEN;
    CHECK_EQ_U64(test, people_may_seal_invite(&lists, &event), PEOPLE_NOT_AN_OWNER);
    event.by_person = CARL + 1;
    CHECK_EQ_U64(test, people_may_seal_invite(&lists, &event), PEOPLE_NOT_AN_OWNER);
    event.by_person = 0;
    CHECK_EQ_U64(test, people_may_seal_invite(&lists, &event), PEOPLE_NOBODY_CHANGED_IT);
    event.why = PEOPLE_NEW_DIGEST_KEY;
    event.digest_key = NEXT_KEY;
    CHECK_EQ_U64(test, people_may_seal_invite(&lists, &event), PEOPLE_ALLOWED);
}

static void t_an_invitation_never_lasts_longer_than_seven_days(ctest_t *test) {
    CHECK_EQ_I64(test, people_invite_end(INT64_MAX, noon_us), noon_us + week_us);
    CHECK_EQ_I64(test, people_invite_end(noon_us + 5, noon_us), noon_us + 5);
    CHECK_EQ_I64(test, people_invite_end(INT64_MAX, INT64_MAX - 1), INT64_MAX);
}

static void t_a_count_that_is_too_high_reads_no_further(ctest_t *test) {
    three_people();
    members.count = teams.count = invites.count = UINT32_MAX;
    owners.count = UINT8_MAX;
    CHECK_EQ_U64(test, people_held(&members), PEOPLE_MOST);
    CHECK_EQ_U64(test, people_team_rows_held(&teams), PEOPLE_TEAM_ROWS_MOST);
    CHECK_EQ_U64(test, people_invites_held(&invites), PEOPLE_INVITES_MOST);
    CHECK(test, !people_on_the_list(&owners, (people_address){members.rows[2].address_digest, KEY}));
}

CTEST_SUITE("members_rules", {"an_address_is_the_same_only_with_its_number", t_an_address_is_the_same_only_with_its_number},
            {"who_may_become_an_owner", t_who_may_become_an_owner},
            {"the_last_owner_who_can_sign_in_stays", t_the_last_owner_who_can_sign_in_stays},
            {"teams_have_room_for_1024_rows", t_teams_have_room_for_1024_rows},
            {"who_may_invite_whom", t_who_may_invite_whom},
            {"only_an_owner_changes_an_invitation", t_only_an_owner_changes_an_invitation},
            {"an_invitation_never_lasts_longer_than_seven_days", t_an_invitation_never_lasts_longer_than_seven_days},
            {"a_count_that_is_too_high_reads_no_further", t_a_count_that_is_too_high_reads_no_further})
