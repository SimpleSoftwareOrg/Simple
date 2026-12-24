#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/passkeys/catalog/passkeys_catalog.h"
#include "lib/rt/evcat/evcat.h"

enum { LARGEST = 1199 };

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

static const passkeys_added least_added = {.key = 1, .person = 1, .id_bytes = 16, .how = 1, .name_held = 1};
static const passkeys_used least_used = {.key = 1, .person = 1, .purpose = 1};
static const passkeys_refused least_refused = {.times = 1, .reason = 1, .purpose = 1};
static const passkeys_removed least_removed = {.key = 1, .person = 1, .by_person = 1, .why = 1};
static const passkeys_session_opened least_session_opened = {.until_us = 1, .session = 1, .person = 1, .key = 1, .kind = 1};
static const passkeys_session_kept least_session_kept = {.until_us = 1, .session = 1};
static const passkeys_session_ended least_session_ended = {.session = 1, .how = 1};

static const passkeys_added most_added = {.act = INT64_MAX, .key = UINT32_MAX, .person = UINT32_MAX, .counter = UINT32_MAX,
    .id_bytes = 1023, .name_bytes = 80, .how = 4, .flags = 255, .name_held = 2, .seal_key = UINT32_MAX};
static const passkeys_used most_used = {.act = INT64_MAX, .key = UINT32_MAX, .person = UINT32_MAX, .counter = UINT32_MAX,
    .purpose = 2, .flags = 255};
static const passkeys_refused most_refused = {.key = UINT32_MAX, .times = UINT32_MAX, .reason = 13, .purpose = 2};
static const passkeys_removed most_removed = {.key = UINT32_MAX, .person = UINT32_MAX, .by_person = UINT32_MAX, .why = 3};
static const passkeys_session_opened most_session_opened = {.until_us = INT64_MAX, .session = UINT32_MAX,
    .person = UINT32_MAX, .key = UINT32_MAX, .kind = 2};
static const passkeys_session_kept most_session_kept = {.until_us = INT64_MAX, .session = UINT32_MAX};
static const passkeys_session_ended most_session_ended = {.session = UINT32_MAX, .how = 6};

static const good_case good_cases[] = {
    {&passkeys_added_entry, &least_added, 96, 16},
    {&passkeys_added_entry, &most_added, 96, 1103},
    {&passkeys_used_entry, &least_used, 24, 0},
    {&passkeys_used_entry, &most_used, 24, 0},
    {&passkeys_refused_entry, &least_refused, 16, 0},
    {&passkeys_refused_entry, &most_refused, 16, 0},
    {&passkeys_removed_entry, &least_removed, 16, 0},
    {&passkeys_removed_entry, &most_removed, 16, 0},
    {&passkeys_session_opened_entry, &least_session_opened, 56, 0},
    {&passkeys_session_opened_entry, &most_session_opened, 56, 0},
    {&passkeys_session_kept_entry, &least_session_kept, 16, 0},
    {&passkeys_session_kept_entry, &most_session_kept, 16, 0},
    {&passkeys_session_ended_entry, &least_session_ended, 8, 0},
    {&passkeys_session_ended_entry, &most_session_ended, 8, 0},
};

