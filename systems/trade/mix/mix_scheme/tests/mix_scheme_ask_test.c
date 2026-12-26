#include <string.h>

#include "ctest/ctest.h"
#include "systems/trade/mix/mix_attend/tests/mix_attend_bench.h"

enum { COUPLES = 7, GALA = 8 };

static const char entry_word[] = "\xd0\x92\xd1\x85\xd0\xbe\xd0\xb4";

static bool start_series(void) {
    return attend_reset(attend_menu(entry_word)) && attend_event(1, COUPLES, NIGHT, "Invented Night") &&
           attend_event(2, GALA, NIGHT + 3, "Gala") && attend_event(3, GALA, NIGHT + 90, "Gala");
}

static attend_answer set_scheme(const char *args) {
    return attend_ask(MIX_TOOL_SET_SCHEME, CALL_CALLER_PERSON, args);
}

static void t_a_series_scheme_is_set_shown_and_removed(ctest_t *test) {
    attend_answer answer;
    CHECK(test, start_series());
    answer = set_scheme("{\"series_id\":\"07000000-0000-0000-0000-000000000000\",\"rows\":[{\"who\":\"couple\",\"product\":702,"
                        "\"price\":20,\"visitors\":2},{\"who\":\"woman\",\"price\":\"5.00\",\"visitors\":1}]}");
    CHECK(test, answer.replied && !answer.is_error && answer.scheme_sent);
    CHECK_EQ_STR(test, answer.text,
                 "Price scheme set, series of Invented Night (07000000-0000-0000-0000-000000000000):\n"
                 "  Entry late at 20.00 EUR = 2 visitors (couple)\n"
                 "  5.00 EUR = 1 visitor (woman)\n");
    CHECK(test, attend_fold_outputs());
    answer = attend_ask(MIX_TOOL_SCHEMES, CALL_CALLER_READER, "{}");
    CHECK_EQ_STR(test, answer.text,
                 "Price scheme, series of Invented Night (07000000-0000-0000-0000-000000000000):\n"
                 "  Entry late at 20.00 EUR = 2 visitors (couple)\n"
                 "  5.00 EUR = 1 visitor (woman)\n"
                 "No price scheme: series of Gala (08000000-0000-0000-0000-000000000000), event on 2026-01-12\n");
    answer = set_scheme("{\"series_id\":\"07000000-0000-0000-0000-000000000000\",\"rows\":[]}");
    CHECK(test, strstr(answer.text, ": none, each ticket counts as 1 visitor\n") != NULL);
    CHECK(test, attend_fold_outputs());
    answer = attend_ask(MIX_TOOL_SCHEMES, CALL_CALLER_READER, "{}");
    CHECK(test, strstr(answer.text, "No price schemes are set; each entry ticket counts as 1 visitor.\n") == answer.text);
}

static void t_a_night_scheme_and_a_later_series_scheme_are_named(ctest_t *test) {
    attend_answer answer;
    CHECK(test, start_series());
    answer = set_scheme("{\"date\":\"2026-01-09\",\"rows\":[{\"price\":10,\"visitors\":3,\"who\":\"3 for 2\"}]}");
    CHECK_EQ_STR(test, answer.text, "Price scheme set, night of 2026-01-09:\n  10.00 EUR = 3 visitors (3 for 2)\n");
    answer = set_scheme("{\"date\":\"2026-01-09\",\"rows\":[]}");
    CHECK_EQ_STR(test, answer.text,
                 "Price scheme set, night of 2026-01-09: none of its own; the series' scheme counts if there is one, "
                 "otherwise 1 visitor per ticket\n");
    answer = set_scheme("{\"series_id\":\"08000000-0000-0000-0000-000000000000\",\"from_date\":\"2026-02-01\",\"rows\":[{\"product\":701,\"visitors\":1}]}");
    CHECK(test, strstr(answer.text, ") from 2026-02-01:\n  Entry early = 1 visitor\n") != NULL);
}

