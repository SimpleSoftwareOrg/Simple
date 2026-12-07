#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/venue/feedback/feedback_view/tests/feedback_view_bench.h"

enum { START = VB_NOW - 9 * VB_DAY, WIDE = 4, MOVES = 24, COMMENTS = 30 };

static const char *longest_comment(void) {
    return view_bench_join(view_bench_repeat("b\n", FEEDBACK_COMMENT_MAX / 2 - 1), "zz");
}

static bool worst_case(void) {
    view_bench_new request = {.author = WIDE, .kind = FEEDBACK_KIND_FEATURE, .when = START,
                              .title = view_bench_repeat("\xD0\xB6", FEEDBACK_TITLE_MAX / 2)};
    request.body = view_bench_join(view_bench_repeat("a\n", FEEDBACK_BODY_MAX / 2 - 1), "zz");
    if (!view_bench_standard() || !feedback_view_bench_person(WIDE, view_bench_repeat("\xD0\x96", PEOPLE_NAME_MAX / 2))) return false;
    if (feedback_view_bench_request(&request) != 1) return false;
    for (uint32_t number = 0; number < MOVES; number++) {
        view_bench_move change = {.person = WIDE, .request = 1, .when = START + number,
                                  .status = number % 2 == 0 ? FEEDBACK_STATUS_IN_PROGRESS : FEEDBACK_STATUS_DONE,
                                  .note = view_bench_repeat("n", FEEDBACK_NOTE_MAX)};
        if (!view_bench_move_to(&change)) return false;
    }
    for (uint32_t number = 0; number < COMMENTS; number++) {
        if (!view_bench_comment(WIDE, 1, START + number, longest_comment())) return false;
    }
    return true;
}

static size_t earlier_named(const char *text) {
    const char *mark = strstr(text, "with comments_from ");
    size_t value = 0;
    if (mark == NULL) return 0;
    for (mark += strlen("with comments_from "); *mark >= '0' && *mark <= '9'; mark++) value = value * 10 + (size_t)(*mark - '0');
    return value;
}

static bool page_fits(uint32_t from, size_t *earlier) {
    feedback_answered answered = view_bench_get(1, from);
    bool is_error = true;
    if (!feedback_view_bench_shows(&answered, &is_error) || is_error) return false;
    *earlier = earlier_named(feedback_view_bench_text());
    return strlen(feedback_view_bench_text()) <= FEEDBACK_VIEW_TEXT_BUDGET;
}

static void t_the_largest_request_fits_the_text_budget_and_names_the_rest(ctest_t *test) {
    size_t earlier = 0;
    size_t pages = 0;
    CHECK(test, worst_case());
    CHECK_EQ_U64(test, feedback_view_bench_book()->n_comments, COMMENTS);
    CHECK_EQ_U64(test, feedback_view_bench_book()->n_changes, MOVES);
    CHECK(test, page_fits(0, &earlier));
    CHECK(test, earlier > 0 && earlier < COMMENTS);
    CHECK(test, feedback_view_bench_has(" to see them.\n"));
    while (earlier > 0 && pages < COMMENTS) {
        CHECK(test, page_fits((uint32_t)earlier, &earlier));
        pages++;
    }
    CHECK_EQ_U64(test, earlier, 0);
    CHECK(test, feedback_view_bench_has("Comments 1-"));
}

enum {
    FIT_AUTHOR = 5,
    FIT_AUTHOR_NAME_BYTES = 4,
    NINTH_PERSON = 9,
    NINTH_PERSON_NAME_BYTES = 8,
    TENTH_PERSON = 10,
    TENTH_PERSON_NAME_BYTES = 9,
    HEAVY_COMMENTS = 11,
    HEAVY_SHOWN = 2072,
    COMMENT_FRAME = 22,
    ROOM_BEFORE_HEADER = 23800
};

static bool fit_case(uint32_t tuning_author, size_t tuning_bytes) {
    view_bench_new request = {.author = FIT_AUTHOR, .kind = FEEDBACK_KIND_FEATURE, .when = START, .title = "Fit", .body = "Body"};
    if (!view_bench_standard() || !feedback_view_bench_person(FIT_AUTHOR, "Wide")) return false;
    if (feedback_view_bench_request(&request) != 1) return false;
    if (!view_bench_comment(tuning_author, 1, START, view_bench_repeat("t", tuning_bytes))) return false;
    for (uint32_t number = 0; number < HEAVY_COMMENTS; number++) {
        if (!view_bench_comment(FIT_AUTHOR, 1, START + 1 + number, longest_comment())) return false;
    }
    return true;
}

static size_t shown_before_comments(void) {
    feedback_answered answered = view_bench_get(1, 0);
    bool is_error = true;
    const char *mark;
    if (!feedback_view_bench_shows(&answered, &is_error) || is_error) return 0;
    mark = strstr(feedback_view_bench_text(), "Comments ");
    return mark == NULL ? 0 : (size_t)(mark - feedback_view_bench_text());
}

static bool page_starts_at(const char *range) {
    feedback_answered answered = view_bench_get(1, 0);
    bool is_error = true;
    return feedback_view_bench_shows(&answered, &is_error) && !is_error && feedback_view_bench_has(range);
}

static bool fills_the_room_exactly(uint32_t tuning_author, size_t name_bytes) {
    size_t taken;
    size_t exact;
    if (!fit_case(tuning_author, 1)) return false;
    taken = shown_before_comments() + HEAVY_COMMENTS * HEAVY_SHOWN + COMMENT_FRAME + name_bytes;
    if (shown_before_comments() == 0 || taken >= ROOM_BEFORE_HEADER) return false;
    exact = ROOM_BEFORE_HEADER - taken;
    if (exact >= FEEDBACK_COMMENT_MAX) return false;
    if (!fit_case(tuning_author, exact) || !page_starts_at("Comments 1-12 of 12")) return false;
    return fit_case(tuning_author, exact + 1) && page_starts_at("Comments 2-12 of 12");
}

static void t_a_comment_that_fills_the_room_exactly_is_shown(ctest_t *test) {
    CHECK(test, fills_the_room_exactly(FIT_AUTHOR, FIT_AUTHOR_NAME_BYTES));
    CHECK(test, fills_the_room_exactly(NINTH_PERSON, NINTH_PERSON_NAME_BYTES));
    CHECK(test, fills_the_room_exactly(TENTH_PERSON, TENTH_PERSON_NAME_BYTES));
}

CTEST_SUITE("feedback_view_budget",
            {"the_largest_request_fits_the_text_budget_and_names_the_rest",
             t_the_largest_request_fits_the_text_budget_and_names_the_rest},
            {"a_comment_that_fills_the_room_exactly_is_shown", t_a_comment_that_fills_the_room_exactly_is_shown})
