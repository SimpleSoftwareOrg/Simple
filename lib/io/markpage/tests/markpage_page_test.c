#include <stddef.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/io/markpage/tests/markpage_kit.h"

enum { NOTE = 40, PLACE = MARKPAGE_KIT_HEAD + NOTE, ROOM = MARKPAGE_NOTE_BYTES, UNTOUCHED = 0xEE };

static _Alignas(MARKPAGE_BYTES) unsigned char memory[MARKPAGE_BYTES];
static unsigned char expected[MARKPAGE_BYTES];
static unsigned char room[ROOM];
static unsigned char note_a[NOTE];
static unsigned char note_b[NOTE];
static unsigned char note_c[NOTE];

static void setup(markpage *page) {
    memset(memory, 0, sizeof memory);
    memset(expected, 0, sizeof expected);
    markpage_kit_fill(note_a, 1, NOTE);
    markpage_kit_fill(note_b, 101, NOTE);
    markpage_kit_fill(note_c, 201, NOTE);
    markpage_sim(page, memory);
}

static bool get_is(markpage *page, const void *bytes, uint32_t count) {
    memset(room, UNTOUCHED, sizeof room);
    if (markpage_get(page, room, sizeof room) != count) return false;
    for (uint32_t index = count; index < sizeof room; index++) {
        if (room[index] != UNTOUCHED) return false;
    }
    return count == 0 || memcmp(room, bytes, count) == 0;
}

static bool again_is(const void *bytes, uint32_t count) {
    markpage page;
    markpage_sim(&page, memory);
    return get_is(&page, bytes, count);
}

static bool page_is(uint32_t from, const void *bytes, uint32_t count) {
    memcpy(expected + from, bytes, count);
    return memcmp(memory, expected, sizeof memory) == 0;
}

static void t_the_bytes_of_two_notes(ctest_t *test) {
    static const unsigned char one[] = {0x1F, 0xB8, 0xC3, 0x3A, 3, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0x61, 0x62, 0x63};
    static const unsigned char two[] = {0x13, 0x4F, 0x18, 0xB9, 0, 0, 0, 0, 2, 0, 0, 0, 0, 0, 0, 0};
    markpage page;
    setup(&page);
    CHECK(test, get_is(&page, NULL, 0));
    CHECK(test, markpage_put(&page, "abc", 3));
    CHECK(test, page_is(MARKPAGE_KIT_SIDE, one, sizeof one));
    CHECK(test, get_is(&page, "abc", 3));
    CHECK(test, markpage_put(&page, NULL, 0));
    CHECK(test, page_is(0, two, sizeof two));
    CHECK(test, get_is(&page, NULL, 0));
    CHECK(test, again_is(NULL, 0));
}

static void t_the_longest_note_needs_all_the_room(ctest_t *test) {
    static const unsigned char head[] = {0x52, 0xF2, 0x8C, 0xBC, 0, 1, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0};
    static const unsigned char zeros[ROOM];
    markpage page;
    setup(&page);
    CHECK(test, markpage_put(&page, zeros, sizeof zeros));
    CHECK(test, page_is(MARKPAGE_KIT_SIDE, head, sizeof head));
    CHECK(test, get_is(&page, zeros, sizeof zeros));
    memset(room, UNTOUCHED, sizeof room);
    CHECK_EQ_U64(test, markpage_get(&page, room, sizeof room - 1), 0);
    CHECK_EQ_U64(test, room[0], UNTOUCHED);
    CHECK_EQ_U64(test, room[sizeof room - 1], UNTOUCHED);
}

static void t_the_newest_note_is_read(ctest_t *test) {
    static const unsigned char sums[3][4] = {{0x9D, 0x1C, 0xBE, 0xD5}, {0x35, 0x9B, 0x5C, 0x05}, {0xF9, 0xEA, 0xE9, 0xC8}};
    const unsigned char *notes[3] = {note_a, note_b, note_c};
    markpage page;
    setup(&page);
    for (uint32_t index = 0; index < 3; index++) {
        markpage_sim(&page, memory);
        CHECK(test, markpage_put(&page, notes[index], NOTE));
        CHECK_EQ_U64(test, page.number, index + 1u);
        CHECK(test, memcmp(memory + (index + 1) % 2 * (size_t)MARKPAGE_KIT_SIDE, sums[index], 4) == 0);
        CHECK(test, again_is(notes[index], NOTE));
    }
}

static void three_notes(markpage *page, unsigned char older[MARKPAGE_BYTES]) {
    setup(page);
    (void)markpage_put(page, note_a, NOTE);
    (void)markpage_put(page, note_b, NOTE);
    memcpy(older, memory, MARKPAGE_BYTES);
    (void)markpage_put(page, note_c, NOTE);
}

static void t_a_torn_note_gives_the_one_before(ctest_t *test) {
    static unsigned char older[MARKPAGE_BYTES];
    static unsigned char newer[MARKPAGE_BYTES];
    markpage page;
    three_notes(&page, older);
    memcpy(newer, memory, sizeof newer);
    for (uint32_t done = 0; done <= PLACE; done++) {
        const unsigned char *good = done < PLACE ? note_b : note_c;
        memcpy(memory, older, sizeof memory);
        memcpy(memory + MARKPAGE_KIT_SIDE, newer + MARKPAGE_KIT_SIDE, done);
        CHECK(test, again_is(good, NOTE));
        memcpy(memory, older, sizeof memory);
        memcpy(memory + MARKPAGE_KIT_SIDE + PLACE - done, newer + MARKPAGE_KIT_SIDE + PLACE - done, done);
        CHECK(test, again_is(good, NOTE));
    }
}

