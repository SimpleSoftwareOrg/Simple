#include <stdlib.h>
#include <string.h>

#include "apps/club/face/tests/face_day_kit.h"
#include "ctest/ctest.h"

enum { SHIFTS_NOW_OFFSET = 20 * 60, SHIFTS_EXTRA = 28, SHIFTS_THIRTY_EXTRA = 27, SHIFTS_CUT_EXTRA = 42 };

enum { SHIFTS_NAMED = 3, SHIFTS_TEXT_BYTES = 32768, SHIFTS_DECIMAL = 10, SHIFTS_ROW_BYTES = 1024 };

static char shifts_kept[SHIFTS_TEXT_BYTES];

static face_day_kit *shifts_kit_now(const char *block) {
    face_day_kit *kit = face_day_kit_begin(block);
    kit->ask.now_utc = face_day_stage_utc("2027-01-16", 19) + SHIFTS_NOW_OFFSET;
    kit->night = core_str_from_cstr("2027-01-16");
    return kit;
}

static void shifts_clear_event(face_day_kit *kit, uint32_t event) {
    memset(&kit->stage->roster.event[event], 0, sizeof kit->stage->roster.event[event]);
}

static void shifts_keep_only(face_day_kit *kit, uint32_t first, uint32_t second) {
    for (uint32_t event = 0; event < STAGE_EVENTS; event++) {
        if (event != first && event != second) shifts_clear_event(kit, event);
    }
}

static bool shifts_before(const char *first, const char *second) {
    const char *left = strstr(face_day_kit_lines(), first);
    const char *right = strstr(face_day_kit_lines(), second);
    return left != NULL && right != NULL && left < right;
}

static uint64_t shifts_shown_and_told(void) {
    static const char told[] = "\"id\":\"b1.shifts\",\"words\":\"Show ";
    const char *more = strstr(face_day_kit_lines(), told);
    return face_day_kit_count("\"event_title\":\"") + (more == NULL ? 0 : strtoull(more + sizeof told - 1, NULL, SHIFTS_DECIMAL));
}

static bool shifts_keep_text(void) {
    size_t length = strlen(face_day_kit_lines());
    if (length >= sizeof shifts_kept) return false;
    memcpy(shifts_kept, face_day_kit_lines(), length + 1);
    return true;
}

static const char *shifts_row_named(const char *text, const char *title, char row[SHIFTS_ROW_BYTES]) {
    const char *start = strstr(text, title);
    const char *end = start == NULL ? NULL : strchr(start, '}');
    row[0] = 0;
    if (end == NULL) return row;
    while (start > text && *start != '{') start--;
    if (end - start >= SHIFTS_ROW_BYTES) return row;
    memcpy(row, start, (size_t)(end - start));
    row[end - start] = 0;
    return row;
}

static void shifts_check_row(ctest_t *test, const char *title) {
    static char before[SHIFTS_ROW_BYTES];
    static char now[SHIFTS_ROW_BYTES];
    CHECK(test, shifts_row_named(shifts_kept, title, before)[0] == '{');
    CHECK_EQ_STR(test, shifts_row_named(face_day_kit_lines(), title, now), before);
}

static bool shifts_lead_is(const char *title) {
    static const char name[] = "\"event_title\":\"";
    const char *lead = strstr(face_day_kit_lines(), "\"leads\":true");
    const char *last = NULL;
    for (const char *next = strstr(face_day_kit_lines(), name); lead != NULL && next != NULL && next < lead; next = strstr(next + 1, name)) last = next;
    if (last == NULL || strstr(lead + 1, "\"leads\":true") != NULL) return false;
    last += sizeof name - 1;
    return strncmp(last, title, strlen(title)) == 0 && last[strlen(title)] == '"';
}

static void t_the_next_shift_leads_and_stands_once(ctest_t *test) {
    face_day_kit *kit = shifts_kit_now("my_shifts");
    kit->nights = 31;
    face_day_stage_nights(2);
    CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
    CHECK_EQ_U64(test, face_day_kit_count("\"event_title\":\"Velvet Hour\""), 1);
    CHECK_EQ_U64(test, face_day_kit_count("\"event_title\":\"Quiet Garden\""), 1);
    CHECK_EQ_U64(test, face_day_kit_count("\"event_title\":\"Glass Harbour\""), 1);
    CHECK_EQ_U64(test, face_day_kit_count("\"event_title\":\"Open Table\""), 2);
    CHECK_EQ_U64(test, face_day_kit_count("\"Next shift\""), 1);
    CHECK_EQ_U64(test, face_day_kit_count("### Later shifts"), 1);
    CHECK(test, shifts_lead_is("Velvet Hour") && shifts_before("\"leads\":true", "\"leads\":false"));
    CHECK(test, shifts_before("\"event_title\":\"Velvet Hour\"", "\"event_title\":\"Quiet Garden\""));
}

