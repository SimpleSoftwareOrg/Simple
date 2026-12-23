#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_when/posting_when.h"

static char when_words[4096];

static void t_when_only_the_exact_form_is_read(ctest_t *test) {
    static const char *const BAD[] = {"", "now ", "2026-06-11", "2026-06-11 18:0", "2026-06-11 18:000",
                                      "2026-06-11T18:00", "2026/06/11 18:00", "2026-06-11 24:00", "2026-06-11 18:60",
                                      "2026-06-11 -1:00", " 026-06-11 18:00", "2026-06-11 18.00", "2026-06-1x 18:00"};
    posting_when_moment moment;
    for (size_t index = 0; index < sizeof BAD / sizeof BAD[0]; index++) {
        CHECK(test, !posting_when_read(core_str_from_cstr(BAD[index]), &moment));
    }
    CHECK(test, posting_when_read(core_str_from_cstr("2028-02-29 23:59"), &moment));
    CHECK_EQ_U64(test, moment.year, 2028);
    CHECK_EQ_U64(test, moment.month, 2);
    CHECK_EQ_U64(test, moment.day, 29);
    CHECK_EQ_U64(test, moment.hour, 23);
    CHECK_EQ_U64(test, moment.minute, 59);
}

static const char *when_say(const posting_when_answer *answer, const posting_when_place *place) {
    posting_view_buf buf = {.data = when_words, .cap = sizeof when_words - 1u};
    posting_when_say(&buf, place, answer);
    when_words[buf.used] = '\0';
    return when_words;
}

static void t_when_a_place_without_names_is_a_number(ctest_t *test) {
    posting_when_place place = {.channel = 7u, .mode = EDITORIAL_MODE_API};
    posting_when_answer answer = {.due = {.utc = 1781190000, .year = 2026, .month = 6, .day = 11, .hour = 18,
                                          .weekday = 3, .is_local = 1},
                                  .now_utc = 1781190000, .outcome = POSTING_WHEN_OK, .form = POSTING_WHEN_FORM_NOW};
    CHECK_EQ_STR(test, when_say(&answer, &place),
                 "This post goes out now on channel 7: Thursday, 11 June 2026 at 18:00 venue time (due_utc 1781190000). Call"
                 " show to see how it went.");
    answer.outcome = POSTING_WHEN_TOO_MANY + 1u;
    CHECK_EQ_STR(test, when_say(&answer, &place), "");
}

CTEST_SUITE("posting_when",
            {"only_the_exact_form_is_read", t_when_only_the_exact_form_is_read},
            {"a_place_without_names_is_a_number", t_when_a_place_without_names_is_a_number})
