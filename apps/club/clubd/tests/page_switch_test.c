#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "apps/club/clubd/clubd_page_blocks.h"
#include "apps/club/clubd/plan/clubd_page_plan.h"
#include "apps/club/clubd/tests/page_kit.h"
#include "ctest/ctest.h"

enum { SWITCH_TARGETS = 10, SWITCH_PEOPLE = 2, SWITCH_SETTING = 512, SWITCH_TARGET = 128 };

typedef struct switch_case {
    const char *pattern;
    const char *sample;
    const char *child;
    const char *second_child;
} switch_case;

static const char SWITCH_BASE[] = "PAGE_BLOCKS=on\nPAGE_VIEWER_CLIENT_ID=0123456789abcdef0123456789abcdef.access\n"
                                  "PAGE_NOTE=Practice run\nPAGE_LINKS=keys=https://keys.example.org;site=https://www.example.org\n";

static const switch_case switch_cases[CLUBD_PLAN_OFF_COSTS] = {
    {.pattern = "/nights", .sample = "/nights", .child = "/night/2027-01-16", .second_child = NULL},
    {.pattern = "/shifts", .sample = "/shifts", .child = NULL, .second_child = NULL},
    {.pattern = "/bar", .sample = "/bar", .child = "/bar/group/10", .second_child = "/bar/101"},
    {.pattern = "/knowhow", .sample = "/knowhow", .child = "/knowhow/7", .second_child = NULL},
    {.pattern = "/posts", .sample = "/posts", .child = "/posts/abc", .second_child = NULL},
    {.pattern = "/night/{night}/money", .sample = "/night/2027-01-16/money", .child = "/night/2027-01-16/sold", .second_child = NULL},
    {.pattern = "/money/{month}", .sample = "/money", .child = "/money/2027-01", .second_child = NULL},
};

static const char *const switch_people[SWITCH_PEOPLE] = {"page01", "page02"};
static const char *const switch_all[SWITCH_TARGETS] = {
    "/", "/nights", "/night/2027-01-16", "/shifts", "/bar", "/bar/group/10", "/bar/101", "/knowhow", "/knowhow/7", "/menu"};

static char switch_kept[SWITCH_TARGETS * SWITCH_PEOPLE][PAGE_KIT_REPLY_BYTES];
static char switch_closed[PAGE_KIT_REPLY_BYTES];
static char switch_normalized[PAGE_KIT_REPLY_BYTES];
static char switch_setting[SWITCH_SETTING];

static bool switch_start(const char *extra) {
    core_buf_t text;
    memset(switch_setting, 0, sizeof switch_setting);
    if (!core_buf_init(&text, switch_setting, sizeof switch_setting - 1u)) return false;
    core_buf_put_str(&text, core_str_from_cstr(SWITCH_BASE));
    core_buf_put_str(&text, core_str_from_cstr(extra));
    return page_kit_start(switch_setting) && page_kit_club();
}

static void switch_admit_viewer(void) {
    clubd_kit_sim.memory.pages.viewer = hostsim_setting("reader_client_id");
    clubd_kit_sim.memory.pages.server.config.signin.site.token.audience = hostsim_setting("audience");
}

static bool switch_get(const char *address, const char *token) {
    char target[SWITCH_TARGET];
    int written = snprintf(target, sizeof target, "/look?at=%s&wide=412&line=38", address);
    clubd_kit_sim.client_count = 0;
    return written > 0 && (size_t)written < sizeof target && page_kit_get(target, token) == 200;
}

static bool switch_replace_once(core_buf_t *out, const char **cursor, const char *from, const char *into) {
    const char *found = strstr(*cursor, from);
    if (found == NULL) return false;
    core_buf_put(out, *cursor, (size_t)(found - *cursor));
    core_buf_put_str(out, core_str_from_cstr(into));
    *cursor = found + strlen(from);
    return true;
}

static bool switch_same_body(const char *reply, const char *closed, const char *address) {
    char from_route[SWITCH_TARGET];
    const char *reply_body = strchr(reply, '\n');
    const char *closed_body = strchr(closed, '\n');
    core_buf_t out;
    if (strcmp(reply, closed) == 0) return true;
    if (reply_body == NULL || closed_body == NULL) return false;
    if (strcmp(reply_body, closed_body) == 0) return true;
    (void)snprintf(from_route, sizeof from_route, "\"route\":\"%s\"", address);
    if (!core_buf_init(&out, switch_normalized, sizeof switch_normalized - 1u)) return false;
    if (!switch_replace_once(&out, &reply_body, from_route, "\"route\":\"/cases/12\"")) return false;
    core_buf_put_str(&out, core_str_from_cstr(reply_body));
    if (core_buf_overflow(&out)) return false;
    switch_normalized[core_buf_len(&out)] = '\0';
    return strcmp(switch_normalized, closed_body) == 0;
}

