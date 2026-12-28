#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/shared/switch_list/switch_list.h"

typedef struct switch_list_code_atlas {
    const switch_list_item *items;
    const uint32_t *places;
    uint32_t count;
    uint8_t reserved[4];
} switch_list_code_atlas;

static const char switch_list_code_known_text[] = "910baf525e50601f";
static const char switch_list_code_known_upper[] = "910BAF525E50601F";
static const char switch_list_code_one_text[] = "8d3bd2887292e449";

static const switch_list_item switch_list_code_known[2] = {
    {
        .post_id = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16},
        .pub_id = {17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32},
        .due_utc = 1700000000,
        .week_sum = 0x0102030405060708ULL,
        .revision = 3,
        .kind = SWITCH_LIST_NEW_POST,
        .week = SWITCH_LIST_WEEK_CHANGED,
        .waits = SWITCH_LIST_WAITS_KEY,
        .is_under_way = 1,
        .text = {"first", 5}
    },
    {
        .post_id = {33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48},
        .pub_id = {49, 50, 51, 52, 53, 54, 55, 56, 57, 58, 59, 60, 61, 62, 63, 64},
        .due_utc = 1800000000,
        .week_sum = 0x1122334455667788ULL,
        .revision = 7,
        .kind = SWITCH_LIST_DELETION,
        .week = SWITCH_LIST_WEEK_UNWATCHED,
        .waits = SWITCH_LIST_WAITS_NOTHING,
        .is_under_way = 0,
        .text = {"second", 6}
    }
};

static const uint32_t switch_list_code_reverse[2] = {1u, 0u};
static switch_list_item switch_list_code_mutable;
static switch_list_item switch_list_code_copy[2];

static bool switch_list_code_read(const void *facts, uint32_t place, switch_list_item *out) {
    const switch_list_code_atlas *atlas = facts;
    uint32_t index = place;
    if (atlas == NULL || place >= atlas->count) return false;
    if (atlas->places != NULL) index = atlas->places[place];
    if (index >= atlas->count) return false;
    *out = atlas->items[index];
    return true;
}

static void switch_list_code_compute(const switch_list_code_atlas *atlas, uint8_t channel, int64_t now,
                                     switch_list_sum *out) {
    switch_list_ask ask = {0};
    ask.facts = atlas;
    ask.read = switch_list_code_read;
    ask.tool = "switch_set";
    ask.now_utc = now;
    ask.places = atlas->count;
    ask.from = 1;
    ask.channel = channel;
    switch_list_sum_of(&ask, out);
}

static void switch_list_code_flip_byte(uint8_t *field) {
    uint32_t wide = *field;
    wide ^= 1u;
    memcpy(field, &wide, 1u);
}

static void switch_list_code_flip_payload(void *field, uint32_t offset, size_t size) {
    uint8_t raw[8];
    if (size > sizeof raw || offset >= size) return;
    memcpy(raw, field, size);
    switch_list_code_flip_byte(&raw[offset]);
    memcpy(field, raw, size);
}

static switch_list_item switch_list_code_mutate_id(switch_list_item source, uint32_t offset) {
    if (offset < SWITCH_LIST_ID_BYTES) {
        switch_list_code_flip_byte(&source.post_id[offset]);
        return source;
    }
    switch_list_code_flip_byte(&source.pub_id[offset - SWITCH_LIST_ID_BYTES]);
    return source;
}

static switch_list_item switch_list_code_mutate_scalar(switch_list_item source, uint32_t offset) {
    if (offset == 52u) switch_list_code_flip_byte(&source.kind);
    if (offset == 53u) switch_list_code_flip_byte(&source.week);
    if (offset == 54u) switch_list_code_flip_byte(&source.waits);
    if (offset == 55u) switch_list_code_flip_byte(&source.is_under_way);
    return source;
}

static switch_list_item switch_list_code_mutated(switch_list_item source, uint32_t offset) {
    if (offset < 32u) return switch_list_code_mutate_id(source, offset);
    if (offset < 40u) {
        switch_list_code_flip_payload(&source.due_utc, offset - 32u, 8u);
        return source;
    }
    if (offset < 48u) {
        switch_list_code_flip_payload(&source.week_sum, offset - 40u, 8u);
        return source;
    }
    if (offset < 52u) {
        switch_list_code_flip_payload(&source.revision, offset - 48u, 4u);
        return source;
    }
    return switch_list_code_mutate_scalar(source, offset);
}

static void switch_list_code_check_offsets(ctest_t *test, const switch_list_item *base, const char *base_code) {
    switch_list_code_atlas atlas = {&switch_list_code_mutable, NULL, 1, {0}};
    for (uint32_t offset = 0; offset < 56u; offset++) {
        switch_list_sum sum;
        switch_list_code_mutable = switch_list_code_mutated(*base, offset);
        switch_list_code_compute(&atlas, 5u, 0, &sum);
        CHECK(test, memcmp(sum.code, base_code, SWITCH_LIST_CODE_CHARS) != 0);
    }
}

static void switch_list_code_check_full_code(ctest_t *test, const switch_list_sum *sum) {
    CHECK(test, switch_list_code_fits(sum, (core_str_t){switch_list_code_known_text, 16}));
    CHECK(test, !switch_list_code_fits(sum, (core_str_t){"910baf525e50601e", 16}));
    CHECK(test, !switch_list_code_fits(sum, (core_str_t){switch_list_code_known_upper, 16}));
    CHECK(test, !switch_list_code_fits(sum, (core_str_t){switch_list_code_known_text, 15}));
    CHECK(test, !switch_list_code_fits(sum, (core_str_t){"910baf525e50601fa", 17}));
    CHECK(test, !switch_list_code_fits(sum, (core_str_t){NULL, 0}));
}

