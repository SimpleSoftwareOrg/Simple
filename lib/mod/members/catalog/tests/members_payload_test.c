#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/members/catalog/members_catalog.h"
#include "lib/rt/evcat/evcat.h"

enum { LARGEST = 520 };

typedef struct good_case {
    const ev_entry *entry;
    const void *fixed;
    uint32_t fixed_bytes;
    uint32_t tail_bytes;
} good_case;

typedef struct bad_case {
    const ev_entry *entry;
    size_t place;
    size_t width;
    uint64_t value;
} bad_case;

typedef struct spare_case {
    const ev_entry *entry;
    size_t first;
    size_t count;
} spare_case;

static unsigned char payload[LARGEST + 1];

static const people_owners_set least_owners_set = {.count = 0};
static const people_owner_accepted least_owner_accepted = {.person = 1, .how = 1};
static const people_person_added least_person_added = {.person = 1, .address_bytes = 1};
static const people_person_removed least_person_removed = {.person = 1, .by_person = 1, .why = 1};
static const people_team_joined least_team_joined = {.act = 1, .person = 1, .project = 1};
static const people_team_left least_team_left = {.person = 1, .project = 1, .by_person = 1, .why = 1};
static const people_invite_made least_invite_made = {.until_us = 1, .invite = 1, .by_person = 1, .address_bytes = 1};
static const people_invite_ended least_invite_ended = {.invite = 1, .how = 1};

static const people_owners_set most_owners_set = {.count = 8, .bytes = 512};
static const people_owner_accepted most_owner_accepted = {.act = INT64_MAX, .person = UINT32_MAX, .how = 2};
static const people_person_added most_person_added = {.act = INT64_MAX, .person = UINT32_MAX, .by_person = UINT32_MAX,
    .invite = UINT32_MAX, .address_bytes = 64, .name_bytes = 64};
static const people_person_removed most_person_removed = {.person = UINT32_MAX, .by_person = UINT32_MAX, .why = 2};
static const people_team_joined most_team_joined = {.act = INT64_MAX, .person = UINT32_MAX, .project = UINT32_MAX};
static const people_team_left most_team_left = {.person = UINT32_MAX, .project = UINT32_MAX, .by_person = UINT32_MAX, .why = 3};
static const people_invite_made most_invite_made = {.until_us = INT64_MAX, .invite = UINT32_MAX, .by_person = UINT32_MAX,
    .address_bytes = 64, .name_bytes = 64};
static const people_invite_ended most_invite_ended = {.invite = UINT32_MAX, .how = 3};

static const good_case good_cases[] = {
    {&people_owners_set_entry, &least_owners_set, 8, 0},
    {&people_owners_set_entry, &most_owners_set, 8, 512},
    {&people_owner_accepted_entry, &least_owner_accepted, 16, 0},
    {&people_owner_accepted_entry, &most_owner_accepted, 16, 0},
    {&people_person_added_entry, &least_person_added, 24, 1},
    {&people_person_added_entry, &most_person_added, 24, 128},
    {&people_person_removed_entry, &least_person_removed, 16, 0},
    {&people_person_removed_entry, &most_person_removed, 16, 0},
    {&people_team_joined_entry, &least_team_joined, 16, 0},
    {&people_team_joined_entry, &most_team_joined, 16, 0},
    {&people_team_left_entry, &least_team_left, 16, 0},
    {&people_team_left_entry, &most_team_left, 16, 0},
    {&people_invite_made_entry, &least_invite_made, 56, 1},
    {&people_invite_made_entry, &most_invite_made, 56, 128},
    {&people_invite_ended_entry, &least_invite_ended, 8, 0},
    {&people_invite_ended_entry, &most_invite_ended, 8, 0},
};

