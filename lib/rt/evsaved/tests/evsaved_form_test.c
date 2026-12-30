#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/evsaved/tests/evsaved_kit.h"

enum { MANY = EVSAVED_PARTS_MOST, MANY_BYTES = 40664, MOST_SMALL = 8 };

static const unsigned char SMALL_BYTES[EVSAVED_KIT_SMALL_BYTES] = {
    0x65, 0x76, 0x73, 0x61, 0x76, 0x65, 0x64, 0x31, 0x01, 0x00, 0x00, 0x00, 0x80, 0x00, 0x00, 0x00,
    0x00, 0x10, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x07, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x04, 0x03, 0x02, 0x01, 0x01, 0x00, 0x00, 0x00, 0x63, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F, 0x10,
    0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17, 0x18, 0x19, 0x1A, 0x1B, 0x1C, 0x1D, 0x1E, 0x1F, 0x20,
    [124] = 0xC0, 0x74, 0x0F, 0x7F, 0x61, 0x62, 0x63,
    [176] = 0x03, [192] = 0x01, 0x02, 0x03,
    [200] = 0x01, 0xC7, 0x29, 0xBC,
    [208] = 0x65, 0x76, 0x73, 0x61, 0x76, 0x65, 0x64, 0x2E, 0xF0,
    [224] = 0x01, 0x00, 0x00, 0x00, 0xC0, 0x74, 0x0F, 0x7F, 0x00, 0x00, 0x00, 0x00, 0x78, 0xF7, 0xC8, 0x76,
};

static evsaved_input many_parts[MANY];
static char many_names[MANY][MOST_SMALL];
static unsigned char many_bytes[MANY][MOST_SMALL];
static unsigned char first_file[EVSAVED_KIT_THREE_BYTES];
static unsigned char edge_bytes[EVSAVED_KIT_WINDOW];

static void t_the_small_file_has_these_bytes(ctest_t *test) {
    CHECK(test, evsaved_kit_make_small());
    CHECK_EQ_MEM(test, evsaved_kit_image(), EVSAVED_KIT_SMALL_BYTES, SMALL_BYTES, sizeof SMALL_BYTES);
    CHECK_EQ_U64(test, evsaved_kit_load(1), 0);
}

static void check_head(ctest_t *test, const evsaved_head *found, const evsaved_head *head) {
    CHECK_EQ_U64(test, found->offset, head->offset);
    CHECK_EQ_U64(test, found->group, head->group);
    CHECK_EQ_U64(test, found->records, head->records);
    CHECK_EQ_U64(test, found->group_crc, head->group_crc);
    CHECK_EQ_U64(test, found->parts, head->parts);
    CHECK_EQ_MEM(test, found->key, EVSAVED_KEY_BYTES, head->key, EVSAVED_KEY_BYTES);
}

static void check_equal(ctest_t *test, const evsaved_head *head, const evsaved_input *parts, uint32_t bytes) {
    evsaved saved;
    evsaved_head found;
    CHECK(test, evsaved_kit_start());
    CHECK_EQ_U64(test, evsaved_kit_look(&saved, 1, &found), EVSAVED_NONE);
    CHECK_EQ_U64(test, evsaved_kit_write(&saved, head, parts), EVSAVED_OK);
    for (uint32_t index = 0; index < head->parts; index++) CHECK(test, evsaved_kit_holds(&saved, &parts[index]));
    CHECK_EQ_U64(test, evsaved_kit_load(0), bytes);
    CHECK_EQ_U64(test, evsaved_kit_look(&saved, 1, &found), EVSAVED_OK);
    check_head(test, &found, head);
    for (uint32_t index = 0; index < head->parts; index++) CHECK(test, evsaved_kit_holds(&saved, &parts[index]));
    for (uint32_t index = head->parts; index > 0u; index--) CHECK(test, evsaved_kit_holds(&saved, &parts[index - 1u]));
}

static uint32_t name_many(char *name, uint32_t number) {
    uint32_t len = 1;
    uint32_t scale = number >= 100u ? 100u : 10u;
    name[0] = 'p';
    for (; scale > 0u; scale /= 10u) {
        if (number >= scale || scale == 1u) name[len++] = "0123456789"[number / scale % 10u];
    }
    return len;
}

