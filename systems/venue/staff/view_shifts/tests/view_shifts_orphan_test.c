#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/staff/view_shifts/tests/view_shifts_bench.h"

enum { NIGHTS = 500, BOOKED = 704, EVERY = 35, ID_TEXT = 40, PLACE_BYTES = 65488, ASKED_ROWS = 40 };

enum { ANSWERS = 3 };

static const uint64_t mine_hashes[ANSWERS] = {10740874512187585908u, 8400982996992215604u, 3019427248524384561u};
static const uint64_t none_hashes[ANSWERS] = {12601627532147045543u, 11783128284482508913u, 1469598103934665603u};

static unsigned char orphan_place[PLACE_BYTES];

static uint64_t orphan_hash(const void *bytes, size_t length) {
    const unsigned char *input = bytes;
    uint64_t hash = 1469598103934665603u;
    for (size_t place = 0; place < length; place++) hash = (hash ^ input[place]) * 1099511628211u;
    return hash;
}

static bool mixed_book(void) {
    char text[ID_TEXT];
    if (!vb_scene()) return false;
    for (unsigned number = 1; number <= BOOKED; number++) {
        vb_event_spec event = {text, "2027-01-05", 22, 0, 420, "Night", VB_VELVET, 0};
        vb_row_spec row = {text, VB_DOOR, 1, STAFF_ROW_ADDED, number % EVERY == 0 ? VB_SAM : VB_KIM};
        (void)snprintf(text, sizeof text, "d1000000-0000-4000-8000-000000000%03u", number);
        if (number <= NIGHTS && !view_shifts_vb_event(&event)) return false;
        if (!vb_row(&row)) return false;
    }
    return vb_publish();
}

static uint64_t text_hash_of(uint16_t tool, uint32_t person) {
    staff_answered_shifts answered = vb_answered(tool, STAFF_OUTCOME_READ);
    bool is_error = true;
    answered.call.ticket.person = tool == STAFF_TOOL_MY_SHIFTS ? person : VB_ALEX;
    answered.person = tool == STAFF_TOOL_MY_SHIFTS ? 0 : person;
    if (vb_deliver(&answered, "", vb_local("2026-12-01", 12, 0), false) != EVTEST_OK) return 0;
    const char *text = vb_text(&is_error);
    return is_error ? 0 : orphan_hash(text, strlen(text));
}

static view_shifts_overlaps orphan_overlaps;

static uint64_t rows_hash_of(uint32_t person) {
    size_t scratch_bytes = 0;
    memset(orphan_place, 0, sizeof orphan_place);
    uint32_t bytes = 0;
    view_shifts_mine_read read = {.roster = vb_roster(), .calendar = vb_calendar(), .people = vb_people(),
                                  .now_utc = vb_local("2026-12-01", 12, 0), .person = person, .rows = ASKED_ROWS,
                                  .overlaps = &orphan_overlaps};
    read.scratch = (view_shifts_scratch *)vb_scratch(&scratch_bytes);
    if (!view_shifts_mine_collect(&read, orphan_place, sizeof orphan_place, &bytes)) return 0;
    return orphan_hash(orphan_place, bytes);
}

static bool rows_hold(const char *part) {
    size_t length = strlen(part);
    for (size_t place = 0; place + length <= sizeof orphan_place; place++) {
        if (memcmp(orphan_place + place, part, length) == 0) return true;
    }
    return false;
}

static void answers_of(uint32_t person, uint64_t hashes[ANSWERS]) {
    hashes[0] = text_hash_of(STAFF_TOOL_MY_SHIFTS, person);
    hashes[1] = text_hash_of(STAFF_TOOL_LIST_SHIFTS, person);
    hashes[2] = rows_hash_of(person);
}

static void check_answers(ctest_t *test, uint32_t person, const uint64_t expected[ANSWERS]) {
    uint64_t got[ANSWERS];
    answers_of(person, got);
    for (size_t index = 0; index < ANSWERS; index++) CHECK_EQ_U64(test, got[index], expected[index]);
}

static void t_the_three_answers_of_a_full_book_are_unchanged(ctest_t *test) {
    CHECK(test, mixed_book());
    check_answers(test, VB_SAM, mine_hashes);
}

static void t_the_three_answers_of_a_person_with_no_shift_are_unchanged(ctest_t *test) {
    CHECK(test, mixed_book());
    check_answers(test, VB_JO, none_hashes);
}

static void t_a_person_keeps_their_own_orphaned_shift(ctest_t *test) {
    staff_answered_shifts mine = vb_answered(STAFF_TOOL_MY_SHIFTS, STAFF_OUTCOME_READ);
    vb_row_spec kept = {VB_FRI, VB_BARMAN, 1, 0, VB_SAM};
    vb_row_spec gone = {VB_FRI2, VB_BARMAN, 1, 0, VB_SAM};
    mine.call.ticket.person = VB_SAM;
    CHECK(test, vb_scene() && vb_row(&kept) && vb_row(&gone) && vb_drop_event(VB_FRI2) && vb_publish());
    CHECK(test, vb_contains(&mine, "1 more on events no longer in the calendar:\n"));
    CHECK(test, vb_contains(&mine, "(removed from the calendar) | event 7e1d2c3b-4a59-4687-9a6b-5c4d3e2f1a10"));
    CHECK(test, rows_hash_of(VB_SAM) != 0);
    CHECK(test, rows_hold("(removed from the calendar)"));
}

CTEST_SUITE("view_shifts_orphan",
            {"the_three_answers_of_a_full_book_are_unchanged", t_the_three_answers_of_a_full_book_are_unchanged},
            {"the_three_answers_of_a_person_with_no_shift_are_unchanged",
             t_the_three_answers_of_a_person_with_no_shift_are_unchanged},
            {"a_person_keeps_their_own_orphaned_shift", t_a_person_keeps_their_own_orphaned_shift})
