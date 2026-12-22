#include <string.h>

#include "ctest/ctest.h"
#include "systems/pictures/sets/picture_book/tests/picture_book_bench.h"

typedef struct malformed_good {
    const void *payload;
    uint32_t length;
    uint16_t kind;
} malformed_good;

typedef struct malformed_edit {
    size_t offset;
    size_t bytes;
    uint32_t value;
} malformed_edit;

static picture_book_state malformed_before;
static uint32_t malformed_seen;

static void malformed_open(void) {
    picture_book_bench_open();
    picture_book_bench_bring(1, 3, 11);
    picture_book_bench_ok_one(1, 1, 3, 11);
    memcpy(&malformed_before, picture_book_bench_state(), sizeof malformed_before);
    malformed_seen = 0;
}

static bool malformed_only_counted(void) {
    malformed_seen++;
    malformed_before.book.counts.malformed = malformed_seen;
    return memcmp(&malformed_before, picture_book_bench_state(), sizeof malformed_before) == 0;
}

static void malformed_check(ctest_t *test, malformed_good good, const malformed_edit *edit) {
    static unsigned char payload[SETS_OK_GIVEN_BYTES + SETS_OK_RECORD_BYTES];
    memcpy(payload, good.payload, good.length);
    memcpy(payload + edit->offset, &edit->value, edit->bytes);
    CHECK(test, picture_book_bench_fold(good.kind, payload, good.length));
    CHECK(test, malformed_only_counted());
}

static void t_a_bad_picture_changes_nothing_and_is_counted(ctest_t *test) {
    static const malformed_edit edits[] = {{112, 4, 0}, {116, 4, 0},  {116, 4, 1000001}, {120, 4, 0}, {120, 4, 40001}, {124, 1, 0},
                                           {124, 1, 2}, {124, 1, 3},  {124, 1, 4},       {125, 1, 0}, {125, 1, 11},    {126, 1, 0},
                                           {126, 1, 2}, {126, 1, 3},  {16, 1, 1},        {47, 1, 1}};
    sets_attached good = picture_book_bench_own(1, 3, 12);
    malformed_open();
    for (size_t index = 0; index < sizeof edits / sizeof edits[0]; index++) {
        malformed_check(test, (malformed_good){&good, sizeof good, SETS_ATTACHED}, &edits[index]);
    }
}

static void t_a_picture_without_a_hash_or_a_subject_is_counted(ctest_t *test) {
    malformed_open();
    for (uint32_t index = 0; index < 3; index++) {
        sets_attached event = picture_book_bench_own(1, 3, 12);
        if (index == 0) memset(event.hash, 0, sizeof event.hash);
        if (index == 1) memset(event.small, 0, sizeof event.small);
        if (index == 2) memset(event.subject, 0, sizeof event.subject);
        picture_book_bench_attached(&event);
        CHECK(test, malformed_only_counted());
    }
}

static void t_a_bad_week_or_month_changes_nothing_and_is_counted(ctest_t *test) {
    static const malformed_edit edits[] = {{5, 1, 1},  {6, 1, 1},  {7, 1, 1},  {8, 1, 1},  {9, 1, 1},      {10, 1, 1},     {11, 1, 1},        {12, 1, 1},
                                           {13, 1, 1}, {14, 1, 1}, {15, 1, 1}, {4, 1, 0},  {4, 1, 9},      {0, 4, 10956}, {0, 4, 47482}, {0, 4, UINT32_MAX}};
    sets_span span = {.first_day = 20819, .brand = 2};
    malformed_open();
    for (uint8_t kind = 2; kind <= 3; kind++) {
        sets_attached good = picture_book_bench_own(1, 3, 12);
        good.subject_kind = kind;
        CHECK(test, sets_subject_build(kind, &span, good.subject));
        for (size_t index = 0; index < sizeof edits / sizeof edits[0]; index++) {
            malformed_check(test, (malformed_good){&good, sizeof good, SETS_ATTACHED}, &edits[index]);
        }
    }
}

