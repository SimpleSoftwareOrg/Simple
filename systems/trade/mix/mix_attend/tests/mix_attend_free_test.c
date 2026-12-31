#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/trade/mix/mix_attend/tests/mix_attend_bench.h"

enum { PAID_COUNT = 68, FREE_COUNT = 12, SECOND_NIGHT_OFFSET = 2, LONG_REASON_LEN = 200 };

static const char entry_word[] = "\xd0\x92\xd1\x85\xd0\xbe\xd0\xb4";

static bool start_sixty_eight_and_one(void) {
    static const mix_kit_line paid_lines[] = {{"2001", PAID_COUNT * 1000, PAID_COUNT * 1000, 0}};
    static const mix_kit_line comp_lines[] = {{"2003", 1000, 0, 0}};
    static const mix_kit_line bar_lines[] = {{"1001", 2000, 1200, 0}};
    mix_sales_book *book = attend_menu(entry_word);
    attend_sell(&(attend_receipt){.receipt = 1, .night = NIGHT, .minutes_after_noon = 600, .reg = MIX_REG_DOOR,
                                  .status = MIX_STATUS_NORMAL, .count = 1, .lines = paid_lines});
    attend_sell(&(attend_receipt){.receipt = 2, .night = NIGHT, .minutes_after_noon = 610, .reg = MIX_REG_DOOR,
                                  .status = MIX_STATUS_NORMAL, .count = 1, .lines = comp_lines});
    attend_sell(&(attend_receipt){.receipt = 3, .night = NIGHT, .minutes_after_noon = 620, .reg = MIX_REG_BAR,
                                  .status = MIX_STATUS_NORMAL, .count = 1, .lines = bar_lines});
    return attend_reset(book);
}

static void t_free_entrances_are_set_shown_and_counted_in_attendance(ctest_t *test) {
    attend_answer answer;
    CHECK(test, start_sixty_eight_and_one());
    answer = attend_ask(MIX_TOOL_SET_FREE, CALL_CALLER_PERSON, "{\"date\":\"2026-01-09\",\"people\":12,\"reason\":\"band guests\"}");
    CHECK(test, answer.replied && !answer.is_error && answer.free_sent);
    CHECK_EQ_U64(test, answer.outputs, 2);
    CHECK_EQ_STR(test, answer.free_reason, "band guests");
    CHECK_EQ_STR(test, answer.text,
                 "Free entrances, night of 2026-01-09: was 0, now 12.\n"
                 "Reason: band guests\n"
                 "Attendance, night of 2026-01-09: 81 visitors (68 paid, 1 comp, 12 free entered by hand)\n");
    CHECK(test, attend_fold_outputs());
    answer = attend_ask(MIX_TOOL_ATTENDANCE, CALL_CALLER_READER, "{\"date\":\"2026-01-09\"}");
    CHECK(test, strstr(answer.text, "Attendance, night of 2026-01-09: 81 visitors (68 paid, 1 comp, 12 free entered by hand)\n") != NULL);
    CHECK(test, strstr(answer.text, "per visitor income 8.54 EUR, bar 0.14 EUR, receipts 0.03\n") != NULL);
}

static void t_zero_on_empty_night_gives_no_new_event(ctest_t *test) {
    attend_answer answer;
    CHECK(test, start_sixty_eight_and_one());
    answer = attend_ask(MIX_TOOL_SET_FREE, CALL_CALLER_PERSON, "{\"date\":\"2026-01-09\",\"people\":0}");
    CHECK(test, answer.replied);
    CHECK(test, !answer.is_error);
    CHECK(test, !answer.free_sent);
    CHECK_EQ_U64(test, answer.outputs, 1);
    CHECK(test, strstr(answer.text, "was 0, still 0 (unchanged).\n") != NULL);
}

static bool free_said(const char *args, bool sent, const char *words) {
    attend_answer answer = attend_ask(MIX_TOOL_SET_FREE, CALL_CALLER_PERSON, args);
    return !answer.is_error && answer.free_sent == sent && strstr(answer.text, words) != NULL;
}