static bool switch_has_go(const char *reply, const char *pattern) {
    char needle[SWITCH_TARGET];
    int written = snprintf(needle, sizeof needle, "\"_go.%s\"", pattern);
    if (written <= 0 || (size_t)written >= sizeof needle) return true;
    return strstr(reply, needle) != NULL;
}

static bool switch_has_prefix(const char *reply, const char *prefix) {
    char needle[SWITCH_TARGET];
    int written = snprintf(needle, sizeof needle, "\"to\":\"%s", prefix);
    if (written <= 0 || (size_t)written >= sizeof needle) return true;
    return strstr(reply, needle) != NULL;
}

static void switch_check_closed(ctest_t *test, const char *address, const char *token) {
    uint32_t before;
    CHECK(test, switch_get("/cases/12", token));
    memcpy(switch_closed, page_kit_reply, sizeof switch_closed);
    before = clubd_blocks_reads();
    CHECK(test, switch_get(address, token));
    CHECK_EQ_U64(test, clubd_blocks_reads(), before);
    CHECK(test, page_kit_says("There is no such page for you."));
    CHECK(test, switch_same_body(page_kit_reply, switch_closed, address));
}

static void switch_check_move(ctest_t *test, const char *address, const char *token) {
    char target[SWITCH_TARGET];
    CHECK(test, page_kit_get("/look?at=/cases/12&from=/&holds=page.1614d944992c3898.71.40.1004&wide=412&line=38", token) == 200);
    memcpy(switch_closed, page_kit_reply, sizeof switch_closed);
    int written = snprintf(target, sizeof target, "/look?at=%s&from=/&holds=page.1614d944992c3898.71.40.1004&wide=412&line=38", address);
    CHECK(test, written > 0 && (size_t)written < sizeof target && page_kit_get(target, token) == 200);
    CHECK(test, switch_same_body(page_kit_reply, switch_closed, address));
}

static void switch_check_other_pages(ctest_t *test, const switch_case *item, const char *token) {
    CHECK(test, switch_get("/menu", token));
    CHECK(test, !switch_has_go(page_kit_reply, item->pattern));
    for (size_t index = 0; index < SWITCH_TARGETS; index++) {
        CHECK(test, switch_get(switch_all[index], token));
        CHECK(test, !switch_has_go(page_kit_reply, item->pattern));
        if (item->child != NULL) CHECK(test, !switch_has_prefix(page_kit_reply, item->child));
        if (item->second_child != NULL) CHECK(test, !switch_has_prefix(page_kit_reply, item->second_child));
    }
}

static void switch_check_case(ctest_t *test, const switch_case *item) {
    char line[SWITCH_TARGET];
    int written = snprintf(line, sizeof line, "PAGE_OFF=%s\n", item->pattern);
    CHECK(test, written > 0 && (size_t)written < sizeof line && switch_start(line));
    for (size_t person = 0; person < SWITCH_PEOPLE; person++) {
        switch_check_closed(test, item->sample, switch_people[person]);
        switch_check_move(test, item->sample, switch_people[person]);
        if (item->child != NULL) switch_check_closed(test, item->child, switch_people[person]);
        if (item->second_child != NULL) switch_check_closed(test, item->second_child, switch_people[person]);
        switch_check_other_pages(test, item, switch_people[person]);
    }
    switch_admit_viewer();
    switch_check_closed(test, item->sample, "service_reader");
    if (item->child != NULL) switch_check_closed(test, item->child, "service_reader");
    if (item->second_child != NULL) switch_check_closed(test, item->second_child, "service_reader");
}

static bool switch_is_allowed_row(const pageaddress_row *row) {
    if (strcmp(row->pattern, "/") == 0 || strcmp(row->pattern, "/menu") == 0) return false;
    if (strcmp(row->pattern, "/system") == 0) return false;
    return strcmp(row->pattern, "/money") != 0 && strchr(row->pattern, '{') == NULL;
}

static bool switch_is_a_case(const char *pattern) {
    for (size_t index = 0; index < CLUBD_PLAN_OFF_COSTS; index++) {
        if (strcmp(switch_cases[index].pattern, pattern) == 0) return true;
    }
    return false;
}

