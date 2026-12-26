#include <stdio.h>
#include <string.h>

#include "apps/club/clubd/tests/posts_kit.h"
#include "ctest/ctest.h"

enum {
    NEVER_LINES = 1024,
    NEVER_HOURS = 4,
    NEVER_IN_S = 10800,
    NEVER_HOUR_MS = 3600000,
    NEVER_MINUTE_MS = 60000,
    NEVER_SOON_S = 120,
    NEVER_AHEAD_S = 432000,
    NEVER_BROKEN = 99
};

static uint32_t never_sent_in_hours(void) {
    const uint32_t before = keys_kit_sent.posts;
    return posts_kit_run(NEVER_HOURS, NEVER_HOUR_MS) ? keys_kit_sent.posts - before : NEVER_BROKEN;
}

static bool never_refused_page(const char *words) {
    return page_kit_says("Refused by the channel. Ask Claude what the channel answered.") && page_kit_says(words);
}

typedef struct never_answer {
    const char *sent;
    const char *seen;
    bool stops;
    uint8_t reserved[7];
} never_answer;

static const never_answer never_answers[] = {{"Bad Request: CHAT_ADMIN_REQUIRED now", "ADMIN", .stops = false},
                                             {"chat_write_forbidden for this one", "forbidden", .stops = true},
                                             {"Q_Z", "Q Z", .stops = false},
                                             {"Forbidden: bot action=none was kicked", "kicked", .stops = false},
                                             {"0123456789abcdef0123456789abcdef is wrong here", "wrong here", .stops = false},
                                             {"\\u0417\\u0430\\u043f_\\u0440\\u0435", "\u0417\u0430\u043f", .stops = false},
                                             {"nope", "nope", .stops = false}};

static bool never_answered(const char *words) {
    static char answer[256];
    bool ran;
    const int written = snprintf(answer, sizeof answer, "{\"ok\":false,\"error_code\":400,\"description\":\"%s\"}", words);
    if (written <= 0 || (size_t)written >= sizeof answer || !posts_kit_open(0u)) return false;
    keys_kit_sent.wrong = answer;
    ran = posts_kit_plan(POSTS_KIT_WAITING, NEVER_SOON_S) && posts_kit_run(12u, NEVER_MINUTE_MS);
    keys_kit_sent.wrong = NULL;
    return ran;
}

static bool never_seen(const char *words) {
    if (!posts_kit_look("/posts", "page01") || page_kit_says(words)) return false;
    return posts_kit_look_at(POSTS_KIT_WAITING, "page01") && !page_kit_says(words);
}

static bool never_of_the_post(const char *action) {
    char words[160];
    (void)snprintf(words, sizeof words, "\"action\":\"%s\",\"post_id\":\"%s\"", action, posts_kit_numbers[POSTS_KIT_WAITING]);
    return posts_kit_call(words);
}

static void t_a_rewritten_answer_never_stands_there(ctest_t *test) {
    for (size_t index = 0; index < sizeof never_answers / sizeof *never_answers; index++) {
        CHECK(test, never_answered(never_answers[index].sent));
        CHECK(test, posts_kit_look("/posts", "page01") && page_kit_says(never_answers[index].stops ? "Stopped" : "Refused by the channel."));
        CHECK(test, posts_kit_look_at(POSTS_KIT_WAITING, "page01"));
        CHECK(test, never_answers[index].stops ? page_kit_says("Waiting, the channel is stopped: ") : never_refused_page("Not sent"));
        CHECK(test, never_seen(never_answers[index].seen));
    }
}

static void t_what_becomes_of_a_refused_post_repeats_nothing(ctest_t *test) {
    CHECK(test, never_answered("Bad Request: CHAT_ADMIN_REQUIRED now"));
    CHECK(test, posts_kit_call("\"action\":\"switch_set\",\"channel\":1,\"enabled\":false"));
    CHECK(test, never_seen("ADMIN"));
    CHECK(test, never_of_the_post("withdraw") && never_seen("ADMIN"));
    CHECK(test, posts_kit_run(NEVER_HOURS, NEVER_HOUR_MS) && never_seen("ADMIN"));
}

typedef struct never_hold {
    const char *change;
    uint32_t after_s;
    uint32_t minutes;
} never_hold;

static const char never_no_address[] = "\"action\":\"route_ids_set\",\"route_id\":0,\"channel\":1,\"destinations\":[]";
static const never_hold never_holds[] = {
    {"\"action\":\"switch_set\",\"channel\":1,\"enabled\":false", NEVER_SOON_S, 12u},
    {"\"action\":\"switch_set\",\"channel\":1,\"enabled\":false", NEVER_IN_S, 1u},
    {"\"action\":\"channel_set\",\"channel\":1,\"mode\":1,\"enabled\":false,\"lang_count\":1,\"name\":\"tg_main\"", NEVER_SOON_S, 12u},
    {"\"action\":\"channel_set\",\"channel\":1,\"mode\":2,\"enabled\":true,\"lang_count\":1,\"name\":\"tg_main\"", NEVER_SOON_S, 12u},
    {"\"action\":\"channel_set\",\"channel\":1,\"mode\":3,\"enabled\":true,\"lang_count\":1,\"name\":\"tg_main\"", NEVER_SOON_S, 12u},
    {never_no_address, NEVER_IN_S, 1u}};