static void t_reason_changes_keeps_or_clears_as_asked(ctest_t *test) {
    CHECK(test, start_sixty_eight_and_one());
    CHECK(test, free_said("{\"date\":\"2026-01-09\",\"people\":12,\"reason\":\"band guests\"}", true, "Reason: band guests\n"));
    CHECK(test, attend_fold_outputs());
    CHECK(test, free_said("{\"date\":\"2026-01-09\",\"people\":12}", false, "was 12, still 12 (unchanged).\nReason: band guests\n"));
    CHECK(test, free_said("{\"date\":\"2026-01-09\",\"people\":12,\"reason\":\"updated\"}", true, "was 12, now 12.\nReason: updated\n"));
    CHECK(test, attend_fold_outputs());
    CHECK_EQ_STR(test, mix_free_night_of(attend_free(), NIGHT)->reason, "updated");
    CHECK(test, free_said("{\"date\":\"2026-01-09\",\"people\":15}", true, "was 12, now 15.\nReason cleared.\n"));
    CHECK(test, attend_fold_outputs());
    CHECK_EQ_STR(test, mix_free_night_of(attend_free(), NIGHT)->reason, "");
}

static void t_a_clock_before_the_kept_entry_is_refused(ctest_t *test) {
    mix_free_set later = {.night = NIGHT, .people = 5};
    attend_answer answer;
    CHECK(test, start_sixty_eight_and_one());
    CHECK(test, attend_fold_free(&later, "kept", INT64_C(1900000000) * 1000000));
    answer = attend_ask(MIX_TOOL_SET_FREE, CALL_CALLER_PERSON, "{\"date\":\"2026-01-09\",\"people\":12,\"reason\":\"new\"}");
    CHECK(test, answer.replied && answer.is_error && !answer.free_sent);
    CHECK_EQ_STR(test, answer.text, "Failed: the clock is before the kept free entrances for this night; nothing was changed.");
    CHECK_EQ_U64(test, mix_free_people_on(attend_free(), NIGHT), 5);
}

static void t_zero_takes_the_entry_back(ctest_t *test) {
    attend_answer answer;
    CHECK(test, start_sixty_eight_and_one());
    answer = attend_ask(MIX_TOOL_SET_FREE, CALL_CALLER_PERSON, "{\"date\":\"2026-01-09\",\"people\":12}");
    CHECK(test, answer.free_sent);
    CHECK(test, attend_fold_outputs());
    answer = attend_ask(MIX_TOOL_SET_FREE, CALL_CALLER_PERSON, "{\"date\":\"2026-01-09\",\"people\":0}");
    CHECK(test, answer.free_sent);
    CHECK(test, attend_fold_outputs());
    CHECK(test, strstr(answer.text, "was 12, now 0.\nAttendance, night of 2026-01-09: 69 visitors (68 paid, 1 comp)\n") != NULL);
}

static void t_nights_shows_free_entrances_even_without_receipts(ctest_t *test) {
    mix_free_set free_only = {.night = NIGHT - SECOND_NIGHT_OFFSET, .people = FREE_COUNT};
    mix_free_set with_sales = {.night = NIGHT, .people = FREE_COUNT};
    attend_answer answer;
    CHECK(test, start_sixty_eight_and_one());
    CHECK(test, attend_fold_free(&free_only, NULL, 10) && attend_fold_free(&with_sales, NULL, 10));
    answer = attend_ask(MIX_TOOL_NIGHTS, CALL_CALLER_PERSON, "{\"from_date\":\"2026-01-07\",\"to_date\":\"2026-01-09\"}");
    CHECK(test, !answer.is_error);
    CHECK(test, strstr(answer.text, "2026-01-07: 12 visitors (0 paid, 0 comps, 12 free entered by hand); "
                                    "income 0.00 EUR, bar 0.00 EUR, 0 receipts; per visitor income 0.00 EUR, bar 0.00 EUR\n") != NULL);
    CHECK(test, strstr(answer.text, "2026-01-09: 81 visitors (68 paid, 1 comp, 12 free entered by hand); "
                                    "income 692.00 EUR, bar 12.00 EUR, 3 receipts; per visitor income 8.54 EUR, bar 0.14 EUR\n") != NULL);
    CHECK(test, strstr(answer.text, "Total: 93 visitors (68 paid, 1 comp, 24 free entered by hand); "
                                    "income 692.00 EUR, bar 12.00 EUR, 3 receipts; per visitor income 7.44 EUR, bar 0.12 EUR\n") != NULL);
    answer = attend_ask(MIX_TOOL_ATTENDANCE, CALL_CALLER_READER, "{\"date\":\"2026-01-07\"}");
    CHECK(test, strstr(answer.text, "Attendance, night of 2026-01-07: 12 visitors (0 paid, 0 comps, 12 free entered by hand)\n") != NULL);
}

