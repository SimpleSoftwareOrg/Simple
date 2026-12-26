#include <stdio.h>
#include <string.h>

#include "apps/club/clubd/tests/posts_kit.h"
#include "ctest/ctest.h"

enum {
    CLOCK_LINES = 1024,
    CLOCK_WORDS = 160,
    CLOCK_ADDRESS = 64,
    CLOCK_HASH_DIGITS = 64,
    CLOCK_HALF_PAST_MIDNIGHT = 1800052200,
    CLOCK_EIGHT_IN_THE_MORNING = 1800165600,
    CLOCK_JULY = 1815193800,
    CLOCK_AFTER_THE_CHANGE = 1806343200,
    CLOCK_SOON_S = 120,
    CLOCK_LATER_S = 1200,
    CLOCK_PAUSED_MS = 240000,
    CLOCK_SYNC_MS = 30000
};

static const char clock_due[] = "\"due_utc\":1800172800";
static const char clock_hash[] = "content_hash: ";
static char clock_lines[CLOCK_LINES];
static char clock_number[POSTS_KIT_DIGITS + 1];

static bool clock_open(bool has_zone) {
    const int written = snprintf(clock_lines, sizeof clock_lines, "PAGE_BLOCKS=on\n%s", keys_kit_lines);
    if (written <= 0 || (size_t)written >= sizeof clock_lines) return false;
    return has_zone ? posts_kit_club(clock_lines) : posts_kit_club_without_zone(clock_lines);
}

static bool clock_call(const char *words) {
    return keys_kit_call("caller01", "posting", words) && strstr(keys_kit_reply, "efused") == NULL;
}

static bool clock_take_number(const char *place, const char *mark) {
    if (place == NULL || strspn(place + strlen(mark), "0123456789abcdef") < POSTS_KIT_DIGITS) return false;
    memcpy(clock_number, place + strlen(mark), POSTS_KIT_DIGITS);
    clock_number[POSTS_KIT_DIGITS] = '\0';
    return true;
}

static bool clock_write(const char *key, int64_t start_utc) {
    static const char form[] = "\"action\":\"compose\",\"key\":\"%s\",\"channel\":1,\"lang\":\"en\",\"brand\":1,"
                               "\"start_utc\":%lld,\"text\":\"Late set for all.\"";
    static char words[CLOCK_LINES];
    (void)snprintf(words, sizeof words, form, key, (long long)start_utc);
    return clock_call(words) && clock_take_number(strstr(keys_kit_reply, "post: "), "post: ");
}

static bool clock_page(const char *words) {
    char address[CLOCK_ADDRESS];
    (void)snprintf(address, sizeof address, "/posts/%s", clock_number);
    return posts_kit_look(address, "page01") && page_kit_says(words);
}

static bool clock_called(const char *night, const char *date) {
    char words[CLOCK_WORDS];
    (void)snprintf(words, sizeof words, "'Late set for all' of %s on Tg main", night);
    return clock_page(words) && page_kit_says(date);
}

static bool clock_listed(const char *night) {
    char words[CLOCK_WORDS];
    (void)snprintf(words, sizeof words, "/posts/%s\",\"night\":\"%s\"", clock_number, night);
    return posts_kit_look("/posts", "page01") && page_kit_says(words);
}

static void clock_check_days(ctest_t *test) {
    CHECK(test, clock_write("late-0", CLOCK_AFTER_THE_CHANGE) && clock_write("late-1", CLOCK_HALF_PAST_MIDNIGHT));
    CHECK(test, clock_called("Fri 15 Jan", "\"Sat 16 Jan, 00:30\"") && clock_listed("Fri 15 Jan"));
    CHECK(test, clock_write("late-2", CLOCK_EIGHT_IN_THE_MORNING));
    CHECK(test, clock_called("Sun 17 Jan", "\"Sun 17 Jan, 08:00\"") && clock_listed("Sun 17 Jan"));
    CHECK(test, clock_write("late-july", CLOCK_JULY) && clock_called("Sat 10 Jul", "\"Sat 10 Jul, 07:30\""));
}

static void t_a_post_is_called_by_the_night_it_belongs_to(ctest_t *test) {
    CHECK(test, clock_open(true));
    clock_check_days(test);
}

static void t_without_a_zone_the_days_are_the_same(ctest_t *test) {
    CHECK(test, clock_open(false));
    clock_check_days(test);
}

static bool clock_about(const char *action, const char *rest) {
    static char words[CLOCK_LINES];
    (void)snprintf(words, sizeof words, "\"action\":\"%s\",\"post_id\":\"%s\"%s", action, clock_number, rest);
    return clock_call(words);
}