static void t_off_is_today(ctest_t *test) {
    CHECK(test, switch_start(""));
    for (size_t index = 0; index < SWITCH_TARGETS * SWITCH_PEOPLE; index++) {
        CHECK(test, switch_get(switch_all[index / SWITCH_PEOPLE], switch_people[index % SWITCH_PEOPLE]));
        memcpy(switch_kept[index], page_kit_reply, sizeof page_kit_reply);
    }
    CHECK(test, switch_start("PAGE_OFF= \n"));
    for (size_t index = 0; index < SWITCH_TARGETS * SWITCH_PEOPLE; index++) {
        CHECK(test, switch_get(switch_all[index / SWITCH_PEOPLE], switch_people[index % SWITCH_PEOPLE]));
        CHECK_EQ_STR(test, page_kit_reply, switch_kept[index]);
    }
    CHECK(test, !switch_start("PAGE_OFF=\n"));
}

static void t_a_page_that_is_off_is_like_a_closed_one(ctest_t *test) {
    size_t allowed = 0;
    CHECK(test, clubd_plan_fresh(NULL));
    for (uint32_t row = 0; row < clubd_plan_rules.address_count; row++) {
        if (!switch_is_allowed_row(&clubd_plan_rules.addresses[row])) continue;
        CHECK_EQ_STR(test, switch_is_a_case(clubd_plan_rules.addresses[row].pattern) ? "" : clubd_plan_rules.addresses[row].pattern, "");
        allowed++;
    }
    CHECK_EQ_U64(test, allowed, 5u);
    CHECK_EQ_STR(test, clubd_plan_off_names[CLUBD_PLAN_OFF_COSTS], "costs");
    CHECK_EQ_STR(test, clubd_plan_off_names[CLUBD_PLAN_SYSTEM_ON], "system-on");
    CHECK_EQ_U64(test, CLUBD_PLAN_OFF_NAMES, CLUBD_PLAN_OFF_COSTS + 2u);
    for (size_t index = 0; index < CLUBD_PLAN_OFF_COSTS; index++) switch_check_case(test, &switch_cases[index]);
}

static void t_off_never_opens(ctest_t *test) {
    static const char *const values[] = {"", "PAGE_OFF=/bar\n", "PAGE_OFF=/posts\n", "PAGE_OFF=/posts,/psots\n", "PAGE_OFF=/\n"};
    for (size_t index = 0; index < sizeof values / sizeof values[0]; index++) {
        CHECK(test, switch_start(values[index]));
        switch_check_closed(test, "/posts", "page02");
        switch_check_closed(test, "/posts/abc", "page02");
        switch_check_closed(test, "/posts", "page04");
    }
}

static bool switch_said_exact(const char *line) {
    return kit_said(line) == 1u && kit_said("clubd: PAGE_OFF ") == 1u;
}

static void t_a_version_that_does_not_know_a_page_keeps_the_others_off(ctest_t *test) {
    static const char *const lines[] = {"PAGE_OFF=/bar,/cellar/{shelf}\n", "PAGE_OFF=/cellar/{shelf},/bar\n"};
    for (size_t index = 0; index < sizeof lines / sizeof lines[0]; index++) {
        CHECK(test, switch_start(lines[index]) &&
                        switch_said_exact("clubd: PAGE_OFF does not know /cellar/{shelf}; off: /bar, /system; on: everything else"));
        for (size_t person = 0; person < SWITCH_PEOPLE; person++) {
            switch_check_closed(test, "/bar", switch_people[person]);
            switch_check_closed(test, "/bar/101", switch_people[person]);
            CHECK(test, switch_get("/menu", switch_people[person]) && !switch_has_go(page_kit_reply, "/bar"));
            CHECK(test, switch_has_go(page_kit_reply, "/nights"));
        }
    }
}

static void t_a_line_with_no_known_page_closes_nothing_and_says_so(ctest_t *test) {
    CHECK(test, switch_start("PAGE_OFF=/psots\n") && switch_said_exact("clubd: PAGE_OFF does not know /psots; off: /system; on: everything else"));
    CHECK(test, switch_get("/bar", "page02") && !page_kit_says("There is no such page for you."));
    CHECK(test,
          switch_start("PAGE_OFF=/bar;/nights\n") && switch_said_exact("clubd: PAGE_OFF does not know /bar;/nights; off: /system; on: everything else"));
    CHECK(test, switch_get("/menu", "page02") && switch_has_go(page_kit_reply, "/bar"));
}

