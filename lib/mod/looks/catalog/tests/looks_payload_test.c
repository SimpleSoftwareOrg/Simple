#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/mod/acts/catalog/acts_catalog.h"
#include "lib/mod/looks/catalog/looks_catalog.h"
#include "lib/rt/evcat/evcat.h"

enum { LARGEST = 40 };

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

static const looks_asked least_asked = {.event = 1, .system = 1, .why = 1, .asker_class = 1};
static const looks_noted least_noted = {.asked = 1, .event = 1, .system = 1, .why = 1, .answer = 1};

static const looks_asked most_asked = {.tap = UINT64_MAX, .event = INT64_MAX, .person = UINT32_MAX, .system = 16,
    .kind = 65534, .why = 3, .asker_class = 3};
static const looks_noted most_noted = {.asked = INT64_MAX, .tap = UINT64_MAX, .event = INT64_MAX, .person = UINT32_MAX,
    .system = 16, .kind = 65534, .why = 3, .answer = 3};

static const good_case good_cases[] = {
    {&looks_asked_entry, &least_asked, 32, 0},
    {&looks_asked_entry, &most_asked, 32, 0},
    {&looks_noted_entry, &least_noted, 40, 0},
    {&looks_noted_entry, &most_noted, 40, 0},
};

static const bad_case bad_cases[] = {
    {&looks_asked_entry, offsetof(looks_asked, event), 8, 0},
    {&looks_asked_entry, offsetof(looks_asked, event), 8, (uint64_t)INT64_MAX + 1u},
    {&looks_asked_entry, offsetof(looks_asked, system), 2, 0},
    {&looks_asked_entry, offsetof(looks_asked, system), 2, 17},
    {&looks_asked_entry, offsetof(looks_asked, kind), 2, 65535},
    {&looks_asked_entry, offsetof(looks_asked, why), 1, 0},
    {&looks_asked_entry, offsetof(looks_asked, why), 1, 4},
    {&looks_asked_entry, offsetof(looks_asked, asker_class), 1, 0},
    {&looks_asked_entry, offsetof(looks_asked, asker_class), 1, 4},
    {&looks_noted_entry, offsetof(looks_noted, asked), 8, 0},
    {&looks_noted_entry, offsetof(looks_noted, asked), 8, (uint64_t)INT64_MAX + 1u},
    {&looks_noted_entry, offsetof(looks_noted, event), 8, 0},
    {&looks_noted_entry, offsetof(looks_noted, event), 8, (uint64_t)INT64_MAX + 1u},
    {&looks_noted_entry, offsetof(looks_noted, system), 2, 0},
    {&looks_noted_entry, offsetof(looks_noted, system), 2, 17},
    {&looks_noted_entry, offsetof(looks_noted, kind), 2, 65535},
    {&looks_noted_entry, offsetof(looks_noted, why), 1, 0},
    {&looks_noted_entry, offsetof(looks_noted, why), 1, 4},
    {&looks_noted_entry, offsetof(looks_noted, answer), 1, 0},
    {&looks_noted_entry, offsetof(looks_noted, answer), 1, 4},
};

static const spare_case spare_cases[] = {
    {&looks_asked_entry, 26, 6},
    {&looks_noted_entry, 34, 6},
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

static void t_asked_refuses_wrong_lengths_spare_bytes_and_numbers(ctest_t *test) {
    expect_event(test, &looks_asked_entry, 6, 9);
}

static void t_noted_refuses_wrong_lengths_spare_bytes_and_numbers(ctest_t *test) {
    expect_event(test, &looks_noted_entry, 6, 11);
}

static void t_classes_are_the_ones_of_acts(ctest_t *test) {
    CHECK_EQ_U64(test, LOOKS_ASKER_PERSON, ACTS_ASKER_PERSON);
    CHECK_EQ_U64(test, LOOKS_ASKER_AGENT, ACTS_ASKER_AGENT);
    CHECK_EQ_U64(test, LOOKS_ASKER_MACHINE, ACTS_ASKER_MACHINE);
}

static void t_codes_keep_their_numbers(ctest_t *test) {
    CHECK_EQ_U64(test, LOOKS_FIND, 1);
    CHECK_EQ_U64(test, LOOKS_COMPLAINT, 2);
    CHECK_EQ_U64(test, LOOKS_CHECK, 3);
    CHECK_EQ_U64(test, LOOKS_OPENED, 1);
    CHECK_EQ_U64(test, LOOKS_SHAPE_ONLY, 2);
    CHECK_EQ_U64(test, LOOKS_REFUSED, 3);
}

CTEST_SUITE("looks_payload",
            {"asked_refuses_wrong_lengths_spare_bytes_and_numbers", t_asked_refuses_wrong_lengths_spare_bytes_and_numbers},
            {"noted_refuses_wrong_lengths_spare_bytes_and_numbers", t_noted_refuses_wrong_lengths_spare_bytes_and_numbers},
            {"classes_are_the_ones_of_acts", t_classes_are_the_ones_of_acts},
            {"codes_keep_their_numbers", t_codes_keep_their_numbers})
