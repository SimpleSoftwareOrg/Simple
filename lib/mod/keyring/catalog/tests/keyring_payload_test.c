#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/keybook/keybook.h"
#include "lib/mod/acts/catalog/acts_catalog.h"
#include "lib/mod/keyring/catalog/keyring_catalog.h"
#include "lib/rt/evcat/evcat.h"

enum { LARGEST = 2696 };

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

static const keyring_key_changed least_key_changed = {.key = 1, .action = 1, .form = 1, .name_bytes = 1, .name_held = 1};
static const keyring_key_used least_key_used = {.last_us = 1, .times = 1, .key = 1};
static const keyring_key_stale least_key_stale = {.key = 1, .opener = 1, .why = 1};
static const keyring_opener_asked least_opener_asked = {.public_bytes = 1, .name_bytes = 1, .kind = 1, .asker_class = 1,
    .name_held = 1};
static const keyring_opener_added least_opener_added = {.act = 1, .person = 1, .opener = 1, .kind = 1, .public_bytes = 1,
    .name_bytes = 1, .name_held = 1};
static const keyring_opener_removed least_opener_removed = {.act = 1, .opener = 1, .why = 1};
static const keyring_book_lock_wanted least_book_lock_wanted = {.number = 1, .openers = 1, .why = 1};
static const keyring_book_locked least_book_locked = {.number = 1, .bytes = 1, .openers = 1};
static const keyring_book_not_locked least_book_not_locked = {.number = 1, .reason = 1};
static const keyring_book_copied least_book_copied = {.number = 1};

static const keyring_key_changed most_key_changed = {.act = INT64_MAX, .person = UINT32_MAX, .version = UINT32_MAX,
    .whose = UINT32_MAX, .key = 65535, .action = 6, .form = 2, .name_bytes = 104, .name_held = 2, .seal_key = UINT32_MAX, .seal_version = 255};
static const keyring_key_used most_key_used = {.last_us = INT64_MAX, .times = UINT32_MAX, .version = UINT32_MAX,
    .key = 65535, .place = 65535};
static const keyring_key_stale most_key_stale = {.version = UINT32_MAX, .key = 65535, .opener = 32, .why = 2};
static const keyring_opener_asked most_opener_asked = {.person = UINT32_MAX, .machine = 65535, .replaces = 32,
    .public_bytes = 2560, .name_bytes = 104, .kind = 2, .asker_class = 3, .name_held = 2, .seal_version = 255};
static const keyring_opener_added most_opener_added = {.act = INT64_MAX, .person = UINT32_MAX, .opener = 32,
    .machine = 65535, .kind = 2, .public_bytes = 2560, .name_bytes = 104, .name_held = 2, .seal_version = 255};
static const keyring_opener_removed most_opener_removed = {.act = INT64_MAX, .opener = 32, .why = 3};
static const keyring_book_lock_wanted most_book_lock_wanted = {.number = INT64_MAX, .openers = UINT32_MAX, .why = 3};
static const keyring_book_locked most_book_locked = {.number = INT64_MAX, .bytes = UINT32_MAX, .openers = UINT32_MAX};
static const keyring_book_not_locked most_book_not_locked = {.number = INT64_MAX, .reason = 6};
static const keyring_book_copied most_book_copied = {.number = INT64_MAX, .machine = 65535};

static const good_case good_cases[] = {
    {&keyring_key_changed_entry, &least_key_changed, 40, 1},
    {&keyring_key_changed_entry, &most_key_changed, 40, 104},
    {&keyring_key_used_entry, &least_key_used, 24, 0},
    {&keyring_key_used_entry, &most_key_used, 24, 0},
    {&keyring_key_stale_entry, &least_key_stale, 16, 0},
    {&keyring_key_stale_entry, &most_key_stale, 16, 0},
    {&keyring_opener_asked_entry, &least_opener_asked, 24, 2},
    {&keyring_opener_asked_entry, &most_opener_asked, 24, 2664},
    {&keyring_opener_added_entry, &least_opener_added, 32, 2},
    {&keyring_opener_added_entry, &most_opener_added, 32, 2664},
    {&keyring_opener_removed_entry, &least_opener_removed, 16, 0},
    {&keyring_opener_removed_entry, &most_opener_removed, 16, 0},
    {&keyring_book_lock_wanted_entry, &least_book_lock_wanted, 16, 0},
    {&keyring_book_lock_wanted_entry, &most_book_lock_wanted, 16, 0},
    {&keyring_book_locked_entry, &least_book_locked, 48, 0},
    {&keyring_book_locked_entry, &most_book_locked, 48, 0},
    {&keyring_book_not_locked_entry, &least_book_not_locked, 16, 0},
    {&keyring_book_not_locked_entry, &most_book_not_locked, 16, 0},
    {&keyring_book_copied_entry, &least_book_copied, 48, 0},
    {&keyring_book_copied_entry, &most_book_copied, 48, 0},
};

