#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "apps/club/app/club_app.h"
#include "apps/club/clubd/clubd_page_blocks_desk.h"
#include "apps/club/clubd/press_ends/press_ends_wait.h"
#include "apps/club/clubd/tests/page_kit.h"
#include "ctest/ctest.h"

enum { WITH_TEXT_BYTES = 8192, WITH_TARGET_BYTES = 1024, WITH_SHORT_BYTES = 128, WITH_MOST_MS = 400, WITH_LATER_MS = 300 };
enum { WITH_ORDERS = 3, WITH_PEOPLE = 4, WITH_MANY = 200, WITH_SLOW_MS = 100, WITH_ROUND_MS = 20, WITH_REST_MS = 61000 };

static const char WITH_ON[] = "PAGE_BLOCKS=on\nPAGE_PRESS=knowhow\n";
static const char WITH_NUMBER[] = "000102030405060708090a0b0c0d0e0f";
static const char WITH_STRANGE[] = "ffeeddccbbaa99887766554433221100";
static const char *const with_tokens[WITH_PEOPLE] = {"page01", "page02", "page03", "page04"};

static char with_text[WITH_TEXT_BYTES];
static char with_target[WITH_TARGET_BYTES];
static char with_holds[WITH_SHORT_BYTES];
static char with_held[PAGE_KIT_REPLY_BYTES];
static uint32_t with_article;

static bool with_start(void) {
    static const char words[] = "\"action\":\"create\",\"title\":\"Closing\",\"body\":\"Count the till.\"";
    char need[WITH_SHORT_BYTES];
    if (!page_kit_start(WITH_ON) || !page_kit_club() || !keys_kit_call("caller01", "knowhow", words)) return false;
    const char *said = strstr(keys_kit_reply, "Created article ");
    with_article = said == NULL ? 0 : (uint32_t)strtoul(said + strlen("Created article "), NULL, 10);
    (void)snprintf(need, sizeof need, "\"action\":\"require\",\"everyone\":true,\"article\":%u", with_article);
    return with_article != 0 && keys_kit_call("caller01", "knowhow", need);
}

static uint32_t with_press_at(uint64_t later_ms, const char *number, const char *seen) {
    char body[2 * WITH_SHORT_BYTES];
    core_buf_t text;
    const int written = snprintf(body, sizeof body, "{\"tap\":\"knowhow.read\",\"thing\":\"%u\",\"seen\":\"%s\",\"number\":\"%s\"}", with_article, seen,
                                 number);
    if (written <= 0 || (size_t)written >= sizeof body || !core_buf_init(&text, with_text, sizeof with_text)) return 0;
    core_buf_put_str(&text, core_str_from_cstr("POST /press HTTP/1.1\r\nSec-Fetch-Site: same-origin\r\nOrigin: https://club.example.org\r\n"
                                               "Host: club.example.org\r\nContent-Type: application/json\r\nContent-Length: "));
    core_buf_put_u64(&text, strlen(body));
    core_buf_put_str(&text, core_str_from_cstr("\r\nCf-Access-Jwt-Assertion: "));
    core_buf_put_str(&text, hostsim_token("page02"));
    core_buf_put_str(&text, core_str_from_cstr("\r\n\r\n"));
    core_buf_put_str(&text, core_str_from_cstr(body));
    if (core_buf_overflow(&text)) return 0;
    const uint32_t client = hostsim_client_at(&clubd_kit_sim, hostsim_now(&clubd_kit_sim) + later_ms, with_text, core_buf_len(&text) & UINT32_MAX);
    return hostsim_client_pages(&clubd_kit_sim, client) ? client : 0;
}

static uint32_t with_ask(const char *number, const char *mark, const char *token_name) {
    (void)snprintf(with_target, sizeof with_target, "/look?at=/knowhow/%u&from=/knowhow/%u%s%s&wide=412&line=38&was=%s", with_article, with_article, mark,
                   with_holds, number);
    return page_kit_ask(with_target, token_name);
}

static uint32_t with_wait(uint32_t client) {
    const uint64_t began = hostsim_now(&clubd_kit_sim);
    while (hostsim_body_of(&clubd_kit_sim, client).len == 0) {
        if (hostsim_now(&clubd_kit_sim) > began + WITH_MOST_MS || hostsim_run_for(&clubd_kit_sim, 1) != HOSTSIM_RUNNING) return 0;
    }
    return page_kit_status(client) == 200 ? (uint32_t)(hostsim_now(&clubd_kit_sim) - began) : 0;
}

