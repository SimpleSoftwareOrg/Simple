#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/view_shifts/tests/view_shifts_bench.h"

enum { STEPS_PLACE_BYTES = 65488, STEPS_ID_TEXT = 40, STEPS_CALENDAR = 500, STEPS_DATES = 6 };

static unsigned char steps_place[STEPS_PLACE_BYTES];
static view_shifts_overlaps steps_overlaps;

static bool steps_book(unsigned booked, unsigned every) {
    static const char *const dates[STEPS_DATES] = {"2027-01-05", "2027-01-06", "2027-01-07",
                                                   "2027-01-08", "2027-01-09", "2027-01-10"};
    char text[STEPS_ID_TEXT];
    if (!vb_scene()) return false;
    for (unsigned number = 1; number <= booked; number++) {
        vb_event_spec event = {text, dates[number % STEPS_DATES], 22, 0, 420, "Night", VB_VELVET, 1};
        vb_row_spec row = {text, VB_DOOR, 1, STAFF_ROW_ADDED, number % every == 0 ? VB_SAM : VB_KIM};
        (void)snprintf(text, sizeof text, "d1000000-0000-4000-8000-000000000%03u", number);
        if (number <= STEPS_CALENDAR && !view_shifts_vb_event(&event)) return false;
        if (!vb_row(&row)) return false;
    }
    return vb_publish();
}

static const view_shifts_scratch *steps_read(view_shifts_overlaps *overlaps, uint32_t *bytes) {
    size_t scratch_bytes = 0;
    view_shifts_mine_read read = {.roster = vb_roster(), .calendar = vb_calendar(), .people = vb_people(),
                                  .person = VB_SAM, .rows = ROWS_PAGE_ROWS, .overlaps = overlaps};
    read.now_utc = vb_local("2026-12-01", 12, 0);
    read.scratch = (view_shifts_scratch *)vb_scratch(&scratch_bytes);
    if (!view_shifts_mine_collect(&read, steps_place, sizeof steps_place, bytes)) return NULL;
    return read.scratch;
}

static void steps_of_the_live_read(ctest_t *test) {
    uint32_t bytes = 0;
    const view_shifts_scratch *taken = steps_read(NULL, &bytes);
    CHECK(test, taken != NULL && bytes > 0);
    CHECK_EQ_U64(test, taken->walks, 2);
    CHECK_EQ_U64(test, taken->compared, 0);
}

static void steps_of_a_look_that_asks(ctest_t *test, uint64_t shown) {
    uint32_t bytes = 0;
    const view_shifts_scratch *taken = steps_read(&steps_overlaps, &bytes);
    CHECK(test, taken != NULL && bytes > 0);
    CHECK_EQ_U64(test, taken->walks, 3);
    CHECK(test, taken->compared > 0 && taken->compared <= shown * steps_overlaps.count);
}

static void t_704_shifts_of_one_person(ctest_t *test) {
    CHECK(test, steps_book(704, 1));
    steps_of_the_live_read(test);
    steps_of_a_look_that_asks(test, ROWS_PAGE_ROWS);
}

static void t_50_shifts_of_300(ctest_t *test) {
    CHECK(test, steps_book(300, 6));
    steps_of_the_live_read(test);
    steps_of_a_look_that_asks(test, ROWS_PAGE_ROWS);
}

static void t_30_shifts_of_60(ctest_t *test) {
    CHECK(test, steps_book(60, 2));
    steps_of_the_live_read(test);
    steps_of_a_look_that_asks(test, 30);
}

static bool steps_bytes_hold(uint32_t bytes, const char *part) {
    size_t length = strlen(part);
    for (size_t place = 0; place + length <= bytes; place++) {
        if (memcmp(steps_place + place, part, length) == 0) return true;
    }
    return false;
}

static void t_only_a_look_that_asks_is_told_of_an_overlap(ctest_t *test) {
    uint32_t bytes = 0;
    CHECK(test, steps_book(60, 2));
    CHECK(test, steps_read(NULL, &bytes) != NULL && !steps_bytes_hold(bytes, "Overlaps Night, until 05:00."));
    CHECK(test, steps_read(&steps_overlaps, &bytes) != NULL && steps_bytes_hold(bytes, "Overlaps Night, until 05:00."));
}

static void t_no_label_is_a_word_of_the_program(ctest_t *test) {
    CHECK(test, view_shifts_mine_table.column_count > 0);
    for (uint16_t index = 0; index < view_shifts_mine_table.column_count; index++) {
        const char *label = view_shifts_mine_table.columns[index].label;
        CHECK(test, strstr(label, "Id") == NULL && strstr(label, " id") == NULL && strstr(label, "words") == NULL);
    }
}

CTEST_SUITE("view_shifts_mine_steps", {"704_shifts_of_one_person", t_704_shifts_of_one_person},
            {"50_shifts_of_300", t_50_shifts_of_300}, {"30_shifts_of_60", t_30_shifts_of_60},
            {"only_a_look_that_asks_is_told_of_an_overlap", t_only_a_look_that_asks_is_told_of_an_overlap},
            {"no_label_is_a_word_of_the_program", t_no_label_is_a_word_of_the_program})