static const bad_case bad_cases[] = {
    {&people_owners_set_entry, offsetof(people_owners_set, count), 1, 9},
    {&people_owners_set_entry, offsetof(people_owners_set, bytes), 4, 513},
    {&people_owner_accepted_entry, offsetof(people_owner_accepted, act), 8, (uint64_t)INT64_MAX + 1u},
    {&people_owner_accepted_entry, offsetof(people_owner_accepted, person), 4, 0},
    {&people_owner_accepted_entry, offsetof(people_owner_accepted, how), 1, 0},
    {&people_owner_accepted_entry, offsetof(people_owner_accepted, how), 1, 3},
    {&people_person_added_entry, offsetof(people_person_added, act), 8, (uint64_t)INT64_MAX + 1u},
    {&people_person_added_entry, offsetof(people_person_added, person), 4, 0},
    {&people_person_added_entry, offsetof(people_person_added, address_bytes), 2, 0},
    {&people_person_added_entry, offsetof(people_person_added, address_bytes), 2, 65},
    {&people_person_added_entry, offsetof(people_person_added, name_bytes), 2, 65},
    {&people_person_removed_entry, offsetof(people_person_removed, person), 4, 0},
    {&people_person_removed_entry, offsetof(people_person_removed, by_person), 4, 0},
    {&people_person_removed_entry, offsetof(people_person_removed, why), 1, 0},
    {&people_person_removed_entry, offsetof(people_person_removed, why), 1, 3},
    {&people_team_joined_entry, offsetof(people_team_joined, act), 8, 0},
    {&people_team_joined_entry, offsetof(people_team_joined, act), 8, (uint64_t)INT64_MAX + 1u},
    {&people_team_joined_entry, offsetof(people_team_joined, person), 4, 0},
    {&people_team_joined_entry, offsetof(people_team_joined, project), 4, 0},
    {&people_team_left_entry, offsetof(people_team_left, person), 4, 0},
    {&people_team_left_entry, offsetof(people_team_left, project), 4, 0},
    {&people_team_left_entry, offsetof(people_team_left, by_person), 4, 0},
    {&people_team_left_entry, offsetof(people_team_left, why), 1, 0},
    {&people_team_left_entry, offsetof(people_team_left, why), 1, 4},
    {&people_invite_made_entry, offsetof(people_invite_made, until_us), 8, 0},
    {&people_invite_made_entry, offsetof(people_invite_made, invite), 4, 0},
    {&people_invite_made_entry, offsetof(people_invite_made, by_person), 4, 0},
    {&people_invite_made_entry, offsetof(people_invite_made, address_bytes), 2, 0},
    {&people_invite_made_entry, offsetof(people_invite_made, address_bytes), 2, 65},
    {&people_invite_made_entry, offsetof(people_invite_made, name_bytes), 2, 65},
    {&people_invite_ended_entry, offsetof(people_invite_ended, invite), 4, 0},
    {&people_invite_ended_entry, offsetof(people_invite_ended, how), 1, 0},
    {&people_invite_ended_entry, offsetof(people_invite_ended, how), 1, 4},
};

static const spare_case spare_cases[] = {
    {&people_owners_set_entry, 1, 3},
    {&people_owner_accepted_entry, 13, 3},
    {&people_person_removed_entry, 9, 7},
    {&people_team_left_entry, 13, 3},
    {&people_invite_made_entry, 52, 4},
    {&people_invite_ended_entry, 5, 3},
};

static uint32_t put(const good_case *good) {
    memset(payload, 0, sizeof payload);
    memcpy(payload, good->fixed, good->fixed_bytes);
    memset(payload + good->fixed_bytes, 'x', good->tail_bytes);
    return good->fixed_bytes + good->tail_bytes;
}

static evcat_validity verdict(const ev_entry *entry, uint32_t length) {
    evcat_validity layout = evcat_layout(entry, payload, length);
    if (layout != EVCAT_VALID) return layout;
    return evcat_values(entry, payload, length);
}

static void expect_only_its_length(ctest_t *test, const good_case *good) {
    uint32_t length = put(good);
    CHECK_EQ_U64(test, good->entry->fixed_bytes, good->fixed_bytes);
    CHECK_EQ_I64(test, verdict(good->entry, length), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_layout(good->entry, payload, good->fixed_bytes - 1), EVCAT_SHORT);
    CHECK(test, evcat_layout(good->entry, payload, length - 1) != EVCAT_VALID);
    CHECK(test, evcat_layout(good->entry, payload, length + 1) != EVCAT_VALID);
}

static size_t expect_spare_is_zero(ctest_t *test, const good_case *good) {
    uint32_t length = put(good);
    size_t seen = 0;
    for (size_t index = 0; index < sizeof spare_cases / sizeof spare_cases[0]; index++) {
        const spare_case *spare = &spare_cases[index];
        for (size_t byte = spare->first; spare->entry == good->entry && byte < spare->first + spare->count; byte++) {
            payload[byte] = 1;
            CHECK_EQ_I64(test, evcat_layout(good->entry, payload, length), EVCAT_NOT_ZERO);
            payload[byte] = 0;
            seen++;
        }
    }
    return seen;
}

static size_t expect_numbers_are_known(ctest_t *test, const good_case *good) {
    size_t seen = 0;
    for (size_t index = 0; index < sizeof bad_cases / sizeof bad_cases[0]; index++) {
        const bad_case *bad = &bad_cases[index];
        if (bad->entry != good->entry) continue;
        uint32_t length = put(good);
        memcpy(payload + bad->place, &bad->value, bad->width);
        CHECK_EQ_I64(test, evcat_values(good->entry, payload, length), EVCAT_OUT_OF_RANGE);
        seen++;
    }
    return seen;
}