static void switch_check_warning(ctest_t *test, const char *setting, const char *warning) {
    CHECK(test, switch_start(setting) && switch_said_exact(warning));
}

static void switch_check_no_warning(ctest_t *test, const char *setting) {
    CHECK(test, switch_start(setting) && kit_said("clubd: PAGE_OFF ") == 0u);
}

static void t_the_warning_names_what_is_on_and_off_in_every_combination(ctest_t *test) {
    static const struct {
        const char *setting;
        const char *warning;
    } cases[] = {
        {"PAGE_OFF=bogus\n", "clubd: PAGE_OFF does not know bogus; off: /system; on: everything else"},
        {"PAGE_OFF=system-on,bogus\n", "clubd: PAGE_OFF does not know bogus; off: none; on: /system and everything else"},
        {"PAGE_OFF=system-on,/system\n", "clubd: PAGE_OFF does not know /system; off: none; on: /system and everything else"},
        {"PAGE_OFF=/bar,system-on,bogus\n", "clubd: PAGE_OFF does not know bogus; off: /bar; on: /system and everything else"},
        {"PAGE_OFF=/posts,costs,system-on,bogus\n", "clubd: PAGE_OFF does not know bogus; off: /posts, costs; on: /system and everything else"},
        {"PAGE_OFF=/nights,/shifts,/bar,/knowhow,/posts,/night/{night}/money,/money/{month},costs,system-on,bogus\n",
         "clubd: PAGE_OFF does not know bogus; off: /nights, /shifts, /bar, /knowhow, /posts, /night/{night}/money, "
         "/money/{month}, costs; on: /system"},
        {"PAGE_OFF=/nights,/shifts,/bar,/knowhow,/posts,/night/{night}/money,/money/{month},costs,bogus\n",
         "clubd: PAGE_OFF does not know bogus; off: /nights, /shifts, /bar, /knowhow, /posts, /night/{night}/money, "
         "/money/{month}, costs, /system; on: / and /menu"},
    };
    for (size_t index = 0; index < sizeof cases / sizeof cases[0]; index++) {
        switch_check_warning(test, cases[index].setting, cases[index].warning);
    }
    switch_check_no_warning(test, "PAGE_OFF=system-on,system-on\n");
    switch_check_no_warning(test, "PAGE_OFF=/posts,costs,system-on\n");
}

static void switch_check_no_press(ctest_t *test, const char *line, uint32_t expected_logs) {
    CHECK(test, switch_start(line));
    CHECK(test, !clubd_page_press_on(CLUBD_PRESS_KNOWHOW));
    CHECK(test, !clubd_page_press_on(CLUBD_PRESS_POSTING));
    CHECK(test, !clubd_page_press_on(CLUBD_PRESS_NOTIFICATIONS));
    CHECK_EQ_U64(test, kit_said("clubd: PAGE_PRESS is not understood: typo"), expected_logs);
}

static void t_no_press_unless_understood(ctest_t *test) {
    switch_check_no_press(test, "", 0u);
    switch_check_no_press(test, "PAGE_PRESS= \n", 0u);
    switch_check_no_press(test, "PAGE_PRESS=knowhow,typo\n", 1u);
    CHECK(test, switch_start("PAGE_PRESS=knowhow,notifications\n"));
    CHECK(test, clubd_page_press_on(CLUBD_PRESS_KNOWHOW));
    CHECK(test, !clubd_page_press_on(CLUBD_PRESS_POSTING));
    CHECK(test, clubd_page_press_on(CLUBD_PRESS_NOTIFICATIONS));
}

CTEST_SUITE("clubd_page_switch",
            {"the_warning_names_what_is_on_and_off_in_every_combination", t_the_warning_names_what_is_on_and_off_in_every_combination},
            {"off_is_today", t_off_is_today},
            {"a_page_that_is_off_is_like_a_closed_one", t_a_page_that_is_off_is_like_a_closed_one},
            {"off_never_opens", t_off_never_opens},
            {"a_version_that_does_not_know_a_page_keeps_the_others_off", t_a_version_that_does_not_know_a_page_keeps_the_others_off},
            {"a_line_with_no_known_page_closes_nothing_and_says_so", t_a_line_with_no_known_page_closes_nothing_and_says_so},
            {"no_press_unless_understood", t_no_press_unless_understood})
