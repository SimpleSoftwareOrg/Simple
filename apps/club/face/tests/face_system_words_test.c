#include <string.h>

#include "apps/club/face/tests/face_day_kit.h"
#include "apps/club/face/tests/say_kit.h"
#include "ctest/ctest.h"

static bool says(const char *said, const char *part) { return strstr(said, part) != NULL; }

static const char *said_of(const char *block_name, const char *data) {
    const screenfile_block *block = face_day_kit_read(block_name, SCREENFILE_WIDE);
    return block == NULL ? "no block" : say_kit_said(block->drawn.document, data);
}

static void t_now_says_all_is_well_only_when_both_are_known(ctest_t *test) {
    static const char *const unknown_rows[] = {
        "{\"now\":{\"rows\":[{\"id\":\"now\",\"since_at\":null,\"day_began_at\":\"2026-12-30T00:00\",\"unread_day\":null,"
        "\"unread_count\":null,\"away_ms_count\":null,\"away_most_ms_count\":null,\"open_count\":null,\"alarms\":[],\"last\":[]}]}}",
        "{\"now\":{\"rows\":[{\"id\":\"now\",\"since_at\":null,\"day_began_at\":\"2026-12-30T00:00\",\"unread_day\":null,"
        "\"unread_count\":null,\"away_ms_count\":null,\"away_most_ms_count\":null,\"open_count\":0,\"alarms\":[],\"last\":[]}]}}",
        "{\"now\":{\"rows\":[{\"id\":\"now\",\"since_at\":\"2026-12-30T10:00\",\"day_began_at\":\"2026-12-30T00:00\",\"unread_day\":null,"
        "\"unread_count\":0,\"away_ms_count\":null,\"away_most_ms_count\":null,\"open_count\":null,\"alarms\":[],\"last\":[]}]}}"};
    for (size_t index = 0; index < sizeof unknown_rows / sizeof unknown_rows[0]; index++) {
        const char *said = said_of("system_now", unknown_rows[index]);
        CHECK(test, says(said, "Not known yet") && !says(said, "All is well"));
    }
    CHECK(test, says(said_of("system_now",
                             "{\"now\":{\"rows\":[{\"id\":\"now\",\"since_at\":\"2026-12-30T10:00\",\"day_began_at\":\"2026-12-30T00:00\","
                             "\"unread_day\":null,\"unread_count\":0,\"away_ms_count\":2000,\"away_most_ms_count\":null,\"open_count\":0,"
                             "\"alarms\":[],\"last\":[]}]}}"),
                     "All is well"));
}

static void t_now_shows_needs_a_look_for_alarm_or_unread_day(ctest_t *test) {
    const char *alarm = said_of(
        "system_now",
        "{\"now\":{\"rows\":[{\"id\":\"now\",\"since_at\":\"2026-12-30T10:00\",\"day_began_at\":\"2026-12-30T00:00\",\"unread_day\":null,"
        "\"unread_count\":0,\"away_ms_count\":2000,\"away_most_ms_count\":null,\"open_count\":1,"
        "\"alarms\":[{\"id\":\"alarm0\",\"rule\":\"turn\",\"value_count\":3,\"limit_count\":3,\"subject\":null,\"thing\":null,"
        "\"fullest\":null,\"others\":null,\"began_at\":\"2026-12-30T11:00\"}],\"last\":[]}]}}");
    CHECK(test, says(alarm, "Needs a look") && !says(alarm, "All is well"));
    const char *unread = said_of(
        "system_now",
        "{\"now\":{\"rows\":[{\"id\":\"now\",\"since_at\":null,\"day_began_at\":\"2026-12-30T00:00\",\"unread_day\":\"2026-12-29\","
        "\"unread_count\":1,\"away_ms_count\":null,\"away_most_ms_count\":null,\"open_count\":null,\"alarms\":[],\"last\":[]}]}}");
    CHECK(test, says(unread, "Needs a look") && !says(unread, "All is well"));
}

static void t_room_shows_calm_text_only_after_counting(ctest_t *test) {
    const char *uncounted = said_of(
        "system_room",
        "{\"room\":{\"rows\":[{\"id\":\"room\",\"file_bytes_count\":null,\"today_bytes_count\":null,\"counted_at\":null,\"tables_count\":null}]},"
        "\"full\":{\"none\":[{\"text\":\"No table is over 60 % full.\"}],\"rows\":[]}}");
    CHECK(test, says(uncounted, "The tables have not been counted yet.") && !says(uncounted, "No table is over 60 % full."));
    const char *zero = said_of(
        "system_room",
        "{\"room\":{\"rows\":[{\"id\":\"room\",\"file_bytes_count\":0,\"today_bytes_count\":0,\"counted_at\":\"2026-12-30T10:00\",\"tables_count\":0}]},"
        "\"full\":{\"none\":[{\"text\":\"No table is over 60 % full.\"}],\"rows\":[]}}");
    CHECK(test, says(zero, "No table is over 60 % full."));
    const char *good = said_of(
        "system_room",
        "{\"room\":{\"rows\":[{\"id\":\"room\",\"file_bytes_count\":5000000,\"today_bytes_count\":1000000,\"counted_at\":\"2026-12-30T10:00\","
        "\"tables_count\":10}]},\"full\":{\"none\":[{\"text\":\"No table is over 60 % full.\"}],\"rows\":[]}}");
    CHECK(test, says(good, "No table is over 60 % full."));
}