static void switch_list_code_check_empty(ctest_t *test, const switch_list_sum *sum) {
    CHECK(test, switch_list_code_fits(sum, (core_str_t){"not a code", 10}));
    CHECK(test, switch_list_code_fits(sum, (core_str_t){"", 0}));
    CHECK(test, switch_list_code_fits(sum, (core_str_t){NULL, 0}));
    CHECK_EQ_STR(test, sum->code, "2b5ab2a07af807fd");
}

static void switch_list_code_test_the_code_is_known(ctest_t *test) {
    switch_list_code_atlas atlas = {switch_list_code_known, NULL, 2, {0}};
    switch_list_sum sum;
    switch_list_code_compute(&atlas, 5u, 0, &sum);
    CHECK_EQ_STR(test, sum.code, switch_list_code_known_text);
    CHECK_EQ_U64(test, sum.count, 2);
    CHECK_EQ_U64(test, sum.changed, 1);
}

static void switch_list_code_test_the_order_of_the_places_does_not_change_it(ctest_t *test) {
    switch_list_code_atlas atlas = {switch_list_code_known, switch_list_code_reverse, 2, {0}};
    switch_list_sum sum;
    switch_list_code_compute(&atlas, 5u, 0, &sum);
    CHECK_EQ_STR(test, sum.code, switch_list_code_known_text);
    CHECK_EQ_U64(test, sum.count, 2);
    CHECK_EQ_U64(test, sum.changed, 1);
}

static void switch_list_code_test_every_field_changes_it(ctest_t *test) {
    switch_list_code_atlas atlas = {&switch_list_code_mutable, NULL, 1, {0}};
    switch_list_sum sum;
    switch_list_code_mutable = switch_list_code_known[0];
    switch_list_code_compute(&atlas, 5u, 0, &sum);
    CHECK_EQ_STR(test, sum.code, switch_list_code_one_text);
    switch_list_code_check_offsets(test, &switch_list_code_known[0], switch_list_code_one_text);
    switch_list_code_mutable = switch_list_code_known[0];
    switch_list_code_compute(&atlas, 6u, 0, &sum);
    CHECK(test, memcmp(sum.code, switch_list_code_one_text, SWITCH_LIST_CODE_CHARS) != 0);
}

static void switch_list_code_test_the_text_and_the_clock_do_not_change_it(ctest_t *test) {
    switch_list_code_atlas atlas = {switch_list_code_copy, NULL, 2, {0}};
    switch_list_sum sum;
    switch_list_code_copy[0] = switch_list_code_known[0];
    switch_list_code_copy[1] = switch_list_code_known[1];
    switch_list_code_copy[0].text = (core_str_t){"another text entirely", 21};
    switch_list_code_copy[1].text = (core_str_t){NULL, 0};
    switch_list_code_compute(&atlas, 5u, INT64_MIN, &sum);
    CHECK_EQ_STR(test, sum.code, switch_list_code_known_text);
    switch_list_code_compute(&atlas, 5u, INT64_MAX, &sum);
    CHECK_EQ_STR(test, sum.code, switch_list_code_known_text);
    CHECK_EQ_U64(test, sum.count, 2);
    CHECK_EQ_U64(test, sum.changed, 1);
}

static void switch_list_code_test_only_the_exact_code_fits(ctest_t *test) {
    switch_list_code_atlas full = {switch_list_code_known, NULL, 2, {0}};
    switch_list_code_atlas empty = {switch_list_code_known, NULL, 0, {0}};
    switch_list_sum full_sum;
    switch_list_sum empty_sum;
    switch_list_code_compute(&full, 5u, 0, &full_sum);
    switch_list_code_compute(&empty, 5u, 0, &empty_sum);
    switch_list_code_check_full_code(test, &full_sum);
    switch_list_code_check_empty(test, &empty_sum);
}

static void switch_list_code_test_a_list_that_cannot_be_read_fits_no_code(ctest_t *test) {
    static const char ZEROS[SWITCH_LIST_CODE_CHARS] = {0};
    const switch_list_ask ask = {.places = 1u, .channel = 1u};
    switch_list_sum sum;
    switch_list_sum_of(&ask, &sum);
    CHECK(test, sum.count != 0);
    CHECK(test, !switch_list_code_fits(&sum, (core_str_t){"", 0}));
    CHECK(test, !switch_list_code_fits(&sum, (core_str_t){ZEROS, sizeof ZEROS}));
}

CTEST_SUITE("switch_list_code",
    {"the_code_is_known", switch_list_code_test_the_code_is_known},
    {"the_order_of_the_places_does_not_change_it", switch_list_code_test_the_order_of_the_places_does_not_change_it},
    {"every_field_changes_it", switch_list_code_test_every_field_changes_it},
    {"the_text_and_the_clock_do_not_change_it", switch_list_code_test_the_text_and_the_clock_do_not_change_it},
    {"only_the_exact_code_fits", switch_list_code_test_only_the_exact_code_fits},
    {"a_list_that_cannot_be_read_fits_no_code", switch_list_code_test_a_list_that_cannot_be_read_fits_no_code})