static void fill_many(void) {
    for (uint32_t index = 0; index < MANY; index++) {
        memset(many_bytes[index], index & 0xFFu, MOST_SMALL);
        many_parts[index].name = (core_str_t){many_names[index], name_many(many_names[index], index)};
        many_parts[index].bytes = many_bytes[index];
        many_parts[index].count = index % (MOST_SMALL + 1u);
    }
}

static void t_what_was_saved_reads_back_equal(ctest_t *test) {
    evsaved_head none = evsaved_kit_head(0, 0, 1);
    evsaved_head three = evsaved_kit_head(EVSAVED_KIT_GROUP, EVSAVED_KIT_THREE, 1);
    evsaved_head many = evsaved_kit_head(UINT64_MAX, MANY, 1);
    none.offset = 64;
    fill_many();
    CHECK(test, core_str_eq(many_parts[MANY - 1].name, core_str_from_cstr("p511")));
    check_equal(test, &none, NULL, EVSAVED_HEAD_BYTES + EVSAVED_END_BYTES);
    check_equal(test, &three, evsaved_kit_three(), EVSAVED_KIT_THREE_BYTES);
    check_equal(test, &many, many_parts, MANY_BYTES);
}

static uint64_t appends_with(ctest_t *test, uint32_t window_bytes) {
    evsaved saved;
    evsaved_head found;
    evsaved_head head = evsaved_kit_head(EVSAVED_KIT_GROUP, EVSAVED_KIT_THREE, 1);
    CHECK(test, evsaved_kit_start() && evsaved_kit_reader(&saved, window_bytes));
    CHECK_EQ_U64(test, evsaved_find(&saved, head.key, &found), EVSAVED_NONE);
    CHECK_EQ_U64(test, evsaved_kit_save(&saved, EVSAVED_KIT_GROUP, 1), EVSAVED_OK);
    CHECK(test, evsaved_kit_holds_three(&saved));
    CHECK_EQ_U64(test, evsaved_find(&saved, head.key, &found), EVSAVED_OK);
    CHECK_EQ_U64(test, evsaved_kit_load(0), EVSAVED_KIT_THREE_BYTES);
    return (simfs_steps(evsaved_kit_disk()) - 4u) / 2u;
}

static void t_the_window_does_not_change_the_file(ctest_t *test) {
    static const uint32_t WINDOWS[] = {128, 4096, 8192, EVSAVED_WINDOW_MOST};
    static const uint64_t APPENDS[] = {42, 2, 1, 1};
    CHECK(test, evsaved_kit_make_three());
    memcpy(first_file, evsaved_kit_image(), sizeof first_file);
    for (uint32_t index = 0; index < 4u; index++) {
        CHECK_EQ_U64(test, appends_with(test, WINDOWS[index]), APPENDS[index]);
        CHECK_EQ_MEM(test, evsaved_kit_image(), sizeof first_file, first_file, sizeof first_file);
    }
}

static uint32_t calls_of(ctest_t *test, evsaved *saved, const evsaved_input *part) {
    evsaved_rc result = EVSAVED_MORE;
    uint32_t calls = 0;
    while (result == EVSAVED_MORE) {
        uint64_t before = simfs_steps(evsaved_kit_disk());
        result = part == NULL ? evsaved_end(saved) : evsaved_part(saved, part);
        CHECK(test, simfs_steps(evsaved_kit_disk()) - before <= 2u);
        calls++;
    }
    CHECK_EQ_U64(test, result, EVSAVED_OK);
    return calls;
}

