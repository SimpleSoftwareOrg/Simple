#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "apps/club/app/club_app.h"
#include "apps/club/clubd/plan/clubd_page_plan.h"
#include "apps/club/clubd/tests/page_kit.h"
#include "ctest/ctest.h"

enum { ENDS_TEXT_BYTES = 8192, ENDS_SHORT_BYTES = 256, ENDS_NUMBER_BYTES = 33, ENDS_MARK_BYTES = 17, ENDS_BOOK = 256 };
enum { ENDS_REST_EVERY = 25, ENDS_REST_MS = 61000, ENDS_KNOWHOW_OFF = 8 };

static const char ENDS_ON[] = "PAGE_BLOCKS=on\nPAGE_PRESS=knowhow\nPAGE_VIEWER_CLIENT_ID=0123456789abcdef0123456789abcdef.access\n";
static const char ENDS_OFF[] = "PAGE_BLOCKS=on\n";
static const char ENDS_FIRST[] = "000102030405060708090a0b0c0d0e0f";
static const char ENDS_TITLE[] = "\"title\":\"Бар \\\"close\\\" \\\\ нощ\"";

static char ends_text[ENDS_TEXT_BYTES];
static uint32_t ends_article;
static char ends_mark[ENDS_MARK_BYTES];

static bool ends_start(const char *lines) {
    static const char words[] = "\"action\":\"create\",\"title\":\"Бар \\\"close\\\" \\\\ нощ\",\"body\":\"Count the till.\"";
    if (!page_kit_start(lines) || !page_kit_club() || !keys_kit_call("caller01", "knowhow", words)) return false;
    const char *said = strstr(keys_kit_reply, "Created article ");
    unsigned long number = said == NULL ? 0 : strtoul(said + strlen("Created article "), NULL, 10);
    ends_article = number > UINT32_MAX ? 0 : (uint32_t)number;
    return ends_article != 0;
}

static uint16_t ends_play(const char *body, const char *token_name) {
    core_buf_t text;
    if (!core_buf_init(&text, ends_text, sizeof ends_text)) return 0;
    core_buf_put_str(&text, core_str_from_cstr("POST /press HTTP/1.1\r\nSec-Fetch-Site: same-origin\r\nOrigin: https://club.example.org\r\n"
                                               "Host: club.example.org\r\nContent-Type: application/json\r\nContent-Length: "));
    core_buf_put_u64(&text, strlen(body));
    core_buf_put_str(&text, core_str_from_cstr("\r\nCf-Access-Jwt-Assertion: "));
    core_buf_put_str(&text, hostsim_token(token_name));
    core_buf_put_str(&text, core_str_from_cstr("\r\n\r\n"));
    core_buf_put_str(&text, core_str_from_cstr(body));
    if (core_buf_overflow(&text)) return 0;
    clubd_kit_sim.client_count = 0;
    uint32_t client = hostsim_client_at(&clubd_kit_sim, hostsim_now(&clubd_kit_sim), ends_text, core_buf_len(&text) & UINT32_MAX);
    return hostsim_client_pages(&clubd_kit_sim, client) && page_kit_wait() ? page_kit_status(client) : 0;
}

static uint16_t ends_read(const char *number, const char *mark) {
    char body[ENDS_SHORT_BYTES];
    int written = snprintf(body, sizeof body, "{\"tap\":\"knowhow.read\",\"thing\":\"%u\",\"seen\":\"1\",\"number\":\"%s\"%s%s%s}", ends_article,
                           number, mark == NULL ? "" : ",\"who\":\"", mark == NULL ? "" : mark, mark == NULL ? "" : "\"");
    return written > 0 && (size_t)written < sizeof body ? ends_play(body, "page02") : 0;
}

static uint16_t ends_look(const char *address, const char *was, const char *token_name) {
    static char target[ENDS_TEXT_BYTES];
    int written = snprintf(target, sizeof target, "/look?at=%s&wide=412&line=38%s%s", address, was == NULL ? "" : "&was=", was == NULL ? "" : was);
    return written > 0 && (size_t)written < sizeof target ? page_kit_get(target, token_name) : 0;
}