static bool never_held(const never_hold *hold) {
    return posts_kit_open(hold->after_s) && posts_kit_call(hold->change) && posts_kit_run(hold->minutes, NEVER_MINUTE_MS);
}

static void t_only_what_goes_out_says_so(ctest_t *test) {
    for (size_t index = 0; index < sizeof never_holds / sizeof *never_holds; index++) {
        CHECK(test, never_held(&never_holds[index]));
        CHECK(test, posts_kit_look_at(POSTS_KIT_WAITING, "page01") && !page_kit_says("\"Goes out\""));
    }
}

static bool never_quiet(void) {
    char words[120];
    const long long today = (long long)((hostsim_wall_ms(&clubd_kit_sim) / 1000 + 7200) / 86400);
    for (long long day = today; day < today + 2; day++) {
        (void)snprintf(words, sizeof words, "\"action\":\"rule_set\",\"kind\":\"quiet_date_add\",\"local_day\":%lld", day);
        if (!posts_kit_call(words)) return false;
    }
    return posts_kit_run(1u, NEVER_MINUTE_MS);
}

static void t_a_quiet_day_does_not_say_goes_out(ctest_t *test) {
    CHECK(test, posts_kit_open(NEVER_IN_S) && never_quiet());
    CHECK(test, posts_kit_look_at(POSTS_KIT_WAITING, "page01") && !page_kit_says("\"Goes out\"") && page_kit_says("\"Planned for\""));
}

static bool never_club_without_a_key(void) {
    static char lines[NEVER_LINES];
    char words[320];
    const char *place;
    const int written = snprintf(lines, sizeof lines, "PAGE_BLOCKS=on\n%s", keys_kit_lines);
    if (written <= 0 || (size_t)written >= sizeof lines || !page_kit_start(lines) || !page_kit_club() || !keys_kit_channel_ready()) return false;
    (void)snprintf(words, sizeof words, "\"action\":\"compose\",\"key\":\"nokey\",\"channel\":1,\"lang\":\"en\",\"brand\":1,\"start_utc\":%lld,"
                                        "\"text\":\"Never had a key for this one.\"", (long long)(hostsim_wall_ms(&clubd_kit_sim) / 1000) + NEVER_AHEAD_S);
    if (!keys_kit_call("caller01", "posting", words)) return false;
    place = strstr(keys_kit_reply, "post: ");
    if (place == NULL) return false;
    (void)snprintf(posts_kit_numbers[POSTS_KIT_WAITING], sizeof posts_kit_numbers[0], "%.32s", place + 6);
    return posts_kit_plan(POSTS_KIT_WAITING, NEVER_IN_S);
}

static void t_a_key_that_nobody_told_here_is_not_known(ctest_t *test) {
    CHECK(test, never_club_without_a_key() && posts_kit_look_at(POSTS_KIT_WAITING, "page01"));
    CHECK(test, page_kit_says("It is not known here whether the key for ") && !page_kit_says("\"Goes out\"") && !page_kit_says("Does not go out"));
    CHECK_EQ_U64(test, never_sent_in_hours(), 0u);
}

static void t_who_may_not_approve_is_not_told_to(ctest_t *test) {
    CHECK(test, posts_kit_open(NEVER_IN_S) && posts_kit_call(never_no_address) && posts_kit_run(1u, NEVER_MINUTE_MS));
    CHECK(test, posts_kit_look_at(POSTS_KIT_WAITING, "page01") && page_kit_says("then call schedule"));
    CHECK(test, posts_kit_call("\"action\":\"approvers_set\",\"person\":1,\"enabled\":false"));
    CHECK(test, posts_kit_look_at(POSTS_KIT_WAITING, "page01"));
    CHECK(test, !page_kit_says("approve it again") && !page_kit_says("call schedule"));
}

CTEST_SUITE("clubd_page_posts_never", {"a_rewritten_answer_never_stands_there", t_a_rewritten_answer_never_stands_there},
            {"what_becomes_of_a_refused_post_repeats_nothing", t_what_becomes_of_a_refused_post_repeats_nothing},
            {"only_what_goes_out_says_so", t_only_what_goes_out_says_so},
            {"a_quiet_day_does_not_say_goes_out", t_a_quiet_day_does_not_say_goes_out},
            {"a_key_that_nobody_told_here_is_not_known", t_a_key_that_nobody_told_here_is_not_known},
            {"who_may_not_approve_is_not_told_to", t_who_may_not_approve_is_not_told_to})
