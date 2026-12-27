#include <stdio.h>
#include <string.h>

#include "apps/club/clubd/tests/page_press_ask_sheet_kit.h"
#include "ctest/ctest.h"

enum { CHANGE_GROUPS = 5, CHANGE_GROUP = 3 };

typedef bool (*change_fn)(const char *post);

typedef struct change_case {
    const char *name;
    change_fn apply;
    const char *line;
} change_case;

static char change_before_lines[SHEET_KIT_LINES_BYTES];
static char change_before_hash[PAGE_ASK_HASH_HEX + 1];
static char change_post[POSTS_KIT_DIGITS + 1];

static bool change_sync(void) {
    return keys_kit_call("caller01", "sync", "\"action\":\"run\"") && sheet_kit_run(SHEET_KIT_HOUR_MS);
}

static bool change_places(const char *chat, const char *base) {
    static char words[SHEET_KIT_ARGS_BYTES];
    int written = snprintf(words, sizeof words,
                           "\"action\":\"route_ids_set\",\"route_id\":0,\"channel\":1,\"destinations\":"
                           "[{\"kind\":1,\"value\":\"%s\"},{\"kind\":8,\"value\":\"%s\"}]", chat, base);
    return written > 0 && (size_t)written < sizeof words && sheet_kit_call(words);
}

static bool change_text(const char *post) {
    return sheet_kit_on_post("edit", post, ",\"text\":\"Lanterns at nine.\"");
}

static bool change_button(const char *post) {
    (void)post;
    return change_places("-1009998887776", "https://club.example/tickets/");
}

static bool change_picture_name(const char *post) {
    sheet_kit_feed_now.variant = "tall";
    return change_sync() && sheet_kit_on_post("edit", post, ",\"text\":\"Paper Lanterns\",\"images\":[\"poster\",\"tall\"]");
}

static bool change_picture_order(const char *post) {
    return sheet_kit_on_post("edit", post, ",\"text\":\"Paper Lanterns\",\"images\":[\"wide\",\"poster\"]");
}

static bool change_picture_address(const char *post) {
    (void)post;
    sheet_kit_feed_now.path = "z.jpg";
    return change_sync();
}

static bool change_feed(const char *from, const char *other) {
    sheet_kit_feed_now.from = from;
    sheet_kit_feed_now.other = other;
    return change_sync();
}

static bool change_title(const char *post) {
    (void)post;
    return change_feed("Paper Lanterns", "Paper Lantern2");
}

static bool change_start(const char *post) {
    (void)post;
    return change_feed("T19:30", "T20:30");
}

static bool change_end(const char *post) {
    (void)post;
    return change_feed("T23:30", "T22:30");
}

static bool change_zone(const char *post) {
    (void)post;
    return sheet_kit_call("\"action\":\"rule_set\",\"kind\":\"zone\",\"std_offset_s\":10800,\"dst_offset_s\":14400,\"dst_start_month\":3,"
                          "\"dst_start_hour_utc\":1,\"dst_end_month\":10,\"dst_end_hour_utc\":1");
}

static bool change_channel_name(const char *post) {
    (void)post;
    return sheet_kit_call("\"action\":\"channel_set\",\"channel\":1,\"mode\":1,\"enabled\":true,\"lang_count\":1,\"name\":\"tg_news\"");
}

static bool change_other_chat(const char *post) {
    (void)post;
    return change_places("-1009998887770", "https://club.example/events/");
}

static bool change_same_digits(const char *post) {
    (void)post;
    return change_places("-1001118887776", "https://club.example/events/");
}

static bool change_switch_off(const char *post) {
    (void)post;
    return sheet_kit_call("\"action\":\"switch_set\",\"channel\":1,\"enabled\":false,\"old_publisher_stopped\":true");
}

static bool change_plan_day(const char *post) {
    (void)post;
    return sheet_kit_call("\"action\":\"rule_set\",\"kind\":\"cadence\",\"channel\":1,\"lead_s\":172800,\"min_gap_s\":0,"
                          "\"max_per_day\":3,\"pref_hour\":10,\"pref_minute\":30,\"quiet_weekdays\":0,"
                          "\"forbid_prices\":false,\"order_rank\":0");
}

static bool change_approval_ended(const char *post) {
    if (!sheet_kit_approve(post) || !change_button(post)) return false;
    if (sheet_kit_ask(post) || strstr(page_kit_reply, "cannot be approved as it is now") == NULL) return false;
    return sheet_kit_on_post("edit", post, ",\"text\":\"Paper Lanterns\"");
}

