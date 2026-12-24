#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "tools/crew/dispatch/tests/dispatch_kit.h"

enum { WHATS = 9, STATES = 4, JOBS = 10, BORDERS = 5, DIDS = 6, REFUSED_EVENTS = 14, REFUSED_DAYS = 13, TWO_LINES = 2 };

static dispatch_day g_day;

static uint32_t read_with(const char *line, uint32_t times) {
    static const char good[] = "run\tdone\t7\tcoder\tno\tnothing\town\n";
    dispatch_kit_lines lines[TWO_LINES] = {{good, 1}, {line, times}};
    return dispatch_read(dispatch_kit_text("day\t2026-12-02\twhole\t2\n", lines, TWO_LINES), &g_day);
}

static const char *joined(const char *const *fields) {
    static char storage[128];
    core_buf_t line;
    dispatch_kit_require(core_buf_init(&line, storage, sizeof storage));
    for (uint32_t index = 0; index < 7; index++) {
        core_buf_put_str(&line, core_str_from_cstr(fields[index]));
        core_buf_put_char(&line, index == 6 ? '\n' : '\t');
    }
    dispatch_kit_require(!core_buf_overflow(&line));
    return core_buf_cstr(&line);
}

static const dispatch_case *row_with(ctest_t *test, uint32_t field, const char *word) {
    const char *fields[7] = {"run", "done", "7", "coder", "no", "nothing", "own"};
    fields[field] = word;
    CHECK_EQ_U64(test, read_with(joined(fields), 1), 0);
    CHECK_EQ_U64(test, g_day.count, 2);
    return &g_day.rows[1];
}

static void every_word_of_an_event(ctest_t *test) {
    static const char *const whats[WHATS] = {"run", "check", "landing", "asked", "answered", "limit", "place", "interface", "other"};
    static const char *const states[STATES] = {"done", "failed", "lost", "lost_again"};
    static const char *const jobs[JOBS] = {"none", "analyst", "designer", "critic", "coder", "reader", "investigator", "clerk", "lead", "answerer"};
    static const char *const borders[BORDERS] = {"nothing", "money", "rights", "deleting", "outside"};
    static const char *const dids[DIDS] = {"", "next_step", "wake", "repeat", "tell", "own"};
    for (uint32_t index = 0; index < WHATS; index++) CHECK_EQ_U64(test, row_with(test, 0, whats[index])->event.what, index + 1u);
    for (uint32_t index = 0; index < STATES; index++) CHECK_EQ_U64(test, row_with(test, 1, states[index])->event.state, index + 1u);
    for (uint32_t index = 0; index < JOBS; index++) CHECK_EQ_U64(test, row_with(test, 3, jobs[index])->event.job, index);
    for (uint32_t index = 0; index < BORDERS; index++) CHECK_EQ_U64(test, row_with(test, 5, borders[index])->event.touches, index + 1u);
    for (uint32_t index = 0; index < DIDS; index++) CHECK_EQ_U64(test, row_with(test, 6, dids[index])->did, index);
    CHECK_EQ_U64(test, row_with(test, 2, "18446744073709551615")->event.item, UINT64_MAX);
    CHECK_EQ_U64(test, row_with(test, 2, "0")->event.item, 0);
    CHECK(test, row_with(test, 4, "yes")->event.open);
    CHECK(test, !row_with(test, 4, "no")->event.open);
}

static void a_wrong_event_is_refused_with_its_line(ctest_t *test) {
    static const char *const wrong[REFUSED_EVENTS] = {
        "", "\n", "walk\tdone\t7\tcoder\tno\tnothing\town\n", "run\tover\t7\tcoder\tno\tnothing\town\n",
        "run\tdone\t\tcoder\tno\tnothing\town\n", "run\tdone\t07\tcoder\tno\tnothing\town\n",
        "run\tdone\t18446744073709551616\tcoder\tno\tnothing\town\n", "run\tdone\t7\t\tno\tnothing\town\n",
        "run\tdone\t7\tcoder\t\tnothing\town\n", "run\tdone\t7\tcoder\tno\t\town\n", "run\tdone\t7\tcoder\tno\tnothing\tslept\n",
        "run\tdone\t7\tcoder\tno\tnothing\n", "run\tdone\t7\tcoder\tno\tnothing\town\t\n", "run\tdone\t7\tcoder\tno\tnothing\town"};
    for (uint32_t index = 0; index < REFUSED_EVENTS; index++) CHECK_EQ_U64(test, read_with(wrong[index], 1), 4);
}