static bool ends_head_says(const char *text) {
    const char *end = strchr(page_kit_reply, '\n');
    const char *found = strstr(page_kit_reply, text);
    return end != NULL && found != NULL && found < end;
}

static bool ends_keep_mark(void) {
    const char *found = strstr(page_kit_reply, "\"me\":\"");
    if (found == NULL || strcspn(found + 6, "\"") != ENDS_MARK_BYTES - 1u) return false;
    memcpy(ends_mark, found + 6, ENDS_MARK_BYTES - 1u);
    return true;
}

static bool ends_is_done(const char *token_name) {
    char address[ENDS_SHORT_BYTES];
    (void)snprintf(address, sizeof address, "\"address\":\"/knowhow/%u\"", ends_article);
    if (ends_look("/", ENDS_FIRST, token_name) != 200) return false;
    return ends_head_says("\"outcome\":\"done\",\"words\":\"Marked as read.\"") && ends_head_says(address) && ends_head_says(ENDS_TITLE);
}

static void t_a_done_press_is_told_with_its_thing_in_the_head_line(ctest_t *test) {
    CHECK(test, ends_start(ENDS_ON));
    CHECK_EQ_U64(test, ends_read(ENDS_FIRST, NULL), 200);
    CHECK(test, ends_is_done("page02"));
    CHECK(test, ends_head_says("\"stamp\":") && ends_head_says("\"me\":\""));
    CHECK_EQ_U64(test, ends_look("/", NULL, "page02"), 200);
    CHECK(test, ends_head_says("\"me\":\"") && !page_kit_says("\"was\""));
}

static void t_a_refused_press_is_told_with_its_words(ctest_t *test) {
    CHECK(test, ends_start(ENDS_ON));
    char arguments[ENDS_SHORT_BYTES];
    (void)snprintf(arguments, sizeof arguments, "\"action\":\"update\",\"article\":%u,\"body\":\"Count it twice.\"", ends_article);
    CHECK(test, keys_kit_call("caller01", "knowhow", arguments));
    CHECK_EQ_U64(test, ends_read(ENDS_FIRST, NULL), 200);
    CHECK_EQ_U64(test, ends_look("/knowhow", ENDS_FIRST, "page02"), 200);
    CHECK(test, ends_head_says("\"outcome\":\"refused\",\"words\":\"Not marked as read"));
}

static void t_without_a_press_on_only_a_look_that_asks_is_touched(ctest_t *test) {
    CHECK(test, ends_start(ENDS_OFF));
    CHECK_EQ_U64(test, ends_look("/", NULL, "page02"), 200);
    CHECK(test, !page_kit_says("\"me\"") && !page_kit_says("\"was\""));
    CHECK_EQ_U64(test, ends_look("/", ENDS_FIRST, "page02"), 200);
    CHECK(test, ends_keep_mark() && ends_head_says("\"outcome\":\"unknown\""));
}

static void t_a_restart_keeps_the_end_and_the_mark(ctest_t *test) {
    char before[ENDS_MARK_BYTES];
    CHECK(test, ends_start(ENDS_ON));
    CHECK_EQ_U64(test, ends_read(ENDS_FIRST, NULL), 200);
    CHECK(test, ends_is_done("page02") && ends_keep_mark());
    memcpy(before, ends_mark, sizeof before);
    CHECK(test, keys_kit_restart());
    CHECK(test, ends_is_done("page02") && ends_keep_mark());
    CHECK_EQ_STR(test, ends_mark, before);
}