static const bad_case bad_cases[] = {
    {&passkeys_added_entry, offsetof(passkeys_added, act), 8, (uint64_t)INT64_MAX + 1u},
    {&passkeys_added_entry, offsetof(passkeys_added, key), 4, 0},
    {&passkeys_added_entry, offsetof(passkeys_added, person), 4, 0},
    {&passkeys_added_entry, offsetof(passkeys_added, id_bytes), 2, 15},
    {&passkeys_added_entry, offsetof(passkeys_added, id_bytes), 2, 1024},
    {&passkeys_added_entry, offsetof(passkeys_added, name_bytes), 2, 81},
    {&passkeys_added_entry, offsetof(passkeys_added, how), 1, 0},
    {&passkeys_added_entry, offsetof(passkeys_added, how), 1, 5},
    {&passkeys_added_entry, offsetof(passkeys_added, name_held), 1, 0},
    {&passkeys_added_entry, offsetof(passkeys_added, name_held), 1, 3},
    {&passkeys_used_entry, offsetof(passkeys_used, act), 8, (uint64_t)INT64_MAX + 1u},
    {&passkeys_used_entry, offsetof(passkeys_used, key), 4, 0},
    {&passkeys_used_entry, offsetof(passkeys_used, person), 4, 0},
    {&passkeys_used_entry, offsetof(passkeys_used, purpose), 1, 0},
    {&passkeys_used_entry, offsetof(passkeys_used, purpose), 1, 3},
    {&passkeys_refused_entry, offsetof(passkeys_refused, times), 4, 0},
    {&passkeys_refused_entry, offsetof(passkeys_refused, reason), 1, 0},
    {&passkeys_refused_entry, offsetof(passkeys_refused, reason), 1, 14},
    {&passkeys_refused_entry, offsetof(passkeys_refused, purpose), 1, 0},
    {&passkeys_refused_entry, offsetof(passkeys_refused, purpose), 1, 3},
    {&passkeys_removed_entry, offsetof(passkeys_removed, key), 4, 0},
    {&passkeys_removed_entry, offsetof(passkeys_removed, person), 4, 0},
    {&passkeys_removed_entry, offsetof(passkeys_removed, by_person), 4, 0},
    {&passkeys_removed_entry, offsetof(passkeys_removed, why), 1, 0},
    {&passkeys_removed_entry, offsetof(passkeys_removed, why), 1, 4},
    {&passkeys_session_opened_entry, offsetof(passkeys_session_opened, until_us), 8, 0},
    {&passkeys_session_opened_entry, offsetof(passkeys_session_opened, session), 4, 0},
    {&passkeys_session_opened_entry, offsetof(passkeys_session_opened, person), 4, 0},
    {&passkeys_session_opened_entry, offsetof(passkeys_session_opened, key), 4, 0},
    {&passkeys_session_opened_entry, offsetof(passkeys_session_opened, kind), 1, 0},
    {&passkeys_session_opened_entry, offsetof(passkeys_session_opened, kind), 1, 3},
    {&passkeys_session_kept_entry, offsetof(passkeys_session_kept, until_us), 8, 0},
    {&passkeys_session_kept_entry, offsetof(passkeys_session_kept, session), 4, 0},
    {&passkeys_session_ended_entry, offsetof(passkeys_session_ended, session), 4, 0},
    {&passkeys_session_ended_entry, offsetof(passkeys_session_ended, how), 1, 0},
    {&passkeys_session_ended_entry, offsetof(passkeys_session_ended, how), 1, 7},
};

