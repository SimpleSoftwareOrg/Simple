#include <string.h>

#include "ctest/ctest.h"
#include "systems/front/notify/notify_view/tests/notify_view_bench.h"
#include "systems/front/shared/watchbook/tests/watchbook_kit.h"

enum { GROWTH_LIMIT = 80000000 };

static const int64_t MICROS = 1000000;

static watchbook_state book;

typedef struct told {
    uint16_t kind;
    uint8_t rule;
    int64_t value;
    int32_t hour;
    const char *subject;
} told;

static void tell(const told *one) {
    const core_str_t subject = core_str_from_cstr(one->subject);
    const ev_head head = {.kind = one->kind, .time_us = view_bench_local("2026-12-29", one->hour, 5) * MICROS};
    const int64_t limit = one->rule == NOTIFY_WATCH_GROWTH ? GROWTH_LIMIT : 1;
    const notify_watch event = {.value = one->value, .limit = limit, .rule = one->rule, .subject_bytes = subject.len & UINT16_MAX};
    watchbook_kit_fold(&book, &head, &event, subject);
}

static bool opened(void) {
    static const told all[] = {{NOTIFY_WATCH_BEGAN, NOTIFY_WATCH_OUTSIDE, 62900, 8, ""},
                               {NOTIFY_WATCH_BEGAN, NOTIFY_WATCH_ROOM, 80, 9, "a.book rows"},
                               {NOTIFY_WATCH_BEGAN, NOTIFY_WATCH_SLOW, 3, 10, ""},
                               {NOTIFY_WATCH_OVER, NOTIFY_WATCH_OUTSIDE, 0, 21, ""}};
    memset(&book, 0, sizeof book);
    if (!view_bench_open()) return false;
    for (size_t index = 0; index < sizeof all / sizeof all[0]; index++) tell(&all[index]);
    view_bench_adopt_book(&book);
    return book.unapplied == 0;
}

static const char *listed(uint8_t show, uint16_t offset) {
    const notify_answered list = view_bench_listing(show, 0, NOTIFY_VIEW_NO_UPPER_DAY, offset);
    return view_bench_ok(&list);
}

static void t_an_open_alarm_stands_below_the_notifications(ctest_t *test) {
    CHECK(test, opened());
    CHECK_EQ_STR(test, listed(NOTIFY_SHOW_OPEN, 0),
                 "0 open notifications.\n"
                 "The program | open | answers are slow: 3 of the last 50 requests | since 2026-12-29 10:05\n"
                 "The program | open | a table is nearly full: 80 % of a.book rows | since 2026-12-29 09:05\n");
}

static void t_one_that_is_over_says_how_long(ctest_t *test) {
    CHECK(test, opened());
    CHECK_EQ_STR(test, listed(NOTIFY_SHOW_DONE, 0),
                 "0 done notifications.\n"
                 "The program | over | everybody waits for other services: 62 s in an hour | from 2026-12-29 08:05 to 2026-12-29 21:05\n");
    CHECK_EQ_U64(test, view_bench_lines(listed(NOTIFY_SHOW_ALL, 0)), 4);
}

static const char *growth_ended_at(int64_t value) {
    const told all[] = {{NOTIFY_WATCH_BEGAN, NOTIFY_WATCH_GROWTH, 81000000, 8, ""}, {NOTIFY_WATCH_OVER, NOTIFY_WATCH_GROWTH, value, 21, ""}};
    memset(&book, 0, sizeof book);
    if (!view_bench_open()) return "";
    for (size_t index = 0; index < sizeof all / sizeof all[0]; index++) tell(&all[index]);
    view_bench_adopt_book(&book);
    return listed(NOTIFY_SHOW_DONE, 0);
}

static void t_growth_that_became_the_usual_one_says_so(ctest_t *test) {
    CHECK_EQ_STR(test, growth_ended_at(70000000),
                 "0 done notifications.\n"
                 "The program | over | the event file grows fast: 81 MB in a day | from 2026-12-29 08:05 to 2026-12-29 21:05"
                 " | usual now: 70 MB in a day\n");
    CHECK_EQ_STR(test, growth_ended_at(50000000),
                 "0 done notifications.\n"
                 "The program | over | the event file grows fast: 81 MB in a day | from 2026-12-29 08:05 to 2026-12-29 21:05\n");
}

static void t_the_next_part_does_not_say_them_again(ctest_t *test) {
    CHECK(test, opened());
    CHECK_EQ_STR(test, listed(NOTIFY_SHOW_ALL, 1), "0 notifications.\n");
}

static void t_the_days_asked_for_hold_for_them(ctest_t *test) {
    notify_answered list = view_bench_listing(NOTIFY_SHOW_ALL, view_bench_day("2026-12-30"), NOTIFY_VIEW_NO_UPPER_DAY, 0);
    CHECK(test, opened());
    CHECK_EQ_U64(test, view_bench_lines(view_bench_ok(&list)), 1);
    list.from_day = view_bench_day("2026-12-29");
    list.to_day = list.from_day;
    CHECK_EQ_U64(test, view_bench_lines(view_bench_ok(&list)), 4);
}

static void t_every_rule_has_its_words(ctest_t *test) {
    for (uint8_t rule = NOTIFY_WATCH_SLOW; rule <= NOTIFY_WATCH_RULE_LAST; rule++) {
        const told one = {NOTIFY_WATCH_BEGAN, rule, 90000000, 8, rule == NOTIFY_WATCH_ROOM ? "a.book rows" : ""};
        CHECK(test, view_bench_open());
        memset(&book, 0, sizeof book);
        tell(&one);
        view_bench_adopt_book(&book);
        CHECK_EQ_U64(test, view_bench_lines(listed(NOTIFY_SHOW_OPEN, 0)), 2);
    }
}

static void t_a_full_list_leaves_room_for_them(ctest_t *test) {
    const char *text;
    CHECK(test, opened());
    CHECK_EQ_U64(test, view_bench_raise_many(NOTIFY_CAP, view_bench_local("2026-12-01", 8, 0)), NOTIFY_CAP);
    text = listed(NOTIFY_SHOW_OPEN, 0);
    CHECK(test, view_bench_text_len() <= NOTIFY_VIEW_TEXT_BUDGET);
    CHECK(test, strstr(text, "The program | open | answers are slow") != NULL);
}

CTEST_SUITE("notify_view_alarms",
            {"an_open_alarm_stands_below_the_notifications", t_an_open_alarm_stands_below_the_notifications},
            {"one_that_is_over_says_how_long", t_one_that_is_over_says_how_long},
            {"growth_that_became_the_usual_one_says_so", t_growth_that_became_the_usual_one_says_so},
            {"the_next_part_does_not_say_them_again", t_the_next_part_does_not_say_them_again},
            {"the_days_asked_for_hold_for_them", t_the_days_asked_for_hold_for_them},
            {"every_rule_has_its_words", t_every_rule_has_its_words},
            {"a_full_list_leaves_room_for_them", t_a_full_list_leaves_room_for_them})