static const bad_case bad_cases[] = {
    {&keyring_key_changed_entry, offsetof(keyring_key_changed, act), 8, (uint64_t)INT64_MAX + 1u},
    {&keyring_key_changed_entry, offsetof(keyring_key_changed, key), 2, 0},
    {&keyring_key_changed_entry, offsetof(keyring_key_changed, action), 1, 0},
    {&keyring_key_changed_entry, offsetof(keyring_key_changed, action), 1, 7},
    {&keyring_key_changed_entry, offsetof(keyring_key_changed, form), 1, 0},
    {&keyring_key_changed_entry, offsetof(keyring_key_changed, form), 1, 3},
    {&keyring_key_changed_entry, offsetof(keyring_key_changed, name_bytes), 2, 0},
    {&keyring_key_changed_entry, offsetof(keyring_key_changed, name_bytes), 2, 105},
    {&keyring_key_changed_entry, offsetof(keyring_key_changed, name_held), 1, 0},
    {&keyring_key_changed_entry, offsetof(keyring_key_changed, name_held), 1, 3},
    {&keyring_key_used_entry, offsetof(keyring_key_used, last_us), 8, 0},
    {&keyring_key_used_entry, offsetof(keyring_key_used, times), 4, 0},
    {&keyring_key_used_entry, offsetof(keyring_key_used, key), 2, 0},
    {&keyring_key_stale_entry, offsetof(keyring_key_stale, key), 2, 0},
    {&keyring_key_stale_entry, offsetof(keyring_key_stale, opener), 2, 0},
    {&keyring_key_stale_entry, offsetof(keyring_key_stale, opener), 2, 33},
    {&keyring_key_stale_entry, offsetof(keyring_key_stale, why), 1, 0},
    {&keyring_key_stale_entry, offsetof(keyring_key_stale, why), 1, 3},
    {&keyring_opener_asked_entry, offsetof(keyring_opener_asked, replaces), 2, 33},
    {&keyring_opener_asked_entry, offsetof(keyring_opener_asked, public_bytes), 2, 0},
    {&keyring_opener_asked_entry, offsetof(keyring_opener_asked, public_bytes), 2, 2561},
    {&keyring_opener_asked_entry, offsetof(keyring_opener_asked, name_bytes), 2, 0},
    {&keyring_opener_asked_entry, offsetof(keyring_opener_asked, name_bytes), 2, 105},
    {&keyring_opener_asked_entry, offsetof(keyring_opener_asked, name_held), 1, 0},
    {&keyring_opener_asked_entry, offsetof(keyring_opener_asked, name_held), 1, 3},
    {&keyring_opener_asked_entry, offsetof(keyring_opener_asked, seal_key), 4, 1},
    {&keyring_opener_asked_entry, offsetof(keyring_opener_asked, kind), 1, 0},
    {&keyring_opener_asked_entry, offsetof(keyring_opener_asked, kind), 1, 3},
    {&keyring_opener_asked_entry, offsetof(keyring_opener_asked, asker_class), 1, 0},
    {&keyring_opener_asked_entry, offsetof(keyring_opener_asked, asker_class), 1, 4},
    {&keyring_opener_added_entry, offsetof(keyring_opener_added, act), 8, 0},
    {&keyring_opener_added_entry, offsetof(keyring_opener_added, act), 8, (uint64_t)INT64_MAX + 1u},
    {&keyring_opener_added_entry, offsetof(keyring_opener_added, person), 4, 0},
    {&keyring_opener_added_entry, offsetof(keyring_opener_added, opener), 2, 0},
    {&keyring_opener_added_entry, offsetof(keyring_opener_added, opener), 2, 33},
    {&keyring_opener_added_entry, offsetof(keyring_opener_added, kind), 1, 0},
    {&keyring_opener_added_entry, offsetof(keyring_opener_added, kind), 1, 3},
    {&keyring_opener_added_entry, offsetof(keyring_opener_added, public_bytes), 2, 0},
    {&keyring_opener_added_entry, offsetof(keyring_opener_added, public_bytes), 2, 2561},
    {&keyring_opener_added_entry, offsetof(keyring_opener_added, name_bytes), 2, 0},
    {&keyring_opener_added_entry, offsetof(keyring_opener_added, name_bytes), 2, 105},
    {&keyring_opener_added_entry, offsetof(keyring_opener_added, name_held), 1, 0},
    {&keyring_opener_added_entry, offsetof(keyring_opener_added, name_held), 1, 3},
    {&keyring_opener_added_entry, offsetof(keyring_opener_added, seal_key), 4, 1},
    {&keyring_opener_removed_entry, offsetof(keyring_opener_removed, act), 8, 0},
    {&keyring_opener_removed_entry, offsetof(keyring_opener_removed, act), 8, (uint64_t)INT64_MAX + 1u},
    {&keyring_opener_removed_entry, offsetof(keyring_opener_removed, opener), 2, 0},
    {&keyring_opener_removed_entry, offsetof(keyring_opener_removed, opener), 2, 33},
    {&keyring_opener_removed_entry, offsetof(keyring_opener_removed, why), 1, 0},
    {&keyring_opener_removed_entry, offsetof(keyring_opener_removed, why), 1, 4},
    {&keyring_book_lock_wanted_entry, offsetof(keyring_book_lock_wanted, number), 8, 0},
    {&keyring_book_lock_wanted_entry, offsetof(keyring_book_lock_wanted, number), 8, (uint64_t)INT64_MAX + 1u},
    {&keyring_book_lock_wanted_entry, offsetof(keyring_book_lock_wanted, openers), 4, 0},
    {&keyring_book_lock_wanted_entry, offsetof(keyring_book_lock_wanted, why), 1, 0},
    {&keyring_book_lock_wanted_entry, offsetof(keyring_book_lock_wanted, why), 1, 4},
    {&keyring_book_locked_entry, offsetof(keyring_book_locked, number), 8, 0},
    {&keyring_book_locked_entry, offsetof(keyring_book_locked, number), 8, (uint64_t)INT64_MAX + 1u},
    {&keyring_book_locked_entry, offsetof(keyring_book_locked, bytes), 4, 0},
    {&keyring_book_locked_entry, offsetof(keyring_book_locked, openers), 4, 0},
    {&keyring_book_not_locked_entry, offsetof(keyring_book_not_locked, number), 8, 0},
    {&keyring_book_not_locked_entry, offsetof(keyring_book_not_locked, number), 8, (uint64_t)INT64_MAX + 1u},
    {&keyring_book_not_locked_entry, offsetof(keyring_book_not_locked, reason), 1, 0},
    {&keyring_book_not_locked_entry, offsetof(keyring_book_not_locked, reason), 1, 7},
    {&keyring_book_copied_entry, offsetof(keyring_book_copied, number), 8, 0},
    {&keyring_book_copied_entry, offsetof(keyring_book_copied, number), 8, (uint64_t)INT64_MAX + 1u},
};

