#include <stdbool.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/calendar/calendar_view/tests/calendar_view_rows_kit.h"

enum { COMING_ROWS = 50, COMING_HOUR = 3600 };

static calendar_view_kit_reply coming_reply;
static _Alignas(16) calendar_view_scratch coming_scratch;

static uint32_t coming_count_in(const char *text, const char *needle) {
    uint32_t found = 0;
    size_t length = strlen(needle);
    for (const char *place = strstr(text, needle); place != NULL; place = strstr(place + length, needle)) found++;
    return found;
}

static const char *coming_read_at(const char *now_text, uint8_t rows, uint32_t before) {
    calendar_view_upcoming_read read = {.calendar = vb_staged(),
                                        .scratch = &coming_scratch,
                                        .now_utc = calendar_view_kit_local(now_text),
                                        .rows = rows,
                                        .before = before};
    if (calendar_view_vb_publish() != EVTEST_OK) return "not published";
    if (!calendar_view_upcoming_collect(&read, coming_reply.place, sizeof coming_reply.place, &coming_reply.bytes)) {
        return "not collected";
    }
    return calendar_view_kit_written(&coming_reply, &calendar_view_upcoming_table);
}

static bool coming_add(unsigned number, const char *start_text, const char *end_text, const char *name) {
    return vb_published(number, calendar_view_kit_local(start_text), calendar_view_kit_local(end_text), name);
}

static bool coming_four_across_weeks(void) {
    return vb_standard() && coming_add(1, "2027-01-15 21:30:00", "2027-01-16 03:00:00", "Masks") &&
           coming_add(2, "2027-01-16 21:30:00", "2027-01-17 03:00:00", "Velvet") &&
           coming_add(3, "2027-01-18 21:30:00", "2027-01-19 03:00:00", "Lanterns") &&
           coming_add(4, "2027-02-05 21:30:00", "2027-02-06 03:00:00", "First Light");
}

static void t_groups_start_once_each_and_day_short_never_says_tomorrow(ctest_t *test) {
    CHECK(test, coming_four_across_weeks());
    const char *shown = coming_read_at("2027-01-15 12:00:00", COMING_ROWS, 0);
    CHECK_EQ_U64(test, coming_count_in(shown, "\"begins_this\":[{\"text\":\"This week\"}],\"begins_next\":[],\"begins_later\":[]"), 1);
    CHECK_EQ_U64(test, coming_count_in(shown, "\"begins_this\":[],\"begins_next\":[{\"text\":\"Next week\"}],\"begins_later\":[]"), 1);
    CHECK_EQ_U64(test, coming_count_in(shown, "\"begins_this\":[],\"begins_next\":[],\"begins_later\":[{\"text\":\"Later\"}]"), 1);
    CHECK_EQ_U64(test, coming_count_in(shown, "\"begins_this\":[],\"begins_next\":[],\"begins_later\":[]"), 1);
    CHECK(test, calendar_view_kit_holds(shown, "\"day_short\":\"Tonight\""));
    CHECK(test, calendar_view_kit_holds(shown, "\"day_short\":\"Sat 16\""));
    CHECK(test, calendar_view_kit_holds(shown, "\"day_short\":\"Mon 18\""));
    CHECK(test, calendar_view_kit_holds(shown, "\"day_short\":\"Fri 5 Feb\""));
    CHECK(test, !calendar_view_kit_holds(shown, "\"day_short\":\"Tomorrow\""));
}

static void t_a_page_in_the_middle_of_a_group_names_its_group_again(ctest_t *test) {
    CHECK(test, coming_four_across_weeks());
    const char *shown = coming_read_at("2027-01-15 12:00:00", 2, 1);
    CHECK(test, calendar_view_kit_holds(shown, "\"title\":\"Velvet\""));
    CHECK_EQ_U64(test, coming_count_in(shown, "\"begins_this\":[{\"text\":\"This week\"}],\"begins_next\":[],\"begins_later\":[]"), 1);
    CHECK_EQ_U64(test, coming_count_in(shown, "\"begins_this\":[],\"begins_next\":[{\"text\":\"Next week\"}],\"begins_later\":[]"), 1);
    CHECK_EQ_U64(test, coming_count_in(shown, "\"begins_this\":[],\"begins_next\":[],\"begins_later\":[{\"text\":\"Later\"}]"), 0);
}