static void t_one_shift_has_no_later_card(ctest_t *test) {
    face_day_kit *kit = shifts_kit_now("my_shifts");
    shifts_keep_only(kit, STAGE_IN_A_WEEK, STAGE_IN_A_WEEK);
    CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
    CHECK_EQ_U64(test, face_day_kit_count("\"leads\":true"), 1);
    CHECK_EQ_U64(test, face_day_kit_count("\"leads\":false"), 0);
    CHECK_EQ_U64(test, face_day_kit_count("\"event_title\":\"Glass Harbour\""), 1);
}

static void t_a_cancelled_first_shift_does_not_lead(ctest_t *test) {
    face_day_kit *kit = shifts_kit_now("my_shifts");
    shifts_keep_only(kit, STAGE_TODAY, STAGE_TOMORROW);
    face_day_stage_move(STAGE_TODAY, "2027-01-21", 21, 6);
    face_day_stage_cancel(STAGE_TODAY);
    face_day_stage_move(STAGE_TOMORROW, "2027-01-22", 21, 6);
    CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
    CHECK(test, shifts_lead_is("Velvet Hour") && face_day_kit_says("\"event_title\":\"Lantern Night\""));
    CHECK_EQ_U64(test, face_day_kit_count("\"state\":\"cancelled\""), 1);
    CHECK_EQ_U64(test, face_day_kit_count("This event is cancelled."), 1);
    CHECK_EQ_U64(test, face_day_kit_count("\"juiTone\":\"error\""), 1);
    CHECK_EQ_U64(test, face_day_kit_count("\"leads\":false"), 1);
}

static void t_shifts_in_any_order_stand_by_day_and_once(ctest_t *test) {
    face_day_kit *kit = shifts_kit_now("my_shifts");
    shifts_clear_event(kit, STAGE_YESTERDAY);
    face_day_stage_move(STAGE_TODAY, "2027-01-28", 21, 6);
    face_day_stage_move(STAGE_TOMORROW, "2027-01-21", 21, 6);
    face_day_stage_move(STAGE_TOMORROW_LATE, "2027-01-25", 21, 6);
    face_day_stage_move(STAGE_IN_A_WEEK, "2027-01-19", 21, 6);
    face_day_stage_cancel(STAGE_IN_A_WEEK);
    CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
    CHECK(test, shifts_lead_is("Velvet Hour") && shifts_before("Glass Harbour", "Velvet Hour"));
    CHECK(test, shifts_before("Velvet Hour", "Quiet Garden") && shifts_before("Quiet Garden", "Lantern Night"));
    CHECK_EQ_U64(test, face_day_kit_count("\"event_title\":\""), 4);
    CHECK_EQ_U64(test, face_day_kit_count("\"leads\":false"), 3);
}

static void t_an_event_removed_and_back_changes_only_its_row(ctest_t *test) {
    face_day_kit *kit = shifts_kit_now("my_shifts");
    const venue_calendar_entry event = kit->stage->calendar.events[STAGE_IN_A_WEEK];
    CHECK(test, face_day_kit_run(kit) && shifts_keep_text());
    face_day_stage_remove(STAGE_IN_A_WEEK);
    CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
    CHECK(test, face_day_kit_count("\"state\":\"gone\"") == 1 && !face_day_kit_says("Glass Harbour"));
    shifts_check_row(test, "\"event_title\":\"Velvet Hour\"");
    shifts_check_row(test, "\"event_title\":\"Quiet Garden\"");
    kit->stage->calendar.events[STAGE_IN_A_WEEK] = event;
    CHECK(test, face_day_kit_run(kit));
    CHECK_EQ_STR(test, face_day_kit_lines(), shifts_kept);
}

static void t_a_shift_without_its_event_is_a_row_without_a_press(ctest_t *test) {
    face_day_kit *kit = shifts_kit_now("my_shifts");
    shifts_keep_only(kit, STAGE_TOMORROW, STAGE_IN_A_WEEK);
    face_day_stage_remove(STAGE_TOMORROW);
    CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
    CHECK_EQ_U64(test, face_day_kit_count("\"event_title\":\"Glass Harbour\""), 1);
    CHECK_EQ_U64(test, face_day_kit_count("\"state\":\"gone\""), 1);
    CHECK_EQ_U64(test, face_day_kit_count("\"to_night\":null"), 1);
    CHECK_EQ_U64(test, face_day_kit_count("\"to_night\":\"/night/"), 1);
    CHECK(test, face_day_kit_says("This event is no longer in the calendar. Ask who plans the shifts."));
}