static void t_an_hour_view_leaves_out_whole_night_free_entrances(ctest_t *test) {
    mix_free_set with_sales = {.night = NIGHT, .people = FREE_COUNT};
    attend_answer answer;
    CHECK(test, start_sixty_eight_and_one() && attend_fold_free(&with_sales, NULL, 10));
    answer = attend_ask(MIX_TOOL_ATTENDANCE, CALL_CALLER_PERSON, "{\"date\":\"2026-01-09\",\"hour\":22}");
    CHECK(test, !answer.is_error);
    CHECK(test, strstr(answer.text, "Attendance, night of 2026-01-09, hour 22: 69 visitors (68 paid, 1 comp)\n") != NULL);
    CHECK(test, strstr(answer.text, "Free entrances entered by hand (12) are not shown by the hour.\n") != NULL);
}

static void t_bad_arguments_and_future_nights_are_refused(ctest_t *test) {
    static const char *const cases[][2] = {
        {"{\"people\":1}", "date: required."},
        {"{\"date\":\"2026-01-10\",\"people\":1}", "date: must not be in the future."},
        {"{\"date\":\"soon\",\"people\":1}", "date: give a night as YYYY-MM-DD."},
        {"{\"date\":\"2026-01-09\"}", "people: required."},
        {"{\"date\":\"2026-01-09\",\"people\":-1}", "people: give a whole number from 0 to 2000."},
        {"{\"date\":\"2026-01-09\",\"people\":2001}", "people: give a whole number from 0 to 2000."},
        {"{\"date\":\"2026-01-09\",\"people\":1.5}", "people: give a whole number from 0 to 2000."},
        {"{\"date\":\"2026-01-09\",\"people\":\"1\"}", "people: give a whole number from 0 to 2000."},
        {"{\"date\":\"2026-01-09\",\"people\":1,\"reason\":\"bad\\nline\"}", "reason: give at most 200 bytes of text."},
        {"{\"date\":\"2026-01-09\",\"people\":1,\"note\":\"x\"}", "unknown argument: note."},
    };
    static char too_long[LONG_REASON_LEN + 64];
    static char filler[LONG_REASON_LEN + 2];
    attend_answer answer;
    CHECK(test, start_sixty_eight_and_one());
    for (uint32_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        answer = attend_ask(MIX_TOOL_SET_FREE, CALL_CALLER_PERSON, cases[index][0]);
        CHECK(test, answer.replied && answer.is_error && !answer.free_sent);
        CHECK(test, strstr(answer.text, cases[index][1]) != NULL);
    }
    memset(filler, 'r', LONG_REASON_LEN + 1);
    filler[LONG_REASON_LEN + 1] = '\0';
    (void)snprintf(too_long, sizeof too_long, "{\"date\":\"2026-01-09\",\"people\":1,\"reason\":\"%s\"}", filler);
    answer = attend_ask(MIX_TOOL_SET_FREE, CALL_CALLER_PERSON, too_long);
    CHECK(test, answer.is_error && !answer.free_sent);
}