static void t_one_event_and_no_events_give_matching_begins(ctest_t *test) {
    CHECK(test, vb_standard());
    CHECK_EQ_STR(test, coming_read_at("2027-01-15 12:00:00", COMING_ROWS, 0), "[]");
    CHECK(test, coming_add(1, "2027-01-18 21:30:00", "2027-01-19 03:00:00", "Alone"));
    const char *shown = coming_read_at("2027-01-15 12:00:00", COMING_ROWS, 0);
    CHECK_EQ_U64(test, coming_count_in(shown, "\"begins_this\":[],\"begins_next\":[{\"text\":\"Next week\"}],\"begins_later\":[]"), 1);
    CHECK_EQ_U64(test, coming_count_in(shown, "\"begins_this\":[],\"begins_next\":[],\"begins_later\":[]"), 0);
}

static bool coming_add_two(const char *first_start, const char *first_end,
                           const char *second_start, const char *second_end) {
    if (!vb_standard()) return false;
    if (!coming_add(1, first_start, first_end, "First")) return false;
    return coming_add(2, second_start, second_end, "Second");
}

static void t_shown_day_on_monday_and_sunday_changes_at_seven(ctest_t *test) {
    CHECK(test, vb_standard());
    CHECK(test, coming_add(1, "2027-01-18 21:30:00", "2027-01-19 03:00:00", "Monday"));
    const char *before = coming_read_at("2027-01-18 06:59:59", COMING_ROWS, 0);
    CHECK(test, calendar_view_kit_holds(before, "\"begins_this\":[],\"begins_next\":[{\"text\":\"Next week\"}],\"begins_later\":[]"));
    CHECK(test, calendar_view_kit_holds(before, "\"day_short\":\"Mon 18\""));
    const char *after = coming_read_at("2027-01-18 07:00:00", COMING_ROWS, 0);
    CHECK(test, calendar_view_kit_holds(after, "\"begins_this\":[{\"text\":\"This week\"}],\"begins_next\":[],\"begins_later\":[]"));
    CHECK(test, calendar_view_kit_holds(after, "\"day_short\":\"Tonight\""));
    const char *sunday = coming_read_at("2027-01-17 12:00:00", COMING_ROWS, 0);
    CHECK(test, calendar_view_kit_holds(sunday, "\"begins_this\":[],\"begins_next\":[{\"text\":\"Next week\"}],\"begins_later\":[]"));
    CHECK(test, calendar_view_kit_holds(sunday, "\"day_short\":\"Mon 18\""));
}

static void t_weeks_over_new_year(ctest_t *test) {
    CHECK(test, coming_add_two("2027-01-03 22:00:00", "2027-01-04 03:00:00",
                               "2027-01-04 22:00:00", "2027-01-05 03:00:00"));
    const char *new_year = coming_read_at("2026-12-31 12:00:00", COMING_ROWS, 0);
    CHECK(test, calendar_view_kit_holds(new_year, "\"day_short\":\"Sun 3\""));
    CHECK(test, calendar_view_kit_holds(new_year, "\"begins_this\":[{\"text\":\"This week\"}],\"begins_next\":[],\"begins_later\":[]"));
    CHECK(test, calendar_view_kit_holds(new_year, "\"day_short\":\"Mon 4\""));
    CHECK(test, calendar_view_kit_holds(new_year, "\"begins_this\":[],\"begins_next\":[{\"text\":\"Next week\"}],\"begins_later\":[]"));
}

static void t_weeks_over_summer_time(ctest_t *test) {
    CHECK(test, coming_add_two("2027-03-28 22:00:00", "2027-03-29 03:00:00",
                               "2027-03-29 22:00:00", "2027-03-30 03:00:00"));
    const char *summer = coming_read_at("2027-03-28 06:59:59", COMING_ROWS, 0);
    CHECK(test, calendar_view_kit_holds(summer, "\"day_short\":\"Sun 28\""));
    CHECK(test, calendar_view_kit_holds(summer, "\"begins_this\":[{\"text\":\"This week\"}],\"begins_next\":[],\"begins_later\":[]"));
    CHECK(test, calendar_view_kit_holds(summer, "\"begins_this\":[],\"begins_next\":[{\"text\":\"Next week\"}],\"begins_later\":[]"));
    const char *later = coming_read_at("2027-03-28 07:00:00", COMING_ROWS, 0);
    CHECK(test, calendar_view_kit_holds(later, "\"day_short\":\"Tonight\""));
}

static void t_a_running_event_from_yesterday_is_this_week_with_since(ctest_t *test) {
    CHECK(test, vb_standard() && coming_add(1, "2027-01-17 22:00:00", "2027-01-18 09:00:00", "Long Sun"));
    const char *shown = coming_read_at("2027-01-18 08:00:00", COMING_ROWS, 0);
    CHECK(test, calendar_view_kit_holds(shown, "\"day_short\":\"Tonight\""));
    CHECK(test, calendar_view_kit_holds(shown, "\"end_words\":\"since 22:00\""));
    CHECK(test, calendar_view_kit_holds(shown, "\"begins_this\":[{\"text\":\"This week\"}],\"begins_next\":[],\"begins_later\":[]"));
}

