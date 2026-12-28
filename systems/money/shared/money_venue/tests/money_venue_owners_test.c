#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/money/foreign/money_foreign.h"
#include "systems/money/shared/money_venue/money_venue.h"

enum { RECORD_BYTES = sizeof(people_owners_seeded) + PEOPLE_OWNERS_TAIL_MAX };

static money_venue_venue state;

static const ev_fold *fold_of(uint16_t kind) {
    const ev_selector *selector = &money_venue_module.selectors[0];
    for (uint32_t index = 0; index < selector->fold_count; index++) {
        if (selector->folds[index].kind == kind) return &selector->folds[index];
    }
    return NULL;
}

static void folded(uint16_t kind, const void *payload, uint32_t length, uint64_t source) {
    ev_head head = {.len = length, .kind = kind, .seq = 1, .time_us = 1, .cause = source};
    const ev_fold *fold = fold_of(kind);
    if (fold != NULL) fold->fold(&state, &head, payload);
}

static void person(uint32_t number, const char *email) {
    unsigned char record[256] = {0};
    people_added fact = {.person = number, .name_bytes = 1, .email_bytes = (uint16_t)strlen(email)};
    memcpy(record, &fact, sizeof fact);
    record[sizeof fact] = 'n';
    memcpy(record + sizeof fact + 1u, email, fact.email_bytes);
    folded(MONEY_FOREIGN_PEOPLE_ADDED, record, (uint32_t)(sizeof fact + 1u + fact.email_bytes), 1);
}

static void listed(const char *first, const char *second, uint64_t source, uint32_t cut) {
    unsigned char record[RECORD_BYTES] = {0};
    people_owners_seeded fact = {.count = (uint8_t)(second == NULL ? 1 : 2), .email_1_bytes = (uint8_t)strlen(first),
                                 .email_2_bytes = (uint8_t)(second == NULL ? 0 : strlen(second))};
    size_t used = sizeof fact;
    memcpy(record, &fact, sizeof fact);
    memcpy(record + used, first, fact.email_1_bytes);
    used += fact.email_1_bytes;
    if (second != NULL) memcpy(record + used, second, fact.email_2_bytes);
    used += fact.email_2_bytes;
    folded(MONEY_FOREIGN_PEOPLE_OWNERS_SEEDED, record, (uint32_t)used - cut, source);
}

static void two_people(void) {
    memset(&state, 0, sizeof state);
    person(1, "ana@example.org");
    person(2, "bo@example.org");
}

static bool owners_are(bool first, bool second) {
    return money_venue_person_owner(&state, 1) == first && money_venue_person_owner(&state, 2) == second;
}

static void t_without_a_list_nobody_is_an_owner(ctest_t *test) {
    two_people();
    CHECK(test, owners_are(false, false));
    CHECK(test, !money_venue_person_owner(&state, 0) && !money_venue_person_owner(&state, 3));
}

static void t_an_active_person_on_the_list_is_an_owner(ctest_t *test) {
    people_removed gone = {.person = 2};
    two_people();
    listed("ANA@Example.ORG", "bo@example.org", 5, 0);
    CHECK(test, owners_are(true, true));
    folded(MONEY_FOREIGN_PEOPLE_REMOVED, &gone, sizeof gone, 6);
    CHECK(test, owners_are(true, false));
}

static void t_the_highest_source_wins(ctest_t *test) {
    two_people();
    listed("ana@example.org", NULL, 7, 0);
    listed("bo@example.org", NULL, 6, 0);
    CHECK(test, owners_are(true, false));
    listed("bo@example.org", NULL, 7, 0);
    CHECK(test, owners_are(false, true));
    listed("ana@example.org", NULL, 8, 0);
    CHECK(test, owners_are(true, false));
}

static void t_a_list_that_does_not_hold_changes_nothing(ctest_t *test) {
    two_people();
    listed("ana@example.org", NULL, 7, 0);
    listed("bo@example.org", NULL, 8, 1);
    CHECK(test, owners_are(true, false));
    listed("b", NULL, 9, 0);
    CHECK(test, owners_are(true, false));
    CHECK_EQ_U64(test, state.people.n_rejected, 2);
}

CTEST_SUITE("money_venue_owners",
            {"without_a_list_nobody_is_an_owner", t_without_a_list_nobody_is_an_owner},
            {"an_active_person_on_the_list_is_an_owner", t_an_active_person_on_the_list_is_an_owner},
            {"the_highest_source_wins", t_the_highest_source_wins},
            {"a_list_that_does_not_hold_changes_nothing", t_a_list_that_does_not_hold_changes_nothing})