static void t_what_the_document_compares_is_always_known(ctest_t *test) {
    face_day_kit *kit = shifts_kit_now("my_shifts");
    face_day_stage_cancel(STAGE_TOMORROW);
    face_day_stage_remove(STAGE_TOMORROW_LATE);
    face_day_stage_remove(STAGE_IN_A_WEEK);
    face_day_stage_forget_night(STAGE_IN_A_WEEK);
    CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
    CHECK_EQ_U64(test, face_day_kit_count("\"state\":\"gone\""), 2);
    CHECK(test, !face_day_kit_says("\"state\":null") && !face_day_kit_says("\"leads\":null") && !face_day_kit_says("\"near\":null"));
}

static void t_only_cancelled_shifts_have_no_lead(ctest_t *test) {
    face_day_kit *kit = shifts_kit_now("my_shifts");
    shifts_keep_only(kit, STAGE_TOMORROW, STAGE_IN_A_WEEK);
    face_day_stage_cancel(STAGE_TOMORROW);
    face_day_stage_cancel(STAGE_IN_A_WEEK);
    CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
    CHECK_EQ_U64(test, face_day_kit_count("\"leads\":true"), 0);
    CHECK_EQ_U64(test, face_day_kit_count("\"leads\":false"), 2);
    CHECK_EQ_U64(test, face_day_kit_count("\"state\":\"cancelled\""), 2);
}

static void t_no_shift_is_said_once(ctest_t *test) {
    face_day_kit *kit = shifts_kit_now("my_shifts");
    memset(kit->stage->roster.event, 0, sizeof kit->stage->roster.event);
    CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
    CHECK_EQ_U64(test, face_day_kit_count("No shift in the next 14 days."), 1);
    CHECK_EQ_U64(test, face_day_kit_count("\"leads\":true"), 0);
    CHECK_EQ_U64(test, face_day_kit_count("\"leads\":false"), 0);
    CHECK_EQ_U64(test, face_day_kit_count("juiSize"), 1);
    CHECK_EQ_U64(test, face_day_kit_count("Some shifts may be missing."), 1);
}

static void t_a_failed_read_is_not_no_shift(ctest_t *test) {
    face_day_kit *kit = shifts_kit_now("my_shifts");
    kit->stage->without = "staff.roster";
    CHECK(test, face_day_kit_run(kit));
    CHECK_EQ_U64(test, face_day_kit_count("Your shifts could not be read just now."), 1);
    CHECK_EQ_U64(test, face_day_kit_count("No shift in"), 0);
}

static void t_more_than_the_read_gave_is_said(ctest_t *test) {
    face_day_kit *kit = shifts_kit_now("my_shifts");
    kit->nights = 31;
    face_day_stage_nights(SHIFTS_EXTRA);
    CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
    CHECK(test, face_day_kit_count("Open Table") >= 14 && face_day_kit_count("Open Table") <= SHIFTS_NAMED + SHIFTS_EXTRA);
    CHECK_EQ_U64(test, shifts_shown_and_told(), SHIFTS_NAMED + SHIFTS_EXTRA);
    CHECK_EQ_U64(test, face_day_kit_count("\"componentId\":\"_more\""), 1);
    CHECK_EQ_U64(test, face_day_kit_count("\"componentId\":\"_place\""), 1);
    CHECK_EQ_U64(test, face_day_kit_count("Some shifts may be missing."), 1);
}

static void t_thirty_shifts_in_thirty_one_days_all_stand_on_a_phone(ctest_t *test) {
    face_day_kit *kit = shifts_kit_now("my_shifts");
    kit->ask.wide = 390;
    kit->nights = 31;
    face_day_stage_nights(SHIFTS_THIRTY_EXTRA);
    CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
    CHECK_EQ_U64(test, face_day_kit_count("\"event_title\":\"Velvet Hour\""), 1);
    CHECK_EQ_U64(test, face_day_kit_count("\"event_title\":\"Quiet Garden\""), 1);
    CHECK_EQ_U64(test, face_day_kit_count("\"event_title\":\"Glass Harbour\""), 1);
    CHECK_EQ_U64(test, face_day_kit_count("\"event_title\":\"Open Table\""), SHIFTS_THIRTY_EXTRA);
    CHECK_EQ_U64(test, shifts_shown_and_told(), SHIFTS_NAMED + SHIFTS_THIRTY_EXTRA);
    CHECK_EQ_U64(test, face_day_kit_count("Some shifts may be missing."), 1);
}