static void t_end_words_shows_state_or_start_hour(ctest_t *test) {
    venue_calendar_entry *entry;
    CHECK(test, vb_standard() && coming_add(1, "2027-01-15 21:30:00", "2027-01-16 03:00:00", "Open"));
    entry = vb_event(2, calendar_view_kit_local("2027-01-16 21:30:00"),
                     calendar_view_kit_local("2027-01-17 03:00:00"), "Full");
    CHECK(test, entry != NULL);
    entry->core.flags = 1;
    const char *shown = coming_read_at("2027-01-15 12:00:00", COMING_ROWS, 0);
    CHECK(test, calendar_view_kit_holds(shown, "\"end_words\":\"21:30\""));
    CHECK(test, calendar_view_kit_holds(shown, "\"end_words\":\"Sold out\""));
}

static void coming_check_name(ctest_t *test, const char *raw, size_t count, const char *wanted) {
    venue_calendar_entry entry;
    calendar_view_title title;
    memset(&entry, 0, sizeof entry);
    if (count > 0u) memcpy(entry.name, raw, count);
    title = calendar_view_name(&entry);
    CHECK_EQ_MEM(test, title.bytes, title.len, wanted, strlen(wanted));
}

static void t_names_cut_at_blank_without_comma_or_broken_utf8(ctest_t *test) {
    static const char short_55[] = "Masks and Mirrors: an evening for everybody who stays!!";
    static const char full_56[] = "Slow Music and Long Letters: an evening for everybody wh";
    static const char comma_56[] = "Slow Music and Long Letters: an evening for every,      ";
    static const char no_blank[] = "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa";
    static const char cut_utf8[] = "Masks and Mirrors: an evening for everybody who stays!!\xC3";
    static const char bad_mid[] = "Masks and Mirrors: \xFFn evening for everybody who stays!! ";
    coming_check_name(test, "", 0, "(no name)");
    coming_check_name(test, short_55, 55, short_55);
    coming_check_name(test, full_56, 56, "Slow Music and Long Letters: an evening for everybody\xE2\x80\xA6");
    coming_check_name(test, comma_56, 56, "Slow Music and Long Letters: an evening for every\xE2\x80\xA6");
    coming_check_name(test, no_blank, 56, "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\xE2\x80\xA6");
    coming_check_name(test, cut_utf8, 56, "Masks and Mirrors: an evening for everybody who\xE2\x80\xA6");
    coming_check_name(test, bad_mid, 56, "(cannot be shown)");
}

static void t_a_name_cut_between_two_letters_gets_the_sign_too(ctest_t *test) {
    static const char cyrillic[] =
        "\320\222\320\265\321\207\320\265\321\200 \320\275\320\260 \320\261\320\260\320\262\320\275\320\260\321\202\320\260 \320\274\321\203\320\267\320"
        "\270\320\272\320\260 \320\270 \320\264\321\212\320\273\320\263";
    static const char wanted[] =
        "\320\222\320\265\321\207\320\265\321\200 \320\275\320\260 \320\261\320\260\320\262\320\275\320\260\321\202\320\260 \320\274\321\203\320\267\320"
        "\270\320\272\320\260 \320\270\xE2\x80\xA6";
    static const char one_word[] =
        "\321\217\321\217\321\217\321\217\321\217\321\217\321\217\321\217\321\217\321\217\321\217\321\217\321\217\321\217\321\217\321\217\321\217\321\217"
        "\321\217\321\217\321\217\321\217\321\217\321\217\321\217\321\217\321\217\321\217";
    static const char one_word_cut[] =
        "\321\217\321\217\321\217\321\217\321\217\321\217\321\217\321\217\321\217\321\217\321\217\321\217\321\217\321\217\321\217\321\217\321\217\321\217"
        "\321\217\321\217\321\217\321\217\321\217\321\217\321\217\321\217\321\217\321\217\xE2\x80\xA6";
    static const char short_of_it[] =
        "\321\217\321\217\321\217\321\217\321\217\321\217\321\217\321\217\321\217\321\217\321\217\321\217\321\217\321\217\321\217\321\217\321\217\321\217"
        "\321\217\321\217\321\217\321\217\321\217\321\217\321\217\321\217\321\217";
    coming_check_name(test, cyrillic, sizeof cyrillic - 1u, wanted);
    coming_check_name(test, one_word, sizeof one_word - 1u, one_word_cut);
    coming_check_name(test, short_of_it, sizeof short_of_it - 1u, short_of_it);
}