static void t_a_bad_ok_changes_nothing_and_is_counted(ctest_t *test) {
    static const malformed_edit edits[] = {{0, 4, 0}, {0, 4, 1}, {0, 4, 3}, {0, 4, UINT32_MAX}, {4, 4, 0}, {8, 1, 0}, {8, 1, 2}, {8, 1, 65},
                                           {16 + 304, 1, 0}, {16 + 304, 1, 2}, {16 + 304, 1, 4}, {16 + 305, 1, 0}, {16 + 305, 1, 9},
                                           {16 + 306, 1, 0}, {16 + 306, 1, 11}};
    static unsigned char good[SETS_OK_GIVEN_BYTES + SETS_OK_RECORD_BYTES];
    static sets_ok_record record;
    sets_ok_given given = {.number = 2, .person = 7, .set_count = 1};
    record = picture_book_bench_record(1, 9);
    picture_book_bench_name(&record, 3, 11);
    memcpy(good, &given, sizeof given);
    memcpy(good + sizeof given, &record, sizeof record);
    malformed_open();
    for (size_t index = 0; index < sizeof edits / sizeof edits[0]; index++) {
        malformed_check(test, (malformed_good){good, sizeof good, SETS_OK_GIVEN}, &edits[index]);
    }
    CHECK(test, picture_book_bench_fold(SETS_OK_GIVEN, good, sizeof good - 1));
    CHECK(test, malformed_only_counted());
    CHECK(test, picture_book_bench_fold(SETS_OK_GIVEN, good, sizeof good));
    CHECK_EQ_U64(test, picture_book_bench_place(1, 3)->given.number, 2);
}

static void t_one_bad_set_spoils_the_whole_ok(ctest_t *test) {
    static sets_ok_record records[2];
    records[0] = picture_book_bench_record(1, 9);
    records[1] = picture_book_bench_record(2, 9);
    picture_book_bench_name(&records[0], 3, 11);
    picture_book_bench_name(&records[1], 3, 11);
    records[1].subject_kind = 3;
    malformed_open();
    picture_book_bench_ok(2, records, 2);
    CHECK(test, malformed_only_counted());
    CHECK_EQ_U64(test, picture_book_next_number(picture_book_bench_book()), 2);
}

static void t_a_bad_note_or_waiver_changes_nothing_and_is_counted(ctest_t *test) {
    static const malformed_edit notes[] = {{16, 4, 0}, {20, 2, 3}, {20, 2, 5}, {20, 2, 1121}, {22, 1, 0}, {22, 1, 2}, {22, 1, 4}};
    static const malformed_edit waivers[] = {{16, 4, 0}, {20, 1, 0}, {20, 1, 3}, {21, 1, 0}, {21, 1, 11}, {22, 1, 2}};
    unsigned char payload[SETS_NOTE_SET_BYTES + 4] = {0};
    sets_note_set note = {.person = 7, .text_bytes = 4, .subject_kind = 1};
    sets_size_waived waived = {.person = 7, .subject_kind = 1, .size = 3, .waived = 1};
    picture_book_bench_night(1, note.subject);
    picture_book_bench_night(1, waived.subject);
    memcpy(payload, &note, sizeof note);
    malformed_open();
    for (size_t index = 0; index < sizeof notes / sizeof notes[0]; index++) {
        malformed_check(test, (malformed_good){payload, sizeof payload, SETS_NOTE_SET}, &notes[index]);
    }
    for (size_t index = 0; index < sizeof waivers / sizeof waivers[0]; index++) {
        malformed_check(test, (malformed_good){&waived, sizeof waived, SETS_SIZE_WAIVED}, &waivers[index]);
    }
}

static void t_an_event_without_an_id_is_counted(ctest_t *test) {
    calendar_event_set event = {.end_utc = 5, .brand = 1};
    malformed_open();
    CHECK(test, picture_book_bench_fold(PICTURES_FOREIGN_CALENDAR_EVENT_SET, &event, sizeof event));
    CHECK(test, malformed_only_counted());
}

CTEST_SUITE("picture_book_malformed",
            {"a_bad_picture_changes_nothing_and_is_counted", t_a_bad_picture_changes_nothing_and_is_counted},
            {"a_picture_without_a_hash_or_a_subject_is_counted", t_a_picture_without_a_hash_or_a_subject_is_counted},
            {"a_bad_week_or_month_changes_nothing_and_is_counted", t_a_bad_week_or_month_changes_nothing_and_is_counted},
            {"a_bad_ok_changes_nothing_and_is_counted", t_a_bad_ok_changes_nothing_and_is_counted},
            {"one_bad_set_spoils_the_whole_ok", t_one_bad_set_spoils_the_whole_ok},
            {"a_bad_note_or_waiver_changes_nothing_and_is_counted", t_a_bad_note_or_waiver_changes_nothing_and_is_counted},
            {"an_event_without_an_id_is_counted", t_an_event_without_an_id_is_counted})