static void t_another_person_and_a_removed_one_get_no_thing(ctest_t *test) {
    CHECK(test, ends_start(ENDS_ON));
    CHECK_EQ_U64(test, ends_read(ENDS_FIRST, NULL), 200);
    CHECK_EQ_U64(test, ends_look("/", ENDS_FIRST, "page01"), 200);
    CHECK(test, ends_head_says("\"outcome\":\"unknown\"") && !ends_head_says("\"address\"") && !ends_head_says(ENDS_TITLE));
    CHECK(test, keys_kit_call("caller01", "people", "\"action\":\"remove\",\"person\":2"));
    CHECK_EQ_U64(test, ends_look("/", ENDS_FIRST, "page02"), 200);
    CHECK(test, ends_head_says("\"me\":\"\"") && ends_head_says("\"outcome\":\"unknown\"") && !ends_head_says("\"address\""));
    CHECK(test, !ends_head_says("\"stamp\":"));
}

static void t_the_look_only_login_has_no_mark_and_no_end(ctest_t *test) {
    CHECK(test, ends_start(ENDS_ON));
    CHECK_EQ_U64(test, ends_read(ENDS_FIRST, NULL), 200);
    clubd_kit_sim.memory.pages.viewer = hostsim_setting("reader_client_id");
    clubd_kit_sim.memory.pages.server.config.signin.site.token.audience = hostsim_setting("audience");
    CHECK_EQ_U64(test, ends_look("/", ENDS_FIRST, "service_reader"), 200);
    CHECK(test, ends_head_says("\"me\":\"\"") && ends_head_says("\"outcome\":\"unknown\"") && !ends_head_says("\"address\""));
    CHECK_EQ_U64(test, ends_look("/?area=bar", ENDS_FIRST, "service_reader"), 200);
    CHECK(test, ends_head_says("\"me\":\"\"") && ends_head_says("\"outcome\":\"unknown\"") && !ends_head_says("\"stamp\":"));
    CHECK_EQ_U64(test, ends_look("/", NULL, "service_reader"), 200);
    CHECK(test, !page_kit_says("\"me\""));
}

static bool ends_after_one_press(page_kit_record *record, const char *was) {
    if (!ends_start(ENDS_ON) || ends_read(ENDS_FIRST, NULL) != 200) return false;
    if (was != NULL && ends_look("/", was, "page02") != 200) return false;
    return page_kit_stop(record);
}

static void t_a_look_that_asks_changes_neither_log_nor_state(ctest_t *test) {
    static page_kit_record without;
    static page_kit_record with;
    CHECK(test, ends_after_one_press(&without, NULL));
    CHECK(test, ends_after_one_press(&with, ENDS_FIRST));
    CHECK_EQ_MEM(test, &with, sizeof with, &without, sizeof without);
}

static uint32_t ends_visits(void) {
    const pageserve_night *night = &clubd_kit_sim.memory.pages.server.night;
    return night->phone + night->wide;
}

static void t_a_look_that_asks_is_no_visit(ctest_t *test) {
    CHECK(test, ends_start(ENDS_ON));
    CHECK_EQ_U64(test, ends_look("/", NULL, "page02"), 200);
    uint32_t visits = ends_visits();
    CHECK(test, visits > 0);
    CHECK_EQ_U64(test, ends_look("/", ENDS_FIRST, "page02"), 200);
    CHECK_EQ_U64(test, ends_visits(), visits);
    CHECK_EQ_U64(test, ends_look("/", NULL, "page02"), 200);
    CHECK_EQ_U64(test, ends_visits(), visits + 1u);
}

static void t_a_press_with_the_mark_of_another_person_asks_nothing(ctest_t *test) {
    page_kit_record before;
    CHECK(test, ends_start(ENDS_ON));
    CHECK_EQ_U64(test, ends_look("/", NULL, "page01"), 200);
    CHECK(test, ends_keep_mark());
    uint64_t next = evhost_next_seq(&clubd_kit_sim.memory.host, CLUB_FRONT);
    CHECK_EQ_U64(test, ends_read(ENDS_FIRST, ends_mark), 200);
    CHECK_EQ_STR(test, page_kit_reply, "{\"outcome\":\"not_done\",\"words\":\"Somebody else is signed in on this phone now. Load the page again.\"}");
    CHECK_EQ_U64(test, evhost_next_seq(&clubd_kit_sim.memory.host, CLUB_FRONT), next);
    CHECK_EQ_U64(test, ends_look("/", NULL, "page02"), 200);
    CHECK(test, ends_keep_mark());
    CHECK_EQ_U64(test, ends_read(ENDS_FIRST, ends_mark), 200);
    CHECK_EQ_STR(test, page_kit_reply, "{\"outcome\":\"done\",\"words\":\"Done.\"}");
    CHECK(test, page_kit_stop(&before) && before.next_seq[CLUB_FRONT] > next);
}