static void t_a_changed_byte_gives_the_one_before(ctest_t *test) {
    static unsigned char older[MARKPAGE_BYTES];
    markpage page;
    three_notes(&page, older);
    for (uint32_t index = 0; index < PLACE; index++) {
        unsigned char *byte = &memory[MARKPAGE_KIT_SIDE + index];
        *byte ^= 0x01u;
        CHECK(test, again_is(note_b, NOTE));
        *byte ^= 0x81u;
        CHECK(test, again_is(note_b, NOTE));
        CHECK(test, get_is(&page, NULL, 0));
        *byte ^= 0x80u;
        CHECK(test, again_is(note_c, NOTE));
    }
}

static void tear_next(markpage *page, const unsigned char *note, uint32_t done) {
    static unsigned char older[MARKPAGE_BYTES];
    size_t place = (page->number + 1u) % 2u * MARKPAGE_KIT_SIDE;
    memcpy(older, memory, sizeof older);
    (void)markpage_put(page, note, NOTE);
    memcpy(memory + place + done, older + place + done, MARKPAGE_KIT_SIDE - done);
    markpage_sim(page, memory);
}

static void t_after_a_torn_note_the_good_one_stays(ctest_t *test) {
    markpage page;
    setup(&page);
    CHECK(test, markpage_put(&page, note_a, NOTE));
    CHECK(test, markpage_put(&page, note_b, NOTE));
    tear_next(&page, note_c, 20);
    CHECK(test, get_is(&page, note_b, NOTE));
    CHECK(test, markpage_put(&page, note_c, NOTE));
    CHECK(test, again_is(note_c, NOTE));
    tear_next(&page, note_a, 20);
    CHECK(test, get_is(&page, note_c, NOTE));
}

static void t_a_wrong_place_is_no_note(ctest_t *test) {
    static const unsigned char bytes[MARKPAGE_KIT_MOST] = {7};
    static const struct {
        uint32_t side;
        uint32_t count;
        uint64_t number;
    } rows[] = {{1, 257, 1}, {1, 3, 2}, {0, 3, 1}, {1, 3, (1ull << 63) + 1u}, {0, 3, 0}, {1, MARKPAGE_KIT_MOST, 1}};
    for (size_t row = 0; row < sizeof rows / sizeof rows[0]; row++) {
        markpage page;
        markpage_kit_note note = {.bytes = bytes, .number = rows[row].number, .count = rows[row].count};
        setup(&page);
        markpage_kit_place(memory, rows[row].side, &note);
        markpage_sim(&page, memory);
        CHECK_EQ_U64(test, page.number, 0);
        CHECK(test, get_is(&page, NULL, 0));
        CHECK(test, markpage_put(&page, note_a, NOTE));
        CHECK(test, again_is(note_a, NOTE));
    }
}

static void t_the_last_number(ctest_t *test) {
    static const unsigned char sum[] = {0x06, 0x93, 0x7D, 0xB0};
    static const unsigned char zeros[MARKPAGE_KIT_SIDE];
    markpage page;
    markpage_kit_note old = {.bytes = (const unsigned char *)"old", .number = INT64_MAX - 1, .count = 3};
    setup(&page);
    markpage_kit_place(memory, 0, &old);
    CHECK(test, memcmp(memory, sum, sizeof sum) == 0);
    markpage_sim(&page, memory);
    CHECK(test, get_is(&page, "old", 3));
    CHECK(test, markpage_put(&page, "end", 3));
    CHECK(test, again_is("end", 3));
    CHECK(test, markpage_put(&page, "new", 3));
    CHECK(test, again_is("new", 3));
    CHECK_EQ_U64(test, page.number, 1);
    CHECK(test, memcmp(memory, zeros, sizeof zeros) == 0);
}

static void t_what_is_refused(ctest_t *test) {
    static const unsigned char long_note[MARKPAGE_NOTE_BYTES + 1];
    markpage page;
    markpage closed = {.bytes = NULL};
    setup(&page);
    CHECK(test, markpage_put(&page, note_a, NOTE));
    CHECK(test, !markpage_put(&page, long_note, sizeof long_note));
    CHECK(test, !markpage_put(&page, NULL, 1));
    CHECK(test, get_is(&page, note_a, NOTE));
    CHECK_EQ_U64(test, page.number, 1);
    CHECK(test, !markpage_put(&closed, note_a, NOTE));
    CHECK(test, get_is(&closed, NULL, 0));
    markpage_close(&closed);
    markpage_close(&page);
    CHECK(test, !markpage_put(&page, note_b, NOTE));
    CHECK(test, again_is(note_a, NOTE));
}

CTEST_SUITE("markpage_page",
            {"the_bytes_of_two_notes", t_the_bytes_of_two_notes},
            {"the_longest_note_needs_all_the_room", t_the_longest_note_needs_all_the_room},
            {"the_newest_note_is_read", t_the_newest_note_is_read},
            {"a_torn_note_gives_the_one_before", t_a_torn_note_gives_the_one_before},
            {"a_changed_byte_gives_the_one_before", t_a_changed_byte_gives_the_one_before},
            {"after_a_torn_note_the_good_one_stays", t_after_a_torn_note_the_good_one_stays},
            {"a_wrong_place_is_no_note", t_a_wrong_place_is_no_note},
            {"the_last_number", t_the_last_number},
            {"what_is_refused", t_what_is_refused})
