#include <string.h>

#include "apps/club/face/tests/face_day_kit.h"
#include "ctest/ctest.h"

enum { TEST_CLEAN_UP_MINUTES = 120, TEST_SHORT_HOURS = 9 };

static const char test_still[] = "\"day_words\":\"Still running, until 09:00\"";

static face_day_kit *test_at_eight(const char *block) {
    face_day_kit *kit = face_day_kit_begin(block);
    kit->ask.now_utc = face_day_stage_utc("2027-01-15", 8);
    return kit;
}

static bool test_before(const char *first, const char *second) {
    const char *one = strstr(face_day_kit_lines(), first);
    const char *other = strstr(face_day_kit_lines(), second);
    return one != NULL && other != NULL && one < other;
}

static void t_a_shift_that_still_runs_is_the_first_of_my_shifts(ctest_t *test) {
    for (uint32_t index = 0; index < DAY_KIT_WIDTHS; index++) {
        face_day_kit *kit = test_at_eight("my_shifts");
        kit->ask.wide = face_day_kit_widths[index];
        CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
        CHECK_EQ_U64(test, face_day_kit_count(test_still), 1);
        CHECK(test, test_before(test_still, "\"title\":\"Lantern Night\""));
        CHECK(test, face_day_kit_says("\"title\":\"Paper Moon\"") && face_day_kit_says("22:00 to 09:00"));
        CHECK(test, face_day_kit_says("\"to\":\"/night/2027-01-14\""));
    }
}

static void t_a_shift_is_marked_only_while_it_runs_after_seven(ctest_t *test) {
    face_day_kit *kit = test_at_eight("my_shifts");
    kit->ask.now_utc = face_day_stage_utc("2027-01-15", 6);
    CHECK(test, face_day_kit_run(kit) && face_day_kit_says("Paper Moon") && !face_day_kit_says("Still running"));
    kit->ask.now_utc = face_day_stage_utc("2027-01-15", 7);
    CHECK(test, face_day_kit_run(kit) && face_day_kit_says(test_still));
    kit->ask.now_utc = face_day_stage_utc("2027-01-15", 9);
    CHECK(test, face_day_kit_run(kit) && !face_day_kit_says("Paper Moon") && !face_day_kit_says("Still running"));
}

static void t_a_page_with_tonight_tells_the_running_shift_once(ctest_t *test) {
    face_day_kit *kit = test_at_eight("tonight");
    face_day_kit_block(kit, "my_shifts");
    kit->tonight_drawn = true;
    CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
    CHECK_EQ_U64(test, face_day_kit_count("Paper Moon"), 1);
    CHECK_EQ_U64(test, face_day_kit_count("Still running, since 22:00 until 09:00"), 1);
    CHECK_EQ_U64(test, face_day_kit_count("22:00 to 09:00"), 1);
    CHECK(test, !face_day_kit_says(test_still));
}

static void t_what_tonight_does_not_tell_stands_in_my_shifts(ctest_t *test) {
    face_day_kit *kit = test_at_eight("tonight");
    face_day_kit_block(kit, "my_shifts");
    kit->tonight_drawn = true;
    face_day_stage_cancel(STAGE_YESTERDAY);
    CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
    CHECK(test, face_day_kit_says(test_still) && face_day_kit_says("Paper Moon (cancelled)"));
    kit = test_at_eight("tonight");
    face_day_kit_block(kit, "my_shifts");
    kit->tonight_drawn = true;
    face_day_stage_move(STAGE_YESTERDAY, "2027-01-14", 22, TEST_SHORT_HOURS);
    face_day_stage_work_until(STAGE_YESTERDAY, TEST_CLEAN_UP_MINUTES);
    CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
    CHECK(test, face_day_kit_says(test_still) && !face_day_kit_says("Still running, since"));
}

static void t_nobody_sees_the_running_shift_of_another(ctest_t *test) {
    face_day_kit *kit = test_at_eight("my_shifts");
    kit->person = (may_person){.person = STAGE_BORIS, .flags = MAY_IS_ACTIVE};
    CHECK(test, face_day_kit_run(kit));
    CHECK(test, !face_day_kit_says("Paper Moon") && !face_day_kit_says("Still running"));
}

CTEST_SUITE("face_day_running", {"a_shift_that_still_runs_is_the_first_of_my_shifts", t_a_shift_that_still_runs_is_the_first_of_my_shifts},
            {"a_shift_is_marked_only_while_it_runs_after_seven", t_a_shift_is_marked_only_while_it_runs_after_seven},
            {"a_page_with_tonight_tells_the_running_shift_once", t_a_page_with_tonight_tells_the_running_shift_once},
            {"what_tonight_does_not_tell_stands_in_my_shifts", t_what_tonight_does_not_tell_stands_in_my_shifts},
            {"nobody_sees_the_running_shift_of_another", t_nobody_sees_the_running_shift_of_another})