static bool with_keeps_the_page(void) {
    unsigned weight[4];
    with_holds[0] = '\0';
    (void)snprintf(with_target, sizeof with_target, "/look?at=/knowhow/%u&wide=412&line=38", with_article);
    if (page_kit_get(with_target, "page02") != 200) return false;
    const char *stamp = strstr(page_kit_reply, "\"stamp\":\"");
    const char *surface = strstr(page_kit_reply, "\"surface\":\"");
    const char *found = strstr(page_kit_reply, "\"weight\":[");
    if (stamp == NULL || surface == NULL || found == NULL) return false;
    if (sscanf(found, "\"weight\":[%u,%u,%u,%u]", &weight[0], &weight[1], &weight[2], &weight[3]) != 4) return false;
    stamp += strlen("\"stamp\":\"");
    surface += strlen("\"surface\":\"");
    (void)snprintf(with_holds, sizeof with_holds, "&holds=%.*s.%.*s.%u.%u.%u.%u", (int)strcspn(surface, "\""), surface, (int)strcspn(stamp, "\""), stamp,
                   weight[0], weight[1], weight[2], weight[3]);
    return true;
}

static void with_hide_mark(void) {
    char *live = strstr(page_kit_reply, "\"live\":\"");
    if (live != NULL) memset(live, ' ', strcspn(live, ","));
}

static bool with_head_says(const char *text) {
    const char *end = strchr(page_kit_reply, '\n');
    const char *found = strstr(page_kit_reply, text);
    return end != NULL && found != NULL && found < end;
}

static uint32_t with_look_alone(const char *number, const char *mark, const char *token_name) {
    clubd_kit_sim.client_count = keys_kit_held;
    const uint32_t client = with_ask(number, mark, token_name);
    return client == 0 ? 0 : with_wait(client);
}

static bool with_both(uint32_t order, uint32_t *press, uint32_t *look) {
    clubd_kit_sim.client_count = keys_kit_held;
    if (order == 0) *press = with_press_at(0, WITH_NUMBER, "1");
    *look = with_ask(WITH_NUMBER, "?with=press", "page02");
    if (order > 0) *press = with_press_at(order == 1 ? 0 : WITH_ROUND_MS, WITH_NUMBER, "1");
    return *press != 0 && *look != 0;
}

static void with_check_same_page(ctest_t *test, const char *when) {
    CHECK(test, with_look_alone(WITH_NUMBER, "", "page02") > 0);
    with_hide_mark();
    CHECK_EQ_STR(test, strcmp(page_kit_reply, with_held) == 0 ? "" : when, "");
}

static void t_the_look_that_goes_with_a_press_brings_the_page_after_it(ctest_t *test) {
    for (uint32_t order = 0; order < WITH_ORDERS; order++) {
        uint32_t press = 0;
        uint32_t look = 0;
        CHECK(test, with_start() && with_keeps_the_page() && with_both(order, &press, &look));
        CHECK(test, with_wait(look) > 0);
        CHECK(test, with_head_says("\"how\":\"stay\"") && with_head_says("\"outcome\":\"done\",\"words\":\"Marked as read.\""));
        with_hide_mark();
        (void)snprintf(with_held, sizeof with_held, "%s", page_kit_reply);
        CHECK_EQ_I64(test, hostsim_run_for(&clubd_kit_sim, WITH_ROUND_MS), HOSTSIM_RUNNING);
        CHECK(test, core_str_find(hostsim_body_of(&clubd_kit_sim, press), core_str_from_cstr("\"outcome\":\"done\"")) != CORE_NPOS);
        with_check_same_page(test, "at once");
        CHECK_EQ_I64(test, hostsim_run_for(&clubd_kit_sim, WITH_LATER_MS), HOSTSIM_RUNNING);
        with_check_same_page(test, "later");
    }
}

static void t_a_refused_press_is_told_at_once_with_its_words(ctest_t *test) {
    char arguments[WITH_SHORT_BYTES];
    CHECK(test, with_start());
    (void)snprintf(arguments, sizeof arguments, "\"action\":\"update\",\"article\":%u,\"body\":\"Count it twice.\"", with_article);
    CHECK(test, keys_kit_call("caller01", "knowhow", arguments));
    clubd_kit_sim.client_count = keys_kit_held;
    const uint32_t look = with_ask(WITH_NUMBER, "?with=press", "page02");
    CHECK(test, look != 0 && with_press_at(0, WITH_NUMBER, "1") != 0);
    const uint32_t waited = with_wait(look);
    CHECK(test, waited > 0 && waited < PRESS_ENDS_WAIT_MS);
    CHECK(test, with_head_says("\"outcome\":\"refused\",\"words\":\"Not marked as read"));
}