static void a_wrong_first_line_or_header_is_refused(ctest_t *test) {
    static const char *const wrong[REFUSED_DAYS] = {
        "", "\n", "day\t2026-12-02\twhole\n", "day\t2026-12-02\twhole\t0\t\n", "date\t2026-12-02\twhole\t0\n", "day\t2026-02-30\twhole\t0\n",
        "day\t\twhole\t0\n", "day\t2026-12-02\tmost\t0\n", "day\t2026-12-02\t\t0\n", "day\t2026-12-02\twhole\t\n", "day\t2026-12-02\twhole\t00\n",
        "day\t2026-12-02\twhole\t65537\n", "day\t2026-12-02\twhole\t-1\n"};
    for (uint32_t index = 0; index < REFUSED_DAYS; index++) CHECK_EQ_U64(test, dispatch_read(dispatch_kit_text(wrong[index], NULL, 0), &g_day), 1);
    CHECK_EQ_U64(test, dispatch_read(core_str_from_cstr("day\t2026-12-02\twhole\t0\n"), &g_day), 2);
    CHECK_EQ_U64(test, dispatch_read(core_str_from_cstr("day\t2026-12-02\twhole\t0\nwhat\tstate\n"), &g_day), 2);
}

static void a_file_that_was_cut_or_grew_is_refused(ctest_t *test) {
    static const char good[] = "run\tdone\t7\tcoder\tno\tnothing\town\n";
    CHECK_EQ_U64(test, read_with(good, 0), 4);
    CHECK_EQ_U64(test, read_with(good, 1), 0);
    CHECK_EQ_U64(test, read_with(good, 2), 5);
}

static void the_first_line_says_which_day_and_whether_it_is_whole(ctest_t *test) {
    CHECK_EQ_U64(test, dispatch_read(dispatch_kit_text("day\t1970-01-02\twhole\t0\n", NULL, 0), &g_day), 0);
    CHECK_EQ_I64(test, g_day.date, 1);
    CHECK(test, g_day.whole);
    CHECK_EQ_U64(test, g_day.count, 0);
    CHECK_EQ_U64(test, dispatch_read(dispatch_kit_text("day\t1970-01-03\tpart\t0\n", NULL, 0), &g_day), 0);
    CHECK_EQ_I64(test, g_day.date, 2);
    CHECK(test, !g_day.whole);
}

static void the_largest_day_fits(ctest_t *test) {
    static const dispatch_kit_lines lines = {"run\tdone\t7\tcoder\tno\tnothing\town\n", DISPATCH_EVENTS_MOST};
    CHECK_EQ_U64(test, dispatch_read(dispatch_kit_text("day\t2026-12-02\twhole\t65536\n", &lines, 1), &g_day), 0);
    CHECK_EQ_U64(test, g_day.count, DISPATCH_EVENTS_MOST);
    CHECK_EQ_U64(test, g_day.rows[DISPATCH_EVENTS_MOST - 1].did, DISPATCHRULE_LEAD);
}

CTEST_SUITE("dispatch_read",
            {"every_word_of_an_event", every_word_of_an_event},
            {"a_wrong_event_is_refused_with_its_line", a_wrong_event_is_refused_with_its_line},
            {"a_wrong_first_line_or_header_is_refused", a_wrong_first_line_or_header_is_refused},
            {"a_file_that_was_cut_or_grew_is_refused", a_file_that_was_cut_or_grew_is_refused},
            {"the_first_line_says_which_day_and_whether_it_is_whole", the_first_line_says_which_day_and_whether_it_is_whole},
            {"the_largest_day_fits", the_largest_day_fits})