static void t_room_shows_unknown_percent_as_dash_and_full_table(ctest_t *test) {
    const char *unknown_pct = said_of(
        "system_room",
        "{\"room\":{\"rows\":[{\"id\":\"room\",\"file_bytes_count\":5000000,\"today_bytes_count\":1000000,\"counted_at\":\"2026-12-30T10:00\","
        "\"tables_count\":0}]},\"full\":{\"none\":[],\"rows\":[{\"id\":\"table0\",\"thing\":\"posts\",\"name\":\"editorial.posts entries\","
        "\"used_count\":1,\"places_count\":10,\"percent_count\":null}]}}");
    CHECK(test, says(unknown_pct, "|-") && !says(unknown_pct, "0 %") && !says(unknown_pct, " %"));
    const char *full = said_of(
        "system_room",
        "{\"room\":{\"rows\":[{\"id\":\"room\",\"file_bytes_count\":5000000,\"today_bytes_count\":1000000,\"counted_at\":\"2026-12-30T10:00\","
        "\"tables_count\":1}]},\"full\":{\"none\":[],\"rows\":[{\"id\":\"table0\",\"thing\":\"posts\",\"name\":\"editorial.posts entries\","
        "\"used_count\":53,\"places_count\":64,\"percent_count\":83}]}}");
    CHECK(test, says(full, "83 %"));
}

static void t_outside_distinguishes_unknown_from_not_asked_yet(ctest_t *test) {
    const char *unknown = said_of(
        "system_outside",
        "{\"others\":{\"rows\":[{\"id\":\"outside\",\"hour_ms_count\":null,\"today_ms_count\":null,\"worst_ms_count\":null,"
        "\"services\":[{\"id\":\"till\",\"service\":\"till\",\"answer\":\"unknown\",\"answered_at\":null,\"silent_minutes_count\":null}]}]}}");
    CHECK_EQ_STR(test, says(unknown, "not known") && !says(unknown, "not asked yet") ? "" : unknown, "");
    const char *states = said_of(
        "system_outside",
        "{\"others\":{\"rows\":[{\"id\":\"outside\",\"hour_ms_count\":0,\"today_ms_count\":0,\"worst_ms_count\":0,"
        "\"services\":[{\"id\":\"till\",\"service\":\"till\",\"answer\":\"not_yet\",\"answered_at\":null,\"silent_minutes_count\":null},"
        "{\"id\":\"sign_in\",\"service\":\"sign_in\",\"answer\":\"answered\",\"answered_at\":\"2026-12-30T10:00\",\"silent_minutes_count\":5},"
        "{\"id\":\"website\",\"service\":\"website\",\"answer\":\"refused\",\"answered_at\":\"2026-12-30T09:00\",\"silent_minutes_count\":60},"
        "{\"id\":\"cards\",\"service\":\"cards\",\"answer\":\"late\",\"answered_at\":\"2026-12-30T08:00\",\"silent_minutes_count\":120}]}]}}");
    CHECK(test, says(states, "not asked yet") && says(states, "answered 10:00"));
    CHECK(test, says(states, "an error, last good answer 09:00") && says(states, "no good answer for 2 h"));
}

static void t_requests_with_none_today_and_growth_numbers(ctest_t *test) {
    const char *empty = said_of(
        "system_requests",
        "{\"asked\":{\"rows\":[{\"id\":\"requests\",\"day_state\":\"running\",\"today_count\":0,\"failed_count\":0,\"left_count\":0,"
        "\"by_itself_count\":0,\"by_itself_failed_count\":0,\"typical_ms_count\":null,\"most_ms_count\":null,\"days\":[],\"parts\":[]}]}}");
    CHECK(test, says(empty, "No request today yet.") && !says(empty, "None failed") && !says(empty, "Nobody left") &&
                    !says(empty, "Where the time goes"));
    const char *active = said_of(
        "system_requests",
        "{\"asked\":{\"rows\":[{\"id\":\"requests\",\"day_state\":\"running\",\"today_count\":10,\"failed_count\":0,\"left_count\":0,"
        "\"by_itself_count\":0,\"by_itself_failed_count\":0,\"typical_ms_count\":40,\"most_ms_count\":90,\"days\":[],"
        "\"parts\":[{\"id\":\"own\",\"part\":\"own\",\"share_count\":100}]}]}}");
    CHECK(test, says(active, "5 of 100 took longer. None failed.") && says(active, "Nobody left before the answer was there.") &&
                    says(active, "Where the time goes"));
    const char *growth = said_of(
        "system_now",
        "{\"now\":{\"rows\":[{\"id\":\"now\",\"since_at\":\"2026-12-30T10:00\",\"day_began_at\":\"2026-12-30T00:00\",\"unread_day\":null,"
        "\"unread_count\":0,\"away_ms_count\":2000,\"away_most_ms_count\":null,\"open_count\":1,"
        "\"alarms\":[{\"id\":\"alarm0\",\"rule\":\"growth\",\"value_count\":90000000,\"limit_count\":80000000,\"usual_count\":50000000,"
        "\"subject\":null,\"thing\":null,\"fullest\":null,\"others\":null,\"began_at\":\"2026-12-30T11:00\"}],\"last\":[]}]}}");
    CHECK(test, says(growth, "90 MB in one day, 50 MB is usual, up to 80 MB is allowed"));
}

CTEST_SUITE("face_system_words",
            {"requests_with_none_today_and_growth_numbers", t_requests_with_none_today_and_growth_numbers},
            {"now_says_all_is_well_only_when_both_are_known", t_now_says_all_is_well_only_when_both_are_known},
            {"now_shows_needs_a_look_for_alarm_or_unread_day", t_now_shows_needs_a_look_for_alarm_or_unread_day},
            {"room_shows_calm_text_only_after_counting", t_room_shows_calm_text_only_after_counting},
            {"room_shows_unknown_percent_as_dash_and_full_table", t_room_shows_unknown_percent_as_dash_and_full_table},
            {"outside_distinguishes_unknown_from_not_asked_yet", t_outside_distinguishes_unknown_from_not_asked_yet})
