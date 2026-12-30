#include <stdio.h>
#include <string.h>

#include "apps/club/clubd/tests/page_press_ask_sheet_kit.h"
#include "ctest/ctest.h"

enum {
    CHANGE_TEXT,
    CHANGE_BUTTON_ADDRESS,
    CHANGE_PICTURE_NAME,
    CHANGE_PICTURE_ORDER,
    CHANGE_PICTURE_ADDRESS,
    CHANGE_EVENT_TITLE,
    CHANGE_START,
    CHANGE_END,
    CHANGE_ZONE,
    CHANGE_CHANNEL_NAME,
    CHANGE_OTHER_LAST_FOUR,
    CHANGE_SAME_LAST_FOUR,
    CHANGE_SWITCHED_OFF,
    CHANGE_PLAN_DAY,
    CHANGE_APPROVAL_ENDED,
    CHANGE_CASES
};

typedef bool (*change_fn)(const char *post);

typedef struct change_case {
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

static const change_case change_cases[CHANGE_CASES] = {
    [CHANGE_TEXT] = {change_text, "Lanterns at nine.|"},
    [CHANGE_BUTTON_ADDRESS] = {change_button, "|Button: https://club.example/tickets/paper-lanterns-01-18/|"},
    [CHANGE_PICTURE_NAME] = {change_picture_name, "|Picture: tall (mark 19D3)|"},
    [CHANGE_PICTURE_ORDER] = {change_picture_order, "|Picture: wide (mark 19D3)|Picture: poster (mark BED9)|"},
    [CHANGE_PICTURE_ADDRESS] = {change_picture_address, "|Picture: poster (mark 97A0)|"},
    [CHANGE_EVENT_TITLE] = {change_title, "|Event: Paper Lantern2|"},
    [CHANGE_START] = {change_start, "|Starts: Monday, 18 January 2027 at 22:30|"},
    [CHANGE_END] = {change_end, "|Ends: Tuesday, 19 January 2027 at 00:30|"},
    [CHANGE_ZONE] = {change_zone, "|Starts: Monday, 18 January 2027 at 22:30|"},
    [CHANGE_CHANNEL_NAME] = {change_channel_name, "Channel: tg_news|"},
    [CHANGE_OTHER_LAST_FOUR] = {change_other_chat, "(chat ending in 7770), as a feed post (mark "},
    [CHANGE_SAME_LAST_FOUR] = {change_same_digits, "(chat ending in 7776), as a feed post (mark 0221)|"},
    [CHANGE_SWITCHED_OFF] = {change_switch_off, "|After your yes: nothing goes out while publishing is switched off"},
    [CHANGE_PLAN_DAY] = {change_plan_day, "|Proposed: Saturday, 16 January 2027 at 10:30,"},
    [CHANGE_APPROVAL_ENDED] = {change_approval_ended, "|Button: https://club.example/tickets/paper-lanterns-01-18/|"},
};

static bool change_keep_before(void) {
    if (!sheet_kit_ask(change_post)) return false;
    memcpy(change_before_lines, sheet_kit_lines, sizeof change_before_lines);
    memcpy(change_before_hash, sheet_kit_hash, sizeof change_before_hash);
    return true;
}

static void t_time_alone_changes_no_line(ctest_t *test) {
    CHECK(test, clubd_sheet_kit_start() && sheet_kit_event(change_post) && change_keep_before());
    CHECK(test, change_sync() && sheet_kit_ask(change_post));
    CHECK_EQ_STR(test, sheet_kit_lines, change_before_lines);
    CHECK_EQ_STR(test, sheet_kit_hash, change_before_hash);
}

static void change_check(ctest_t *test, const change_case *one) {
    CHECK(test, clubd_sheet_kit_start() && sheet_kit_event(change_post) && change_keep_before());
    CHECK(test, strstr(change_before_lines, one->line) == NULL);
    CHECK(test, one->apply(change_post) && sheet_kit_ask(change_post));
    CHECK(test, strcmp(sheet_kit_hash, change_before_hash) != 0);
    CHECK(test, strcmp(sheet_kit_lines, change_before_lines) != 0);
    CHECK(test, strstr(sheet_kit_lines, one->line) != NULL);
}

static void t_change_text(ctest_t *test) {
    change_check(test, &change_cases[CHANGE_TEXT]);
}

static void t_change_button(ctest_t *test) {
    change_check(test, &change_cases[CHANGE_BUTTON_ADDRESS]);
}

static void t_change_picture_name(ctest_t *test) {
    change_check(test, &change_cases[CHANGE_PICTURE_NAME]);
}

static void t_change_picture_order(ctest_t *test) {
    change_check(test, &change_cases[CHANGE_PICTURE_ORDER]);
}

static void t_change_picture_address(ctest_t *test) {
    change_check(test, &change_cases[CHANGE_PICTURE_ADDRESS]);
}

static void t_change_title(ctest_t *test) {
    change_check(test, &change_cases[CHANGE_EVENT_TITLE]);
}

static void t_change_start(ctest_t *test) {
    change_check(test, &change_cases[CHANGE_START]);
}

static void t_change_end(ctest_t *test) {
    change_check(test, &change_cases[CHANGE_END]);
}

static void t_change_zone(ctest_t *test) {
    change_check(test, &change_cases[CHANGE_ZONE]);
}

static void t_change_channel_name(ctest_t *test) {
    change_check(test, &change_cases[CHANGE_CHANNEL_NAME]);
}

static void t_change_other_chat(ctest_t *test) {
    change_check(test, &change_cases[CHANGE_OTHER_LAST_FOUR]);
}

static void t_change_same_digits(ctest_t *test) {
    change_check(test, &change_cases[CHANGE_SAME_LAST_FOUR]);
}

static void t_change_switch_off(ctest_t *test) {
    change_check(test, &change_cases[CHANGE_SWITCHED_OFF]);
}

static void t_change_plan_day(ctest_t *test) {
    change_check(test, &change_cases[CHANGE_PLAN_DAY]);
}

static void t_change_approval_ended(ctest_t *test) {
    change_check(test, &change_cases[CHANGE_APPROVAL_ENDED]);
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
            {"text", t_change_text},
            {"button_address", t_change_button},
            {"picture_name", t_change_picture_name},
            {"picture_order", t_change_picture_order},
            {"picture_address", t_change_picture_address},
            {"event_title", t_change_title},
            {"start", t_change_start},
            {"end", t_change_end},
            {"zone", t_change_zone},
            {"channel_name", t_change_channel_name},
            {"other_last_four", t_change_other_chat},
            {"same_last_four", t_change_same_digits},
            {"switched_off", t_change_switch_off},
            {"plan_day", t_change_plan_day},
            {"approval_ended", t_change_approval_ended},
            {"test_place_is_not_the_live_one", t_test_place_is_not_the_live_one})