static const change_case change_cases[] = {
    {"text", change_text, "Lanterns at nine.|"},
    {"button address", change_button, "|Button: https://club.example/tickets/paper-lanterns-01-18/|"},
    {"picture name", change_picture_name, "|Picture: tall (mark 19D3)|"},
    {"picture order", change_picture_order, "|Picture: wide (mark 19D3)|Picture: poster (mark BED9)|"},
    {"picture address", change_picture_address, "|Picture: poster (mark 97A0)|"},
    {"event title", change_title, "|Event: Paper Lantern2|"},
    {"start", change_start, "|Starts: Monday, 18 January 2027 at 22:30|"},
    {"end", change_end, "|Ends: Tuesday, 19 January 2027 at 00:30|"},
    {"zone", change_zone, "|Starts: Monday, 18 January 2027 at 22:30|"},
    {"channel name", change_channel_name, "Channel: tg_news|"},
    {"other last four", change_other_chat, "(chat ending in 7770), as a feed post (mark "},
    {"same last four", change_same_digits, "(chat ending in 7776), as a feed post (mark 0221)|"},
    {"switched off", change_switch_off, "|After your yes: nothing goes out while publishing is switched off"},
    {"plan day", change_plan_day, "|Proposed: Saturday, 16 January 2027 at 10:30,"},
    {"approval ended", change_approval_ended, "|Button: https://club.example/tickets/paper-lanterns-01-18/|"},
};

static bool change_keep_before(void) {
    if (!sheet_kit_ask(change_post)) return false;
    memcpy(change_before_lines, sheet_kit_lines, sizeof change_before_lines);
    memcpy(change_before_hash, sheet_kit_hash, sizeof change_before_hash);
    return true;
}

static void t_time_alone_changes_no_line(ctest_t *test) {
    CHECK(test, sheet_kit_start() && sheet_kit_event(change_post) && change_keep_before());
    CHECK(test, change_sync() && sheet_kit_ask(change_post));
    CHECK_EQ_STR(test, sheet_kit_lines, change_before_lines);
    CHECK_EQ_STR(test, sheet_kit_hash, change_before_hash);
}

_Static_assert(sizeof change_cases / sizeof change_cases[0] == CHANGE_GROUPS * CHANGE_GROUP, "every case is in a group");

static void change_check(ctest_t *test, const change_case *one) {
    CHECK(test, strcmp(sheet_kit_hash, change_before_hash) != 0);
    CHECK(test, strcmp(sheet_kit_lines, change_before_lines) != 0);
    CHECK(test, strstr(sheet_kit_lines, one->line) != NULL);
    if (strstr(sheet_kit_lines, one->line) == NULL) printf("failed case: %s\n", one->name);
}

static void change_group(ctest_t *test, size_t group) {
    for (size_t index = group * CHANGE_GROUP; index < (group + 1u) * CHANGE_GROUP; index++) {
        const change_case *one = &change_cases[index];
        CHECK(test, sheet_kit_start() && sheet_kit_event(change_post) && change_keep_before());
        CHECK(test, strstr(change_before_lines, one->line) == NULL);
        CHECK(test, one->apply(change_post) && sheet_kit_ask(change_post));
        change_check(test, one);
    }
}

static void t_changes_text_and_pictures(ctest_t *test) {
    change_group(test, 0);
}

static void t_changes_pictures_and_title(ctest_t *test) {
    change_group(test, 1);
}

static void t_changes_times_and_zone(ctest_t *test) {
    change_group(test, 2);
}

static void t_changes_channel_and_place(ctest_t *test) {
    change_group(test, 3);
}

static void t_changes_switch_day_and_approval(ctest_t *test) {
    change_group(test, 4);
}

static void t_test_place_is_not_the_live_one(ctest_t *test) {
    CHECK(test, sheet_kit_start_bare() && sheet_kit_compose("bot", "Two words.", change_post) && change_keep_before());
    CHECK(test, strstr(change_before_lines, "|Bot: the REAL bot|") != NULL);
    CHECK(test, sheet_kit_call("\"action\":\"rule_set\",\"kind\":\"test_account\",\"channel\":1,\"enabled\":true"));
    CHECK(test, sheet_kit_ask(change_post));
    CHECK(test, strcmp(sheet_kit_hash, change_before_hash) != 0);
    CHECK(test, strstr(sheet_kit_lines, "|Bot: the TEST bot|") != NULL);
}

CTEST_SUITE("clubd_page_press_ask_sheet_change",
            {"time_alone_changes_no_line", t_time_alone_changes_no_line},
            {"text_and_pictures", t_changes_text_and_pictures}, {"pictures_and_title", t_changes_pictures_and_title},
            {"times_and_zone", t_changes_times_and_zone}, {"channel_and_place", t_changes_channel_and_place},
            {"switch_day_and_approval", t_changes_switch_day_and_approval},
            {"test_place_is_not_the_live_one", t_test_place_is_not_the_live_one})