static void t_a_press_that_never_comes_is_waited_for_a_moment_only(ctest_t *test) {
    CHECK(test, with_start());
    const uint32_t plain = with_look_alone(WITH_NUMBER, "", "page02");
    CHECK(test, plain > 0 && plain < WITH_ROUND_MS && with_head_says("\"outcome\":\"unknown\""));
    const uint32_t waited = with_look_alone(WITH_NUMBER, "?with=press", "page02");
    CHECK(test, with_head_says("\"outcome\":\"unknown\""));
    CHECK(test, waited >= PRESS_ENDS_WAIT_MS && waited < WITH_SLOW_MS);
    CHECK_EQ_U64(test, hostsim_said(&clubd_kit_sim, "slow answer: page"), 0);
}

static void t_the_press_of_another_person_is_as_one_that_never_was(ctest_t *test) {
    uint32_t press = 0;
    uint32_t look = 0;
    CHECK(test, with_start() && with_both(0, &press, &look) && with_wait(look) > 0 && with_head_says("\"outcome\":\"done\""));
    const uint32_t other = with_look_alone(WITH_NUMBER, "?with=press", "page01");
    CHECK(test, other >= PRESS_ENDS_WAIT_MS);
    CHECK(test, with_head_says("\"outcome\":\"unknown\""));
    CHECK_EQ_U64(test, with_look_alone(WITH_STRANGE, "?with=press", "page01"), other);
}

static void t_a_press_sent_again_counts_once_and_brings_the_page_at_once(ctest_t *test) {
    uint32_t press = 0;
    uint32_t look = 0;
    CHECK(test, with_start() && with_both(0, &press, &look) && with_wait(look) > 0);
    const uint64_t next = evhost_next_seq(&clubd_kit_sim.memory.host, CLUB_HOUSE);
    CHECK(test, with_both(0, &press, &look));
    const uint32_t waited = with_wait(look);
    CHECK(test, waited > 0 && waited < WITH_ROUND_MS && with_head_says("\"outcome\":\"done\""));
    CHECK_EQ_U64(test, evhost_next_seq(&clubd_kit_sim.memory.host, CLUB_HOUSE), next);
}

static void t_three_may_wait_and_the_fourth_is_answered_at_once(ctest_t *test) {
    uint32_t looks[WITH_PEOPLE];
    CHECK(test, with_start());
    clubd_kit_sim.client_count = keys_kit_held;
    for (uint32_t person = 0; person < WITH_PEOPLE; person++) {
        looks[person] = with_ask(WITH_STRANGE, "?with=press", with_tokens[person]);
        CHECK(test, looks[person] != 0);
    }
    CHECK_EQ_I64(test, hostsim_run_for(&clubd_kit_sim, WITH_ROUND_MS), HOSTSIM_RUNNING);
    for (uint32_t person = 0; person < WITH_PEOPLE; person++) {
        CHECK_EQ_U64(test, hostsim_body_of(&clubd_kit_sim, looks[person]).len > 0, person >= PRESS_ENDS_WAITERS);
    }
    CHECK_EQ_I64(test, hostsim_run_for(&clubd_kit_sim, WITH_SLOW_MS), HOSTSIM_RUNNING);
    for (uint32_t person = 0; person < WITH_PEOPLE; person++) CHECK_EQ_U64(test, page_kit_status(looks[person]), 200);
}

static void t_looks_that_were_closed_keep_no_place(ctest_t *test) {
    CHECK(test, with_start());
    clubd_kit_sim.client_count = keys_kit_held;
    for (uint32_t person = 0; person < PRESS_ENDS_WAITERS; person++) {
        const uint32_t look = with_ask(WITH_STRANGE, "?with=press", with_tokens[person]);
        CHECK(test, look != 0 && hostsim_client_reset(&clubd_kit_sim, look, hostsim_now(&clubd_kit_sim) + WITH_ROUND_MS));
    }
    CHECK_EQ_I64(test, hostsim_run_for(&clubd_kit_sim, WITH_ROUND_MS + 1), HOSTSIM_RUNNING);
    const uint32_t next = with_ask(WITH_STRANGE, "?with=press", with_tokens[PRESS_ENDS_WAITERS]);
    CHECK_EQ_I64(test, hostsim_run_for(&clubd_kit_sim, WITH_ROUND_MS), HOSTSIM_RUNNING);
    CHECK(test, next != 0 && hostsim_body_of(&clubd_kit_sim, next).len == 0);
    CHECK(test, with_wait(next) > 0);
}