static void t_only_a_person_may_set_free(ctest_t *test) {
    static const uint8_t refused[] = {CALL_CALLER_READER, CALL_CALLER_LOGGED, CALL_CALLER_DESK, CALL_CALLER_INBOX};
    attend_answer answer;
    CHECK(test, start_sixty_eight_and_one());
    for (uint32_t index = 0; index < sizeof refused; index++) {
        answer = attend_ask(MIX_TOOL_SET_FREE, refused[index], "{\"date\":\"2026-01-09\",\"people\":1}");
        CHECK(test, answer.is_error && !answer.free_sent && strcmp(answer.text, "Failed: only a person may set free entrances.") == 0);
    }
}

static bool fill_every_night(void) {
    for (int32_t offset = 0; offset < MIX_FREE_NIGHTS; offset++) {
        mix_free_set entry = {.night = NIGHT - offset - 1, .people = 1};
        if (!attend_fold_free(&entry, NULL, 10)) return false;
    }
    return true;
}

static void t_a_full_table_refuses_a_new_night(ctest_t *test) {
    attend_answer answer;
    CHECK(test, start_sixty_eight_and_one());
    CHECK(test, fill_every_night());
    answer = attend_ask(MIX_TOOL_SET_FREE, CALL_CALLER_PERSON, "{\"date\":\"2026-01-09\",\"people\":5}");
    CHECK(test, answer.is_error && !answer.free_sent);
    CHECK_EQ_STR(test, answer.text, "Failed: no more nights fit for free entrances; 1024 are kept.");
    CHECK(test, free_said("{\"date\":\"2026-01-09\",\"people\":0,\"reason\":\"nobody\"}", false, "was 0, still 0 (unchanged).\n"));
    CHECK(test, free_said("{\"date\":\"2026-01-08\",\"people\":2}", true, "was 1, now 2.\n"));
}

static void t_untimed_call_is_refused(ctest_t *test) {
    attend_answer answer;
    CHECK(test, start_sixty_eight_and_one());
    answer = attend_ask_at(MIX_TOOL_SET_FREE, CALL_CALLER_PERSON, "{\"date\":\"2026-01-09\",\"people\":1}", INT64_MIN);
    CHECK(test, answer.replied && answer.is_error && !answer.free_sent);
    CHECK_EQ_STR(test, answer.text, "Failed: the time is not known.");
}

static void t_an_empty_and_a_utf8_reason_work_through_the_tool(ctest_t *test) {
    attend_answer answer;
    CHECK(test, start_sixty_eight_and_one());
    answer = attend_ask(MIX_TOOL_SET_FREE, CALL_CALLER_PERSON, "{\"date\":\"2026-01-09\",\"people\":1,\"reason\":\"guest \\u00e9\"}");
    CHECK(test, !answer.is_error && answer.free_sent && strcmp(answer.free_reason, "guest \xc3\xa9") == 0);
    CHECK(test, attend_fold_outputs());
    answer = attend_ask(MIX_TOOL_SET_FREE, CALL_CALLER_PERSON, "{\"date\":\"2026-01-09\",\"people\":1,\"reason\":\"\"}");
    CHECK(test, !answer.is_error && answer.free_sent && strstr(answer.text, "Reason cleared.\n") != NULL);
}

static void t_the_longest_reason_and_most_people_work_through_the_tool(ctest_t *test) {
    static char args[LONG_REASON_LEN + 80];
    static char exact[LONG_REASON_LEN + 1];
    attend_answer answer;
    CHECK(test, start_sixty_eight_and_one());
    memset(exact, 'r', LONG_REASON_LEN);
    exact[LONG_REASON_LEN] = '\0';
    (void)snprintf(args, sizeof args, "{\"date\":\"2026-01-09\",\"people\":2000,\"reason\":\"%s\"}", exact);
    answer = attend_ask(MIX_TOOL_SET_FREE, CALL_CALLER_PERSON, args);
    CHECK(test, !answer.is_error && answer.free_sent && strlen(answer.free_reason) == LONG_REASON_LEN);
    CHECK(test, attend_fold_outputs() && mix_free_people_on(attend_free(), NIGHT) == MIX_FREE_PEOPLE_MAX);
}

