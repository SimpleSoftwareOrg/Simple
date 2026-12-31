#include <stdio.h>
#include <string.h>

#include "apps/club/app/tests/club_life_google.h"
#include "apps/club/app/tests/club_life_kit.h"
#include "apps/club/app/tests/club_order_kit.h"
#include "ctest/ctest.h"

enum {
    NUMBERS_HAS = CLUB_LIFE_HAS_CALENDAR | CLUB_LIFE_HAS_PICTURES | CLUB_LIFE_HAS_GOOGLE,
    NUMBERS_CALLS = 14,
    NUMBERS_LEAD_S = 120,
    NUMBERS_PERIOD_S = 3600,
    NUMBERS_FILE_BYTES = 4096
};

static const char numbers_post[] = "a499e880799111b30ed3336c57eb22ac";
static const char numbers_answer[] =
    "{\"name\":\"accounts/104200000000000031007/locations/208400000000000062014/localPosts/live1\",\"state\":\"LIVE\"}";
static const char numbers_echo[] = "{\"name\":\"accounts/104200000000000031007/locations/208400000000000062014/localPosts/live1\","
                                   "\"state\":\"LIVE\",\"note\":\"fake-access\"}";
static const char numbers_lines[] =
    "GBP_ACCOUNT_ID=104200000000000031007\nGBP_ACCOUNT_ID_HOSTS=mybusiness.googleapis.com\n"
    "GBP_LOCATION_ID=208400000000000062014\nGBP_LOCATION_ID_HOSTS=mybusiness.googleapis.com\n";
static const char numbers_route[] =
    "\"action\":\"route_ids_set\",\"route_id\":0,\"channel\":3,\"destinations\":["
    "{\"kind\":3,\"value\":\"104200000000000031007\"},{\"kind\":4,\"value\":\"208400000000000062014\"},"
    "{\"kind\":8,\"value\":\"https://club.example/events/\"}]";

static const char numbers_source[] =
    "\"action\":\"source_set\",\"source\":\"reviews\",\"enabled\":true,\"period_s\":3600,"
    "\"account_id\":\"104200000000000031007\",\"location_id\":\"208400000000000062014\"";
static const char numbers_review[] =
    "{\"reviews\":[{\"reviewId\":\"rv-life-1\",\"name\":\"accounts/104200000000000031007/locations/"
    "208400000000000062014/reviews/rv-life-1\",\"starRating\":\"FIVE\",\"comment\":\"a kind word\","
    "\"updateTime\":\"2099-01-01T00:00:00Z\"}]}";

static const hostsim_serve_ops *numbers_others;
static const char *numbers_said;
static uint32_t numbers_paths;
static uint32_t numbers_polls;
static char numbers_file[NUMBERS_FILE_BYTES];

static bool numbers_has(core_str_t text, const char *words) {
    return core_str_find(text, core_str_from_cstr(words)) != CORE_NPOS;
}

static https_outcome numbers_page(const https_exchange *call, https_reply *reply) {
    numbers_polls++;
    memcpy(call->answer, numbers_review, sizeof numbers_review - 1u);
    reply->exchanged = 1u;
    reply->status = 200u;
    reply->body_len = sizeof numbers_review - 1u;
    return HTTPS_ANSWERED;
}

static https_outcome numbers_serve(void *context, const https_exchange *call, https_reply *reply) {
    size_t length = strlen(numbers_said);
    https_outcome outcome = HTTPS_ANSWERED;
    if (numbers_has(call->wire->path, "/locations/208400000000000062014/reviews")) return numbers_page(call, reply);
    outcome = numbers_others->serve(context, call, reply);
    if (!numbers_has(call->wire->host, "mybusiness.googleapis.com") || call->wire->body.len == 0u) return outcome;
    if (numbers_has(call->wire->path, "/accounts/104200000000000031007/locations/208400000000000062014/")) numbers_paths++;
    memcpy(call->answer, numbers_said, length);
    reply->body_len = length;
    return outcome;
}