static void t_a_cut_source_does_not_look_whole(ctest_t *test) {
    face_day_kit *kit = shifts_kit_now("my_shifts");
    kit->ask.wide = 390;
    kit->nights = 31;
    face_day_stage_nights(SHIFTS_CUT_EXTRA);
    for (uint32_t extra = 30; extra < SHIFTS_CUT_EXTRA; extra++) {
        face_day_stage_move(STAGE_EVENTS + extra, "2027-02-01", 22, 6);
    }
    CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
    CHECK_EQ_U64(test, face_day_kit_count("\"more\":[]"), 0);
    CHECK_EQ_U64(test, shifts_shown_and_told(), SHIFTS_NAMED + SHIFTS_CUT_EXTRA);
    CHECK_EQ_U64(test, face_day_kit_count("Some shifts may be missing."), 1);
}

static void t_tonight_still_shows_its_shift(ctest_t *test) {
    face_day_kit *kit = shifts_kit_now("tonight");
    face_day_kit_block(kit, "my_shifts");
    kit->tonight_drawn = true;
    CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
    CHECK_EQ_U64(test, face_day_kit_count("\"what\":\"event\",\"title\":\"Velvet Hour\""), 1);
    CHECK_EQ_U64(test, face_day_kit_count("\"event_title\":\"Velvet Hour\""), 0);
    CHECK_EQ_U64(test, face_day_kit_count("\"event_title\":\"Glass Harbour\""), 1);
    kit = shifts_kit_now("my_shifts");
    kit->nights = 7;
    CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
    CHECK_EQ_U64(test, face_day_kit_count("\"event_title\":\"Velvet Hour\""), 1);
    CHECK_EQ_U64(test, face_day_kit_count("\"event_title\":\"Glass Harbour\""), 1);
}

typedef struct shifts_role_case {
    may_person person;
    const char *wants;
    const char *hides;
} shifts_role_case;

static void shifts_check_role(ctest_t *test, uint32_t wide, const shifts_role_case *role) {
    face_day_kit *kit = shifts_kit_now("my_shifts");
    kit->ask.wide = wide;
    kit->person = role->person;
    CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
    CHECK(test, face_day_kit_says(role->wants));
    CHECK(test, role->hides == NULL || !face_day_kit_says(role->hides));
}

static void t_roles_at_both_widths_see_no_more_than_today(ctest_t *test) {
    static const uint32_t widths[2] = {390, 1200};
    static const shifts_role_case cases[4] = {
        {{.person = STAGE_ANNA, .flags = MAY_IS_ACTIVE | MAY_IS_OWNER}, "\"position_name\":\"Bar\"", "\"position_name\":\"Door\""},
        {{.person = STAGE_ANNA, .flags = MAY_IS_ACTIVE}, "\"position_name\":\"Bar\"", "\"position_name\":\"Door\""},
        {{.person = STAGE_BORIS, .flags = MAY_IS_ACTIVE}, "\"position_name\":\"Door\"", "\"position_name\":\"Bar\""},
        {{.person = STAGE_BORIS + 1, .flags = MAY_IS_ACTIVE}, "No shift in the next 14 days.", "\"position_name\":"},
    };
    for (uint32_t index = 0; index < 2; index++) {
        for (uint32_t item = 0; item < 4; item++) shifts_check_role(test, widths[index], &cases[item]);
    }
}

CTEST_SUITE("face_day_shifts",
            {"the_next_shift_leads_and_stands_once", t_the_next_shift_leads_and_stands_once},
            {"one_shift_has_no_later_card", t_one_shift_has_no_later_card},
            {"a_cancelled_first_shift_does_not_lead", t_a_cancelled_first_shift_does_not_lead},
            {"shifts_in_any_order_stand_by_day_and_once", t_shifts_in_any_order_stand_by_day_and_once},
            {"an_event_removed_and_back_changes_only_its_row", t_an_event_removed_and_back_changes_only_its_row},
            {"a_shift_without_its_event_is_a_row_without_a_press", t_a_shift_without_its_event_is_a_row_without_a_press},
            {"what_the_document_compares_is_always_known", t_what_the_document_compares_is_always_known},
            {"only_cancelled_shifts_have_no_lead", t_only_cancelled_shifts_have_no_lead},
            {"no_shift_is_said_once", t_no_shift_is_said_once},
            {"a_failed_read_is_not_no_shift", t_a_failed_read_is_not_no_shift},
            {"more_than_the_read_gave_is_said", t_more_than_the_read_gave_is_said},
            {"thirty_shifts_in_thirty_one_days_all_stand_on_a_phone", t_thirty_shifts_in_thirty_one_days_all_stand_on_a_phone},
            {"a_cut_source_does_not_look_whole", t_a_cut_source_does_not_look_whole},
            {"tonight_still_shows_its_shift", t_tonight_still_shows_its_shift},
            {"roles_at_both_widths_see_no_more_than_today", t_roles_at_both_widths_see_no_more_than_today})