static bool ends_press_more(uint32_t count) {
    for (uint32_t index = 1; index <= count; index++) {
        char number[ENDS_NUMBER_BYTES];
        (void)snprintf(number, sizeof number, "%032x", index);
        if (index % ENDS_REST_EVERY == 0 && hostsim_run_for(&clubd_kit_sim, ENDS_REST_MS) != HOSTSIM_RUNNING) return false;
        if (ends_read(number, NULL) != 200 || !page_kit_says("\"outcome\":\"done\"")) return false;
    }
    return true;
}

static void t_as_many_later_presses_as_the_book_holds_push_it_out(ctest_t *test) {
    CHECK(test, ends_start(ENDS_ON));
    CHECK_EQ_U64(test, ends_read(ENDS_FIRST, NULL), 200);
    CHECK(test, ends_press_more(ENDS_BOOK - 1));
    CHECK(test, ends_is_done("page02"));
    char number[ENDS_NUMBER_BYTES];
    (void)snprintf(number, sizeof number, "%032x", ENDS_BOOK);
    CHECK_EQ_U64(test, ends_read(number, NULL), 200);
    CHECK_EQ_U64(test, ends_look("/", ENDS_FIRST, "page02"), 200);
    CHECK(test, ends_head_says("\"outcome\":\"unknown\"") && !ends_head_says("\"address\""));
}

static void t_a_done_press_names_nothing_of_a_page_that_is_off(ctest_t *test) {
    CHECK(test, ends_start(ENDS_ON));
    CHECK_EQ_U64(test, ends_read(ENDS_FIRST, NULL), 200);
    CHECK(test, ends_is_done("page02"));
    clubd_plan_off_set(ENDS_KNOWHOW_OFF);
    CHECK_EQ_U64(test, ends_look("/", ENDS_FIRST, "page02"), 200);
    CHECK(test, ends_head_says("\"outcome\":\"done\"") && !ends_head_says("\"address\":\"/knowhow/") && !ends_head_says(ENDS_TITLE));
    clubd_plan_off_set(0);
    CHECK(test, ends_is_done("page02"));
}

CTEST_SUITE("clubd_page_press_ends",
            {"a_done_press_is_told_with_its_thing_in_the_head_line", t_a_done_press_is_told_with_its_thing_in_the_head_line},
            {"a_refused_press_is_told_with_its_words", t_a_refused_press_is_told_with_its_words},
            {"without_a_press_on_only_a_look_that_asks_is_touched", t_without_a_press_on_only_a_look_that_asks_is_touched},
            {"a_restart_keeps_the_end_and_the_mark", t_a_restart_keeps_the_end_and_the_mark},
            {"another_person_and_a_removed_one_get_no_thing", t_another_person_and_a_removed_one_get_no_thing},
            {"the_look_only_login_has_no_mark_and_no_end", t_the_look_only_login_has_no_mark_and_no_end},
            {"a_look_that_asks_changes_neither_log_nor_state", t_a_look_that_asks_changes_neither_log_nor_state},
            {"a_look_that_asks_is_no_visit", t_a_look_that_asks_is_no_visit},
            {"a_press_with_the_mark_of_another_person_asks_nothing", t_a_press_with_the_mark_of_another_person_asks_nothing},
            {"as_many_later_presses_as_the_book_holds_push_it_out", t_as_many_later_presses_as_the_book_holds_push_it_out},
            {"a_done_press_names_nothing_of_a_page_that_is_off", t_a_done_press_names_nothing_of_a_page_that_is_off})