static void t_a_newer_look_of_the_same_person_ends_the_waiting(ctest_t *test) {
    CHECK(test, with_start());
    clubd_kit_sim.client_count = keys_kit_held;
    const uint32_t first = with_ask(WITH_NUMBER, "?with=press", "page02");
    CHECK_EQ_I64(test, hostsim_run_for(&clubd_kit_sim, WITH_ROUND_MS), HOSTSIM_RUNNING);
    CHECK(test, first != 0 && hostsim_body_of(&clubd_kit_sim, first).len == 0);
    const uint32_t second = with_ask(WITH_STRANGE, "?with=press", "page02");
    CHECK_EQ_I64(test, hostsim_run_for(&clubd_kit_sim, WITH_ROUND_MS), HOSTSIM_RUNNING);
    CHECK_EQ_U64(test, page_kit_status(first), 200);
    CHECK(test, second != 0 && hostsim_body_of(&clubd_kit_sim, second).len == 0);
    CHECK(test, with_wait(second) > 0);
}

static void t_many_waiting_looks_of_one_person_hold_up_nobody(ctest_t *test) {
    CHECK(test, with_start());
    const uint32_t alone = with_look_alone(WITH_STRANGE, "", "page01");
    for (uint32_t index = 0; index < WITH_MANY; index++) {
        clubd_kit_sim.client_count = keys_kit_held;
        for (uint32_t ahead = 0; ahead < PRESS_ENDS_WAITERS; ahead++) CHECK(test, with_ask(WITH_STRANGE, "?with=press", "page02") != 0);
        const uint32_t other = with_ask(WITH_STRANGE, "", "page01");
        const uint32_t waited = other == 0 ? 0 : with_wait(other);
        CHECK(test, waited > 0 && waited <= alone + PRESS_ENDS_WAITERS);
        CHECK_EQ_I64(test, hostsim_run_for(&clubd_kit_sim, WITH_REST_MS), HOSTSIM_RUNNING);
        CHECK_EQ_U64(test, page_kit_open(), 0);
    }
}

static void t_a_waiting_look_is_answered_before_an_exchange(ctest_t *test) {
    const root_memory *memory = &clubd_kit_sim.memory;
    CHECK(test, with_start());
    clubd_kit_sim.client_count = keys_kit_held;
    const uint32_t look = with_ask(WITH_NUMBER, "?with=press", "page02");
    CHECK_EQ_I64(test, hostsim_run_for(&clubd_kit_sim, WITH_ROUND_MS), HOSTSIM_RUNNING);
    CHECK(test, look != 0 && !root_rests(memory) && root_calm(memory));
    CHECK_EQ_I64(test, hostsim_run_for(&clubd_kit_sim, WITH_SLOW_MS), HOSTSIM_RUNNING);
    CHECK(test, root_rests(memory) && page_kit_status(look) == 200);
}

static bool with_after_one_press(page_kit_record *record, bool also) {
    if (!with_start() || with_press_at(0, WITH_NUMBER, "1") == 0) return false;
    if (also && with_ask(WITH_NUMBER, "?with=press", "page02") == 0) return false;
    return hostsim_run_for(&clubd_kit_sim, WITH_MOST_MS) == HOSTSIM_RUNNING && page_kit_stop(record);
}

static void t_the_look_changes_neither_log_nor_state(ctest_t *test) {
    static page_kit_record without;
    static page_kit_record with;
    CHECK(test, with_after_one_press(&without, false));
    CHECK(test, with_after_one_press(&with, true));
    CHECK_EQ_MEM(test, &with, sizeof with, &without, sizeof without);
}

CTEST_SUITE("clubd_page_press_with",
            {"the_look_that_goes_with_a_press_brings_the_page_after_it", t_the_look_that_goes_with_a_press_brings_the_page_after_it},
            {"a_refused_press_is_told_at_once_with_its_words", t_a_refused_press_is_told_at_once_with_its_words},
            {"a_press_that_never_comes_is_waited_for_a_moment_only", t_a_press_that_never_comes_is_waited_for_a_moment_only},
            {"the_press_of_another_person_is_as_one_that_never_was", t_the_press_of_another_person_is_as_one_that_never_was},
            {"a_press_sent_again_counts_once_and_brings_the_page_at_once", t_a_press_sent_again_counts_once_and_brings_the_page_at_once},
            {"three_may_wait_and_the_fourth_is_answered_at_once", t_three_may_wait_and_the_fourth_is_answered_at_once},
            {"looks_that_were_closed_keep_no_place", t_looks_that_were_closed_keep_no_place},
            {"a_newer_look_of_the_same_person_ends_the_waiting", t_a_newer_look_of_the_same_person_ends_the_waiting},
            {"many_waiting_looks_of_one_person_hold_up_nobody", t_many_waiting_looks_of_one_person_hold_up_nobody},
            {"a_waiting_look_is_answered_before_an_exchange", t_a_waiting_look_is_answered_before_an_exchange},
            {"the_look_changes_neither_log_nor_state", t_the_look_changes_neither_log_nor_state})