static const spare_case spare_cases[] = {
    {&passkeys_added_entry, 91, 1},
    {&passkeys_used_entry, 22, 2},
    {&passkeys_refused_entry, 10, 6},
    {&passkeys_removed_entry, 13, 3},
    {&passkeys_session_opened_entry, 21, 3},
    {&passkeys_session_kept_entry, 12, 4},
    {&passkeys_session_ended_entry, 5, 3},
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

static void t_added_refuses_wrong_lengths_spare_bytes_and_numbers(ctest_t *test) {
    expect_event(test, &passkeys_added_entry, 1, 10);
}

static void t_used_refuses_wrong_lengths_spare_bytes_and_numbers(ctest_t *test) {
    expect_event(test, &passkeys_used_entry, 2, 5);
}

static void t_refused_refuses_wrong_lengths_spare_bytes_and_numbers(ctest_t *test) {
    expect_event(test, &passkeys_refused_entry, 6, 5);
}

static void t_removed_refuses_wrong_lengths_spare_bytes_and_numbers(ctest_t *test) {
    expect_event(test, &passkeys_removed_entry, 3, 5);
}

static void t_session_opened_refuses_wrong_lengths_spare_bytes_and_numbers(ctest_t *test) {
    expect_event(test, &passkeys_session_opened_entry, 3, 6);
}

static void t_session_kept_refuses_wrong_lengths_spare_bytes_and_numbers(ctest_t *test) {
    expect_event(test, &passkeys_session_kept_entry, 4, 2);
}

static void t_session_ended_refuses_wrong_lengths_spare_bytes_and_numbers(ctest_t *test) {
    expect_event(test, &passkeys_session_ended_entry, 3, 3);
}

static void t_the_largest_passkey_stays_below_the_event_limit(ctest_t *test) {
    CHECK_EQ_U64(test, evcat_payload_max(&passkeys_added_entry), 96 + 1023 + 40 + 40);
    CHECK(test, evcat_payload_max(&passkeys_added_entry) < EV_MAX_PAYLOAD_BYTES);
}

static void t_codes_keep_their_numbers(ctest_t *test) {
    CHECK_EQ_U64(test, PASSKEYS_PLAIN, 1);
    CHECK_EQ_U64(test, PASSKEYS_SEALED, 2);
    CHECK_EQ_U64(test, PASSKEYS_BY_CODE, 1);
    CHECK_EQ_U64(test, PASSKEYS_BY_INVITE, 2);
    CHECK_EQ_U64(test, PASSKEYS_BY_TOUCH, 3);
    CHECK_EQ_U64(test, PASSKEYS_BY_RESCUE, 4);
    CHECK_EQ_U64(test, PASSKEYS_FOR_SIGN_IN, 1);
    CHECK_EQ_U64(test, PASSKEYS_FOR_ACT, 2);
    CHECK_EQ_U64(test, PASSKEYS_REMOVED_BY_HAND, 1);
    CHECK_EQ_U64(test, PASSKEYS_REMOVED_BY_RESCUE, 2);
    CHECK_EQ_U64(test, PASSKEYS_REMOVED_WITH_PERSON, 3);
    CHECK_EQ_U64(test, PASSKEYS_BROWSER, 1);
    CHECK_EQ_U64(test, PASSKEYS_WINDOW, 2);
    CHECK_EQ_U64(test, PASSKEYS_SIGNED_OUT, 1);
    CHECK_EQ_U64(test, PASSKEYS_LATE, 2);
    CHECK_EQ_U64(test, PASSKEYS_ENDED_FROM_OTHER, 3);
    CHECK_EQ_U64(test, PASSKEYS_PUSHED_OUT, 4);
    CHECK_EQ_U64(test, PASSKEYS_KEY_GONE, 5);
    CHECK_EQ_U64(test, PASSKEYS_PERSON_GONE, 6);
}

static void t_reasons_keep_their_numbers(ctest_t *test) {
    CHECK_EQ_U64(test, PASSKEYS_BAD_DATA, 1);
    CHECK_EQ_U64(test, PASSKEYS_BAD_KEY, 2);
    CHECK_EQ_U64(test, PASSKEYS_BAD_PERSON, 3);
    CHECK_EQ_U64(test, PASSKEYS_BAD_TYPE, 4);
    CHECK_EQ_U64(test, PASSKEYS_BAD_CHALLENGE, 5);
    CHECK_EQ_U64(test, PASSKEYS_BAD_ORIGIN, 6);
    CHECK_EQ_U64(test, PASSKEYS_BAD_FRAME, 7);
    CHECK_EQ_U64(test, PASSKEYS_BAD_ADDRESS, 8);
    CHECK_EQ_U64(test, PASSKEYS_NOT_PRESENT, 9);
    CHECK_EQ_U64(test, PASSKEYS_NOT_VERIFIED, 10);
    CHECK_EQ_U64(test, PASSKEYS_BAD_BACKUP, 11);
    CHECK_EQ_U64(test, PASSKEYS_BAD_SIGNATURE, 12);
    CHECK_EQ_U64(test, PASSKEYS_BAD_COUNTER, 13);
}

CTEST_SUITE("passkeys_payload",
            {"added_refuses_wrong_lengths_spare_bytes_and_numbers", t_added_refuses_wrong_lengths_spare_bytes_and_numbers},
            {"used_refuses_wrong_lengths_spare_bytes_and_numbers", t_used_refuses_wrong_lengths_spare_bytes_and_numbers},
            {"refused_refuses_wrong_lengths_spare_bytes_and_numbers", t_refused_refuses_wrong_lengths_spare_bytes_and_numbers},
            {"removed_refuses_wrong_lengths_spare_bytes_and_numbers", t_removed_refuses_wrong_lengths_spare_bytes_and_numbers},
            {"session_opened_refuses_wrong_lengths_spare_bytes_and_numbers", t_session_opened_refuses_wrong_lengths_spare_bytes_and_numbers},
            {"session_kept_refuses_wrong_lengths_spare_bytes_and_numbers", t_session_kept_refuses_wrong_lengths_spare_bytes_and_numbers},
            {"session_ended_refuses_wrong_lengths_spare_bytes_and_numbers", t_session_ended_refuses_wrong_lengths_spare_bytes_and_numbers},
            {"the_largest_passkey_stays_below_the_event_limit", t_the_largest_passkey_stays_below_the_event_limit},
            {"codes_keep_their_numbers", t_codes_keep_their_numbers},
            {"reasons_keep_their_numbers", t_reasons_keep_their_numbers})