static bool clock_plan(const char *moment) {
    char rest[CLOCK_WORDS];
    char hash[CLOCK_HASH_DIGITS + 1];
    const char *place = clock_about("show", "") ? strstr(keys_kit_reply, clock_hash) : NULL;
    if (place == NULL || strspn(place + sizeof clock_hash - 1u, "0123456789abcdef") < CLOCK_HASH_DIGITS) return false;
    memcpy(hash, place + sizeof clock_hash - 1u, CLOCK_HASH_DIGITS);
    hash[CLOCK_HASH_DIGITS] = '\0';
    (void)snprintf(rest, sizeof rest, ",\"content_hash\":\"%s\"", hash);
    if (!clock_about("approve", rest)) return false;
    (void)snprintf(rest, sizeof rest, ",%s", moment);
    return clock_about("schedule", rest);
}

static void t_a_post_planned_over_the_change_of_the_clocks(ctest_t *test) {
    CHECK(test, clock_open(true) && clock_write("late-spring", CLOCK_AFTER_THE_CHANGE) && clock_plan("\"at\":\"2027-03-28 10:15\""));
    CHECK(test, clock_page("\"Goes out\"") && page_kit_says("\"Sunday, 28 March 2027 at 10:15\"") && page_kit_says("\"Mon 29 Mar, 21:00\""));
}

static void clock_check_pause(ctest_t *test, const char *planned) {
    CHECK(test, posts_kit_plan(POSTS_KIT_WAITING, CLOCK_LATER_S));
    keys_kit_sent.wrong = "{\"ok\":false,\"error_code\":429,\"description\":\"Too Many Requests\",\"parameters\":{\"retry_after\":3600}}";
    CHECK(test, posts_kit_plan(POSTS_KIT_EMOJI, CLOCK_SOON_S) && hostsim_run_for(&clubd_kit_sim, CLOCK_PAUSED_MS) == HOSTSIM_RUNNING);
    keys_kit_sent.wrong = NULL;
    CHECK(test, posts_kit_look_at(POSTS_KIT_WAITING, "page01") && page_kit_says(" asked for a pause until Fri 15 Jan, 11:"));
    CHECK(test, page_kit_says("\"Planned for\"") && page_kit_says(planned));
}

static void t_a_pause_ends_on_the_clock_of_the_club(ctest_t *test) {
    CHECK(test, clock_open(true));
    clock_check_pause(test, "\"Friday, 15 January 2027 at 10:4");
}

static void t_without_a_zone_a_pause_ends_at_the_same_time(ctest_t *test) {
    CHECK(test, clock_open(false));
    clock_check_pause(test, "\"Fri 15 Jan, 10:4");
}

static bool clock_moves(void) {
    const char *place;
    const char *next;
    if (!posts_kit_look("/posts", "page01")) return false;
    place = strstr(page_kit_reply, "\"heading\":\"Paper Lanterns\"");
    if (place == NULL) return false;
    for (next = strstr(page_kit_reply, "\"open\":\"/posts/"); next != NULL && next < place; next = strstr(next + 1, "\"open\":\"/posts/")) {
        if (!clock_take_number(next, "\"open\":\"/posts/")) return false;
    }
    if (!clock_plan(clock_due)) return false;
    keys_kit_sent.nights = NULL;
    return keys_kit_call("caller01", "sync", "\"action\":\"run\"") && hostsim_run_for(&clubd_kit_sim, CLOCK_SYNC_MS) == HOSTSIM_RUNNING;
}

static void clock_check_moved(ctest_t *test, const char *new_time) {
    CHECK(test, clock_moves() && clock_page("event was moved from Monday, 18 January 2027 at ") && page_kit_says(new_time));
    CHECK(test, !page_kit_says("which this page does not show") && !page_kit_says("start_utc"));
}

static void t_a_moved_event_names_both_times(ctest_t *test) {
    CHECK(test, clock_open(true));
    clock_check_moved(test, " to Saturday, 16 January 2027 at 21:30 after this post was written");
}

static void t_without_a_zone_a_moved_event_names_both_times_in_utc(ctest_t *test) {
    CHECK(test, clock_open(false));
    clock_check_moved(test, " UTC to Saturday, 16 January 2027 at 19:30 UTC after this post was written");
}

CTEST_SUITE("clubd_page_posts_clock", {"a_post_is_called_by_the_night_it_belongs_to", t_a_post_is_called_by_the_night_it_belongs_to},
            {"without_a_zone_the_days_are_the_same", t_without_a_zone_the_days_are_the_same},
            {"a_post_planned_over_the_change_of_the_clocks", t_a_post_planned_over_the_change_of_the_clocks},
            {"a_pause_ends_on_the_clock_of_the_club", t_a_pause_ends_on_the_clock_of_the_club},
            {"without_a_zone_a_pause_ends_at_the_same_time", t_without_a_zone_a_pause_ends_at_the_same_time},
            {"a_moved_event_names_both_times", t_a_moved_event_names_both_times},
            {"without_a_zone_a_moved_event_names_both_times_in_utc", t_without_a_zone_a_moved_event_names_both_times_in_utc})