static void t_clearing_to_zero_hides_night_in_views(ctest_t *test) {
    mix_free_set twelve = {.night = NIGHT - SECOND_NIGHT_OFFSET, .people = FREE_COUNT};
    attend_answer answer;
    CHECK(test, attend_reset(attend_menu(entry_word)) && attend_fold_free(&twelve, NULL, 10));
    twelve.people = 0;
    CHECK(test, attend_fold_free(&twelve, NULL, 20));
    answer = attend_ask(MIX_TOOL_NIGHTS, CALL_CALLER_READER, "{\"from_date\":\"2026-01-07\",\"to_date\":\"2026-01-07\"}");
    CHECK(test, strstr(answer.text, "No sales.\n") != NULL);
    answer = attend_ask(MIX_TOOL_ATTENDANCE, CALL_CALLER_READER, "{\"date\":\"2026-01-07\"}");
    CHECK(test, strstr(answer.text, ": 0 visitors (0 paid, 0 comps)\n") != NULL);
}

static void t_refund_canceling_hand_free_shows_no_visitors(ctest_t *test) {
    static const mix_kit_line refund[] = {{"2001", -12000, -12000, 0}};
    mix_free_set twelve = {.night = NIGHT, .people = FREE_COUNT};
    mix_sales_book *book = attend_menu(entry_word);
    attend_answer answer;
    attend_sell(&(attend_receipt){.receipt = 1, .night = NIGHT, .minutes_after_noon = 600, .reg = MIX_REG_DOOR,
                                  .status = MIX_STATUS_NORMAL, .count = 1, .lines = refund});
    CHECK(test, attend_reset(book) && attend_fold_free(&twelve, NULL, 30));
    answer = attend_ask(MIX_TOOL_ATTENDANCE, CALL_CALLER_READER, "{\"date\":\"2026-01-09\"}");
    CHECK(test, !answer.is_error && strstr(answer.text, "0 visitors (-12 paid, 0 comps, 12 free entered by hand)\n") != NULL);
    CHECK(test, strstr(answer.text, "no visitors\n") != NULL);
}

CTEST_SUITE("mix_attend_free",
            {"free_entrances_are_set_shown_and_counted_in_attendance", t_free_entrances_are_set_shown_and_counted_in_attendance},
            {"zero_on_empty_night_gives_no_new_event", t_zero_on_empty_night_gives_no_new_event},
            {"reason_changes_keeps_or_clears_as_asked", t_reason_changes_keeps_or_clears_as_asked},
            {"a_clock_before_the_kept_entry_is_refused", t_a_clock_before_the_kept_entry_is_refused},
            {"zero_takes_the_entry_back", t_zero_takes_the_entry_back},
            {"nights_shows_free_entrances_even_without_receipts", t_nights_shows_free_entrances_even_without_receipts},
            {"an_hour_view_leaves_out_whole_night_free_entrances", t_an_hour_view_leaves_out_whole_night_free_entrances},
            {"bad_arguments_and_future_nights_are_refused", t_bad_arguments_and_future_nights_are_refused},
            {"only_a_person_may_set_free", t_only_a_person_may_set_free},
            {"a_full_table_refuses_a_new_night", t_a_full_table_refuses_a_new_night},
            {"untimed_call_is_refused", t_untimed_call_is_refused},
            {"an_empty_and_a_utf8_reason_work_through_the_tool", t_an_empty_and_a_utf8_reason_work_through_the_tool},
            {"the_longest_reason_and_most_people_work_through_the_tool",
             t_the_longest_reason_and_most_people_work_through_the_tool},
            {"clearing_to_zero_hides_night_in_views", t_clearing_to_zero_hides_night_in_views},
            {"refund_canceling_hand_free_shows_no_visitors", t_refund_canceling_hand_free_shows_no_visitors})