static const spare_case spare_cases[] = {
    {&keyring_key_used_entry, 20, 4},
    {&keyring_key_stale_entry, 9, 7},
    {&keyring_opener_asked_entry, 20, 4},
    {&keyring_opener_added_entry, 19, 1},
    {&keyring_opener_added_entry, 28, 4},
    {&keyring_opener_removed_entry, 11, 5},
    {&keyring_book_lock_wanted_entry, 13, 3},
    {&keyring_book_not_locked_entry, 9, 7},
    {&keyring_book_copied_entry, 42, 6},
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

static void t_key_changed_refuses_wrong_lengths_and_numbers(ctest_t *test) {
    expect_event(test, &keyring_key_changed_entry, 0, 10);
}

static void t_key_used_refuses_wrong_lengths_spare_bytes_and_numbers(ctest_t *test) {
    expect_event(test, &keyring_key_used_entry, 4, 3);
}

static void t_key_stale_refuses_wrong_lengths_spare_bytes_and_numbers(ctest_t *test) {
    expect_event(test, &keyring_key_stale_entry, 7, 5);
}

static void t_opener_asked_refuses_wrong_lengths_spare_bytes_and_numbers(ctest_t *test) {
    expect_event(test, &keyring_opener_asked_entry, 4, 12);
}

static void t_opener_added_refuses_wrong_lengths_spare_bytes_and_numbers(ctest_t *test) {
    expect_event(test, &keyring_opener_added_entry, 5, 14);
}

static void t_opener_removed_refuses_wrong_lengths_spare_bytes_and_numbers(ctest_t *test) {
    expect_event(test, &keyring_opener_removed_entry, 5, 6);
}

static void t_book_lock_wanted_refuses_wrong_lengths_spare_bytes_and_numbers(ctest_t *test) {
    expect_event(test, &keyring_book_lock_wanted_entry, 3, 5);
}

static void t_book_locked_refuses_wrong_lengths_and_numbers(ctest_t *test) {
    expect_event(test, &keyring_book_locked_entry, 0, 4);
}

static void t_book_not_locked_refuses_wrong_lengths_spare_bytes_and_numbers(ctest_t *test) {
    expect_event(test, &keyring_book_not_locked_entry, 7, 4);
}

static void t_book_copied_refuses_wrong_lengths_spare_bytes_and_numbers(ctest_t *test) {
    expect_event(test, &keyring_book_copied_entry, 6, 2);
}

static void t_a_lock_without_an_opener_is_refused(ctest_t *test) {
    keyring_book_lock_wanted wanted = {.number = 3, .openers = 1, .why = 1};
    const good_case order = {&keyring_book_lock_wanted_entry, &wanted, 16, 0};
    CHECK_EQ_I64(test, verdict(order.entry, put(&order)), EVCAT_VALID);
    wanted.openers = 0;
    CHECK_EQ_I64(test, verdict(order.entry, put(&order)), EVCAT_OUT_OF_RANGE);
    keyring_book_locked locked = {.number = 3, .bytes = 900, .openers = 1};
    const good_case answer = {&keyring_book_locked_entry, &locked, 48, 0};
    CHECK_EQ_I64(test, verdict(answer.entry, put(&answer)), EVCAT_VALID);
    locked.openers = 0;
    CHECK_EQ_I64(test, verdict(answer.entry, put(&answer)), EVCAT_OUT_OF_RANGE);
}

static void t_the_name_of_an_opener_never_hangs_on_a_person(ctest_t *test) {
    keyring_opener_added added = {.act = 1, .person = 7, .opener = 1, .kind = KEYRING_PAPER, .public_bytes = 1, .name_bytes = 41,
        .name_held = KEYRING_SEALED, .seal_version = 1, .seal_key = KEYRING_KEY_OF_INSTALLATION};
    const good_case good = {&keyring_opener_added_entry, &added, 32, 42};
    CHECK_EQ_I64(test, verdict(good.entry, put(&good)), EVCAT_VALID);
    added.seal_key = added.person;
    CHECK_EQ_I64(test, verdict(good.entry, put(&good)), EVCAT_OUT_OF_RANGE);
}

static void t_each_opener_has_its_bit(ctest_t *test) {
    const keyring_book_lock_wanted wanted = {.number = 3, .openers = 1u << (KEYRING_OPENERS_MOST - 1), .why = 1};
    const good_case order = {&keyring_book_lock_wanted_entry, &wanted, 16, 0};
    CHECK_EQ_U64(test, KEYRING_OPENERS_MOST, 8 * sizeof wanted.openers);
    CHECK_EQ_I64(test, verdict(order.entry, put(&order)), EVCAT_VALID);
}

static void t_sizes_and_classes_are_the_ones_of_their_sources(ctest_t *test) {
    CHECK_EQ_U64(test, KEYRING_FINGERPRINT_BYTES, KEYBOOK_FINGERPRINT_BYTES);
    CHECK_EQ_U64(test, KEYRING_NAME_MOST, KEYBOOK_NAME_MAX);
    CHECK_EQ_U64(test, KEYRING_KEYS_MOST, 2 * KEYBOOK_KEYS);
    CHECK_EQ_U64(test, KEYRING_ASKER_PERSON, ACTS_ASKER_PERSON);
    CHECK_EQ_U64(test, KEYRING_ASKER_AGENT, ACTS_ASKER_AGENT);
    CHECK_EQ_U64(test, KEYRING_ASKER_MACHINE, ACTS_ASKER_MACHINE);
}

static void t_the_largest_opener_stays_below_the_event_limit(ctest_t *test) {
    CHECK_EQ_U64(test, evcat_payload_max(&keyring_opener_added_entry), 32 + 2560 + 64 + 40);
    CHECK(test, evcat_payload_max(&keyring_opener_added_entry) < EV_MAX_PAYLOAD_BYTES);
}

static void t_codes_of_keys_keep_their_numbers(ctest_t *test) {
    CHECK_EQ_U64(test, KEYRING_PLAIN, 1);
    CHECK_EQ_U64(test, KEYRING_SEALED, 2);
    CHECK_EQ_U64(test, KEYRING_KEY_OF_INSTALLATION, 0);
    CHECK_EQ_U64(test, KEYRING_SET, 1);
    CHECK_EQ_U64(test, KEYRING_BACK, 2);
    CHECK_EQ_U64(test, KEYRING_REMOVED, 3);
    CHECK_EQ_U64(test, KEYRING_RENEWED, 4);
    CHECK_EQ_U64(test, KEYRING_FOUND_AT_START, 5);
    CHECK_EQ_U64(test, KEYRING_MISSING_AT_START, 6);
    CHECK_EQ_U64(test, KEYRING_KEY, 1);
    CHECK_EQ_U64(test, KEYRING_LOGIN, 2);
}

static void t_codes_of_the_book_keep_their_numbers(ctest_t *test) {
    CHECK_EQ_U64(test, KEYRING_MACHINE, 1);
    CHECK_EQ_U64(test, KEYRING_PAPER, 2);
    CHECK_EQ_U64(test, KEYRING_GONE, 1);
    CHECK_EQ_U64(test, KEYRING_STOLEN, 2);
    CHECK_EQ_U64(test, KEYRING_REPLACED, 3);
    CHECK_EQ_U64(test, KEYRING_LOCK_OPENER_IN, 1);
    CHECK_EQ_U64(test, KEYRING_LOCK_OPENER_OUT, 2);
    CHECK_EQ_U64(test, KEYRING_LOCK_OPENER_REPLACED, 3);
    CHECK_EQ_U64(test, KEYRING_NO_PAPER, 1);
    CHECK_EQ_U64(test, KEYRING_NO_OWN_OPENER, 2);
    CHECK_EQ_U64(test, KEYRING_OLD_NUMBER, 3);
    CHECK_EQ_U64(test, KEYRING_PROGRAM_FAILED, 4);
    CHECK_EQ_U64(test, KEYRING_WRITE_FAILED, 5);
    CHECK_EQ_U64(test, KEYRING_CHECK_FAILED, 6);
}

CTEST_SUITE("keyring_payload",
            {"key_changed_refuses_wrong_lengths_and_numbers", t_key_changed_refuses_wrong_lengths_and_numbers},
            {"key_used_refuses_wrong_lengths_spare_bytes_and_numbers", t_key_used_refuses_wrong_lengths_spare_bytes_and_numbers},
            {"key_stale_refuses_wrong_lengths_spare_bytes_and_numbers", t_key_stale_refuses_wrong_lengths_spare_bytes_and_numbers},
            {"opener_asked_refuses_wrong_lengths_spare_bytes_and_numbers", t_opener_asked_refuses_wrong_lengths_spare_bytes_and_numbers},
            {"opener_added_refuses_wrong_lengths_spare_bytes_and_numbers", t_opener_added_refuses_wrong_lengths_spare_bytes_and_numbers},
            {"opener_removed_refuses_wrong_lengths_spare_bytes_and_numbers", t_opener_removed_refuses_wrong_lengths_spare_bytes_and_numbers},
            {"book_lock_wanted_refuses_wrong_lengths_spare_bytes_and_numbers", t_book_lock_wanted_refuses_wrong_lengths_spare_bytes_and_numbers},
            {"book_locked_refuses_wrong_lengths_and_numbers", t_book_locked_refuses_wrong_lengths_and_numbers},
            {"book_not_locked_refuses_wrong_lengths_spare_bytes_and_numbers", t_book_not_locked_refuses_wrong_lengths_spare_bytes_and_numbers},
            {"book_copied_refuses_wrong_lengths_spare_bytes_and_numbers", t_book_copied_refuses_wrong_lengths_spare_bytes_and_numbers},
            {"a_lock_without_an_opener_is_refused", t_a_lock_without_an_opener_is_refused},
            {"the_name_of_an_opener_never_hangs_on_a_person", t_the_name_of_an_opener_never_hangs_on_a_person},
            {"each_opener_has_its_bit", t_each_opener_has_its_bit},
            {"sizes_and_classes_are_the_ones_of_their_sources", t_sizes_and_classes_are_the_ones_of_their_sources},
            {"the_largest_opener_stays_below_the_event_limit", t_the_largest_opener_stays_below_the_event_limit},
            {"codes_of_keys_keep_their_numbers", t_codes_of_keys_keep_their_numbers},
            {"codes_of_the_book_keep_their_numbers", t_codes_of_the_book_keep_their_numbers})