static void t_a_call_writes_at_most_one_window(ctest_t *test) {
    const evsaved_input *three = evsaved_kit_three();
    evsaved_head head = evsaved_kit_head(EVSAVED_KIT_GROUP, EVSAVED_KIT_THREE, 1);
    evsaved_head found;
    evsaved saved;
    CHECK(test, evsaved_kit_start() && evsaved_kit_reader(&saved, EVSAVED_WINDOW_LEAST));
    CHECK_EQ_U64(test, evsaved_find(&saved, head.key, &found), EVSAVED_NONE);
    CHECK_EQ_U64(test, evsaved_begin(&saved, &head), EVSAVED_OK);
    CHECK_EQ_U64(test, simfs_steps(evsaved_kit_disk()), 4);
    CHECK_EQ_U64(test, calls_of(test, &saved, &three[0]), 1);
    CHECK_EQ_U64(test, calls_of(test, &saved, &three[1]), 41);
    CHECK_EQ_U64(test, calls_of(test, &saved, &three[2]), 2);
    CHECK_EQ_U64(test, calls_of(test, &saved, NULL), 1);
    CHECK_EQ_U64(test, simfs_steps(evsaved_kit_disk()), 4 + 2 * 42);
}

static void t_the_end_of_a_part_may_need_a_call_of_its_own(ctest_t *test) {
    static const uint32_t COUNTS[] = {4016, 4024, 4032, 4040};
    static const uint32_t PART_CALLS[] = {1, 1, 2, 2};
    static const uint32_t END_CALLS[] = {2, 1, 1, 1};
    evsaved_input part = {{"abc", 3}, edge_bytes, 0};
    evsaved_head head = evsaved_kit_head(EVSAVED_KIT_GROUP, 1, 1);
    evsaved_head found;
    evsaved saved;
    memset(edge_bytes, 0x5A, sizeof edge_bytes);
    for (uint32_t index = 0; index < 4u; index++) {
        part.count = COUNTS[index];
        CHECK(test, evsaved_kit_start());
        CHECK_EQ_U64(test, evsaved_kit_look(&saved, 1, &found), EVSAVED_NONE);
        CHECK_EQ_U64(test, evsaved_begin(&saved, &head), EVSAVED_OK);
        CHECK_EQ_U64(test, calls_of(test, &saved, &part), PART_CALLS[index]);
        CHECK_EQ_U64(test, calls_of(test, &saved, NULL), END_CALLS[index]);
        CHECK_EQ_U64(test, evsaved_kit_load(0), COUNTS[index] + 232u);
        CHECK_EQ_U64(test, evsaved_kit_look(&saved, 1, &found), EVSAVED_OK);
        CHECK(test, evsaved_kit_holds(&saved, &part));
    }
}

static void t_a_room_that_is_too_small_says_how_much(ctest_t *test) {
    const evsaved_input *part = &evsaved_kit_three()[1];
    evsaved_head found;
    evsaved saved;
    uint32_t count = 0;
    unsigned char *room = evsaved_kit_image();
    CHECK(test, evsaved_kit_make_three());
    CHECK_EQ_U64(test, evsaved_kit_look(&saved, 1, &found), EVSAVED_OK);
    memset(room, 0, EVSAVED_KIT_LONG_BYTES);
    CHECK_EQ_U64(test, evsaved_read_part(&saved, part->name, (evsaved_room){NULL, 0}, &count), EVSAVED_SMALL);
    CHECK_EQ_U64(test, count, EVSAVED_KIT_LONG_BYTES);
    count = 0;
    CHECK_EQ_U64(test, evsaved_read_part(&saved, part->name, (evsaved_room){room, 4999}, &count), EVSAVED_SMALL);
    CHECK_EQ_U64(test, count, EVSAVED_KIT_LONG_BYTES);
    CHECK_EQ_U64(test, room[1], 0);
    CHECK_EQ_U64(test, evsaved_read_part(&saved, part->name, (evsaved_room){room, 5000}, &count), EVSAVED_OK);
    CHECK_EQ_MEM(test, room, count, part->bytes, part->count);
}

CTEST_SUITE("evsaved_form",
            {"the_small_file_has_these_bytes", t_the_small_file_has_these_bytes},
            {"what_was_saved_reads_back_equal", t_what_was_saved_reads_back_equal},
            {"the_window_does_not_change_the_file", t_the_window_does_not_change_the_file},
            {"a_call_writes_at_most_one_window", t_a_call_writes_at_most_one_window},
            {"the_end_of_a_part_may_need_a_call_of_its_own", t_the_end_of_a_part_may_need_a_call_of_its_own},
            {"a_room_that_is_too_small_says_how_much", t_a_room_that_is_too_small_says_how_much})