static void expect_event(ctest_t *test, const ev_entry *entry, size_t spare_bytes, size_t numbers) {
    size_t seen = 0;
    for (size_t index = 0; index < sizeof good_cases / sizeof good_cases[0]; index++) {
        const good_case *good = &good_cases[index];
        if (good->entry != entry) continue;
        expect_only_its_length(test, good);
        CHECK_EQ_U64(test, expect_spare_is_zero(test, good), spare_bytes);
        CHECK_EQ_U64(test, expect_numbers_are_known(test, good), numbers);
        seen++;
    }
    CHECK_EQ_U64(test, seen, 2);
}

static void t_owners_set_refuses_wrong_lengths_spare_bytes_and_numbers(ctest_t *test) {
    expect_event(test, &people_owners_set_entry, 3, 2);
}

static void t_owner_accepted_refuses_wrong_lengths_spare_bytes_and_numbers(ctest_t *test) {
    expect_event(test, &people_owner_accepted_entry, 3, 4);
}

static void t_person_added_refuses_wrong_lengths_and_numbers(ctest_t *test) {
    expect_event(test, &people_person_added_entry, 0, 5);
}

static void t_person_removed_refuses_wrong_lengths_spare_bytes_and_numbers(ctest_t *test) {
    expect_event(test, &people_person_removed_entry, 7, 4);
}

static void t_team_joined_refuses_wrong_lengths_and_numbers(ctest_t *test) {
    expect_event(test, &people_team_joined_entry, 0, 4);
}

static void t_team_left_refuses_wrong_lengths_spare_bytes_and_numbers(ctest_t *test) {
    expect_event(test, &people_team_left_entry, 3, 5);
}

static void t_invite_made_refuses_wrong_lengths_spare_bytes_and_numbers(ctest_t *test) {
    expect_event(test, &people_invite_made_entry, 4, 6);
}

static void t_invite_ended_refuses_wrong_lengths_spare_bytes_and_numbers(ctest_t *test) {
    expect_event(test, &people_invite_ended_entry, 3, 3);
}

static void t_the_list_of_owners_is_as_long_as_its_count(ctest_t *test) {
    const people_owners_set owners = {.count = 2, .bytes = 128};
    const good_case good = {&people_owners_set_entry, &owners, 8, 128};
    CHECK_EQ_I64(test, verdict(good.entry, put(&good)), EVCAT_VALID);
    CHECK_EQ_I64(test, verdict(good.entry, 8 + 64), EVCAT_TAIL_MISMATCH);
    CHECK_EQ_I64(test, verdict(good.entry, 8 + 192), EVCAT_TAIL_MISMATCH);
}

static void t_codes_keep_their_numbers(ctest_t *test) {
    CHECK_EQ_U64(test, PEOPLE_BY_CODE, 1);
    CHECK_EQ_U64(test, PEOPLE_BY_TOUCH, 2);
    CHECK_EQ_U64(test, PEOPLE_TAKEN_OUT, 1);
    CHECK_EQ_U64(test, PEOPLE_LEFT, 2);
    CHECK_EQ_U64(test, PEOPLE_TEAM_TAKEN_OUT, 1);
    CHECK_EQ_U64(test, PEOPLE_TEAM_WENT, 2);
    CHECK_EQ_U64(test, PEOPLE_TEAM_REMOVED, 3);
    CHECK_EQ_U64(test, PEOPLE_INVITE_USED, 1);
    CHECK_EQ_U64(test, PEOPLE_INVITE_WITHDRAWN, 2);
    CHECK_EQ_U64(test, PEOPLE_INVITE_LATE, 3);
}

CTEST_SUITE("members_payload",
            {"owners_set_refuses_wrong_lengths_spare_bytes_and_numbers", t_owners_set_refuses_wrong_lengths_spare_bytes_and_numbers},
            {"owner_accepted_refuses_wrong_lengths_spare_bytes_and_numbers", t_owner_accepted_refuses_wrong_lengths_spare_bytes_and_numbers},
            {"person_added_refuses_wrong_lengths_and_numbers", t_person_added_refuses_wrong_lengths_and_numbers},
            {"person_removed_refuses_wrong_lengths_spare_bytes_and_numbers", t_person_removed_refuses_wrong_lengths_spare_bytes_and_numbers},
            {"team_joined_refuses_wrong_lengths_and_numbers", t_team_joined_refuses_wrong_lengths_and_numbers},
            {"team_left_refuses_wrong_lengths_spare_bytes_and_numbers", t_team_left_refuses_wrong_lengths_spare_bytes_and_numbers},
            {"invite_made_refuses_wrong_lengths_spare_bytes_and_numbers", t_invite_made_refuses_wrong_lengths_spare_bytes_and_numbers},
            {"invite_ended_refuses_wrong_lengths_spare_bytes_and_numbers", t_invite_ended_refuses_wrong_lengths_spare_bytes_and_numbers},
            {"the_list_of_owners_is_as_long_as_its_count", t_the_list_of_owners_is_as_long_as_its_count},
            {"codes_keep_their_numbers", t_codes_keep_their_numbers})