static bool numbers_add_lines(void) {
    ports_kfs_t files = simfs_port(&club_sim_host.secret_fs);
    core_str_t name = core_str_from_cstr("credentials");
    size_t length = 0;
    if (files.ops->read_all(files.ctx, name, (ports_room_t){numbers_file, sizeof numbers_file}, &length) != PORTS_KFS_OK) return false;
    if (length + sizeof numbers_lines > sizeof numbers_file) return false;
    memcpy(numbers_file + length, numbers_lines, sizeof numbers_lines - 1u);
    return files.ops->replace(files.ctx, name, (ports_bytes_t){numbers_file, length + sizeof numbers_lines - 1u}, 0600) == PORTS_KFS_OK;
}

static void numbers_prepare(ctest_t *test) {
    CHECK(test, club_life_start(NUMBERS_HAS));
    for (uint32_t number = 0; number < NUMBERS_CALLS; number++) {
        CHECK(test, club_life_setup(number));
    }
    CHECK(test, club_life_google_setup() && club_life_call("posting", numbers_route));
    CHECK(test, club_life_call("posting", "\"action\":\"rule_set\",\"kind\":\"week_batch_remove\",\"channel\":3"));
    club_order_world_picture(1, "night.jpg");
    club_order_world_set(1, 0, "published");
}

static const hostsim_serve_ops numbers_serve_ops = {.serve = numbers_serve};

static void numbers_open(ctest_t *test, const char *said) {
    numbers_prepare(test);
    CHECK(test, club_life_call("sync", "\"action\":\"run\"") && club_life_pass(60));
    CHECK(test, club_sim_stopped() && numbers_add_lines() && club_sim_again());
    numbers_said = said;
    numbers_paths = 0;
    numbers_polls = 0;
    numbers_others = club_sim_host.config.serve;
    club_sim_host.config.serve = &numbers_serve_ops;
}

static void numbers_send(ctest_t *test) {
    CHECK(test, club_life_approve(numbers_post));
    CHECK(test, club_life_schedule(numbers_post, NUMBERS_LEAD_S));
    CHECK(test, club_life_pass(2u * NUMBERS_LEAD_S));
    CHECK_EQ_U64(test, club_life_google.posts, 1);
    CHECK_EQ_U64(test, numbers_paths, 1);
    CHECK(test, club_life_show(numbers_post) && strstr(club_life_reply(), "state=live") != NULL);
}

static void club_life_google_numbers_among_the_keys_need_no_look(ctest_t *test) {
    numbers_open(test, numbers_answer);
    numbers_send(test);
    CHECK_EQ_U64(test, club_life_google.others, 0);
}

static void club_life_google_numbers_a_token_in_the_answer_still_needs_a_look(ctest_t *test) {
    numbers_open(test, numbers_echo);
    numbers_send(test);
    CHECK_EQ_U64(test, club_life_google.others, 1);
}

static void club_life_google_numbers_posts_and_reviews_share_the_key_and_the_numbers(ctest_t *test) {
    numbers_open(test, numbers_answer);
    CHECK(test, club_life_call("inbox", numbers_source));
    CHECK(test, club_life_pass(NUMBERS_LEAD_S));
    CHECK_EQ_U64(test, numbers_polls, 1);
    CHECK_EQ_U64(test, club_life_google.tokens, 1);
    CHECK(test, club_life_call("inbox", "\"action\":\"waiting\""));
    CHECK(test, strstr(club_life_reply(), "waiting=1") != NULL);
    CHECK(test, club_sim_stopped() && club_sim_again());
    numbers_send(test);
    CHECK_EQ_U64(test, club_life_google.others, 0);
    CHECK_EQ_U64(test, club_life_google.tokens, 2);
    CHECK(test, club_life_pass(NUMBERS_PERIOD_S));
    CHECK_EQ_U64(test, numbers_polls, 2);
    CHECK_EQ_U64(test, club_life_google.posts, 1);
}

CTEST_SUITE("club_life_google_numbers",
            {"among_the_keys_need_no_look", club_life_google_numbers_among_the_keys_need_no_look},
            {"a_token_in_the_answer_still_needs_a_look", club_life_google_numbers_a_token_in_the_answer_still_needs_a_look},
            {"posts_and_reviews_share_the_key_and_the_numbers",
             club_life_google_numbers_posts_and_reviews_share_the_key_and_the_numbers})