static void t_bad_arguments_are_refused_with_their_reason(ctest_t *test) {
    static const char *const cases[][2] = {
        {"{\"rows\":[]}", "give series_id or date, one of them."},
        {"{\"date\":\"2026-01-09\",\"from_date\":\"2026-01-09\",\"rows\":[]}", "from_date: only with series_id."},
        {"{\"series_id\":\"09000000-0000-0000-0000-000000000000\",\"rows\":[]}", "series_id: no event of this series is known."},
        {"{\"series_id\":\"Gala\",\"rows\":[]}", "series_id: give a series id, as the calendar shows it."},
        {"{\"date\":\"2026-01-09\"}", "rows: required; an empty list removes the scheme."},
        {"{\"date\":\"2026-01-09\",\"rows\":[{\"visitors\":1}]}", "rows[0]: give a product, a price or both."},
        {"{\"date\":\"2026-01-09\",\"rows\":[{\"price\":0,\"visitors\":1}]}", "rows[0]: a price of 0 needs a product."},
        {"{\"date\":\"2026-01-09\",\"rows\":[{\"price\":5}]}", "rows[0].visitors: required."},
        {"{\"date\":\"2026-01-09\",\"rows\":[{\"price\":5,\"visitors\":11}]}", "rows[0].visitors: give a whole number from 1 to 10."},
        {"{\"date\":\"2026-01-09\",\"rows\":[{\"product\":999,\"visitors\":1}]}", "rows[0].product: not in the menu yet."},
        {"{\"date\":\"2026-01-09\",\"rows\":[{\"price\":1001,\"visitors\":1}]}", "rows[0].price: give euro"},
        {"{\"date\":\"2026-01-09\",\"rows\":[7]}", "rows[0]: give an object"},
    };
    CHECK(test, start_series());
    for (uint32_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        attend_answer answer = set_scheme(cases[index][0]);
        CHECK(test, answer.replied && answer.is_error && !answer.scheme_sent);
        CHECK(test, strstr(answer.text, cases[index][1]) != NULL);
    }
}

static void t_only_a_person_sets_a_scheme(ctest_t *test) {
    attend_answer answer;
    CHECK(test, start_series());
    answer = attend_ask(MIX_TOOL_SET_SCHEME, CALL_CALLER_READER, "{\"date\":\"2026-01-09\",\"rows\":[]}");
    CHECK(test, answer.is_error && !answer.scheme_sent);
    CHECK_EQ_STR(test, answer.text, "Failed: only a person may set a price scheme.");
    CHECK(test, attend_ask(MIX_TOOL_SCHEMES, CALL_CALLER_PERSON, "{\"date\":1}").is_error);
}

static void t_the_old_argument_names_are_still_read(ctest_t *test) {
    attend_answer answer;
    CHECK(test, start_series());
    answer = set_scheme("{\"series\":\"08000000-0000-0000-0000-000000000000\",\"from\":\"2026-02-01\",\"rows\":[{\"product\":701,\"visitors\":1}]}");
    CHECK(test, strstr(answer.text, ") from 2026-02-01:\n  Entry early = 1 visitor\n") != NULL);
    answer = set_scheme("{\"series\":\"08000000-0000-0000-0000-000000000000\",\"series_id\":\"08000000-0000-0000-0000-000000000000\",\"rows\":[]}");
    CHECK(test, strstr(answer.text, "give series_id or series, not both") != NULL);
    CHECK(test, !answer.scheme_sent);
    answer = set_scheme("{\"date\":\"2026-01-09\",\"from\":\"2026-01-09\",\"from_date\":\"2026-01-09\",\"rows\":[]}");
    CHECK(test, strstr(answer.text, "give from_date or from, not both") != NULL);
    CHECK(test, !answer.scheme_sent);
}

static void t_a_worker_is_refused(ctest_t *test) {
    CHECK(test, start_series());
    for (uint8_t caller = 4; caller <= 5; caller++) {
        attend_answer answer = attend_ask(MIX_TOOL_SCHEMES, caller, "{}");
        CHECK(test, answer.replied && answer.is_error);
        CHECK_EQ_STR(test, answer.text, "Failed: the price schemes are not available.");
    }
}

CTEST_SUITE("mix_scheme_ask", {"a_series_scheme_is_set_shown_and_removed", t_a_series_scheme_is_set_shown_and_removed},
            {"a_night_scheme_and_a_later_series_scheme_are_named", t_a_night_scheme_and_a_later_series_scheme_are_named},
            {"bad_arguments_are_refused_with_their_reason", t_bad_arguments_are_refused_with_their_reason},
            {"only_a_person_sets_a_scheme", t_only_a_person_sets_a_scheme},
            {"the_old_argument_names_are_still_read", t_the_old_argument_names_are_still_read},
            {"a_worker_is_refused", t_a_worker_is_refused})