static void coming_check_short(ctest_t *test, const char *raw, const char *wanted) {
    calendar_view_title name = {0};
    name.len = strlen(raw);
    memcpy(name.bytes, raw, name.len);
    calendar_view_shorten(&name);
    CHECK_EQ_MEM(test, name.bytes, name.len, wanted, strlen(wanted));
}

static void t_a_short_name_ends_after_a_word_at_forty_letters(ctest_t *test) {
    coming_check_short(test, "", "");
    coming_check_short(test, "aaaaaaaaaaaaaaaaaaa bbbbbbbbbbbbbbbbbbbb", "aaaaaaaaaaaaaaaaaaa bbbbbbbbbbbbbbbbbbbb");
    coming_check_short(test, "aaaaaaaaaaaaaaaaaaa bbbbbbbbbbbbbbbbbbbb c", "aaaaaaaaaaaaaaaaaaa bbbbbbbbbbbbbbbbbbbb\xE2\x80\xA6");
    coming_check_short(test, "aaaaaaaaaaaaaaaaaaaaa bbbbbbbbbbbbbbbbbbb,c", "aaaaaaaaaaaaaaaaaaaaa\xE2\x80\xA6");
    coming_check_short(test, "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa", "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\xE2\x80\xA6");
    coming_check_short(test, "Slow Music and Long Letters: an evening for everybody\xE2\x80\xA6", "Slow Music and Long Letters: an evening\xE2\x80\xA6");
}

static void t_night_page_and_coming_share_cut_name(ctest_t *test) {
    static const char full_56[] = "Slow Music and Long Letters: an evening for everybody wh";
    static const char wanted[] = "Slow Music and Long Letters: an evening for everybody\xE2\x80\xA6";
    venue_calendar_entry *entry = vb_standard() ? vb_event(1, calendar_view_kit_local("2027-01-15 21:30:00"),
                                                           calendar_view_kit_local("2027-01-16 03:00:00"), "")
                                                : NULL;
    CHECK(test, entry != NULL);
    memcpy(entry->name, full_56, 56);
    const char *coming = coming_read_at("2027-01-15 12:00:00", COMING_ROWS, 0);
    CHECK(test, calendar_view_kit_holds(coming, wanted));
    calendar_view_night_read night_read = {.calendar = vb_staged(),
                                           .scratch = &coming_scratch,
                                           .now_utc = calendar_view_kit_local("2027-01-15 12:00:00"),
                                           .night = 20833};
    CHECK(test, calendar_view_night_collect(&night_read, coming_reply.place, sizeof coming_reply.place,
                                            &coming_reply.bytes));
    CHECK(test, calendar_view_kit_holds(calendar_view_kit_written(&coming_reply, &calendar_view_night_table), wanted));
}

static void t_a_name_whose_last_word_starts_early_is_cut_inside_that_word(ctest_t *test) {
    static const char name[] = "DJ aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa";
    static const char wanted[] = "DJ aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\xE2\x80\xA6";
    coming_check_name(test, name, sizeof name - 1u, wanted);
}

CTEST_SUITE("calendar_view_coming",
            {"a_name_cut_between_two_letters_gets_the_sign_too", t_a_name_cut_between_two_letters_gets_the_sign_too},
            {"groups_start_once_each_and_day_short_never_says_tomorrow",
             t_groups_start_once_each_and_day_short_never_says_tomorrow},
            {"a_page_in_the_middle_of_a_group_names_its_group_again",
             t_a_page_in_the_middle_of_a_group_names_its_group_again},
            {"one_event_and_no_events_give_matching_begins", t_one_event_and_no_events_give_matching_begins},
            {"shown_day_on_monday_and_sunday_changes_at_seven", t_shown_day_on_monday_and_sunday_changes_at_seven},
            {"weeks_over_new_year", t_weeks_over_new_year},
            {"weeks_over_summer_time", t_weeks_over_summer_time},
            {"a_running_event_from_yesterday_is_this_week_with_since",
             t_a_running_event_from_yesterday_is_this_week_with_since},
            {"end_words_shows_state_or_start_hour", t_end_words_shows_state_or_start_hour},
            {"names_cut_at_blank_without_comma_or_broken_utf8", t_names_cut_at_blank_without_comma_or_broken_utf8},
            {"a_short_name_ends_after_a_word_at_forty_letters", t_a_short_name_ends_after_a_word_at_forty_letters},
            {"night_page_and_coming_share_cut_name", t_night_page_and_coming_share_cut_name},
            {"a_name_whose_last_word_starts_early_is_cut_inside_it", t_a_name_whose_last_word_starts_early_is_cut_inside_that_word})
