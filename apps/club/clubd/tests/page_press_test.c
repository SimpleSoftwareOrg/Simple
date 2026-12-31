#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "apps/club/app/club_app.h"
#include "apps/club/clubd/plan/clubd_page_plan.h"
#include "apps/club/clubd/press/clubd_press.h"
#include "apps/club/clubd/tests/page_kit.h"
#include "ctest/ctest.h"
#include "lib/rt/rawfile/rawfile.h"
#include "systems/front/mcp/catalog/mcp_catalog.h"
#include "systems/house/knowhow/knowhow_keep/knowhow_keep.h"

enum { PRESS_TEXT_BYTES = 8192, PRESS_LOG_BYTES = 33554432, PRESS_ARTICLE_BYTES = 12, PRESS_BODY_BYTES = 192, PRESS_KINDS = 5 };
enum { PRESS_REST_MS = 2000, PRESS_BAD = 9999, PRESS_KNOWHOW_OFF = 8, PRESS_LONG_LINES = 45 };

static char press_text[PRESS_TEXT_BYTES];
static unsigned char press_log[PRESS_LOG_BYTES];
static const char PRESS_ON[] = "PAGE_BLOCKS=on\nPAGE_PRESS=knowhow\n";
static uint32_t press_article;
static char press_article_words[PRESS_ARTICLE_BYTES];
static char press_read[PRESS_BODY_BYTES];
static const uint16_t press_never[PRESS_KINDS] = {MCP_CALLER_ASK, MCP_CALLER_KNOWN, MCP_CALLER_REFUSED,
                                                    MCP_MCPSERVE_PENDING, MCP_MCPSERVE_RESUMED};

static uint32_t press_send(const char *body, const char *token_name) {
    core_buf_t text;
    uint32_t client;
    if (!core_buf_init(&text, press_text, sizeof press_text)) return 0;
    core_buf_put_str(&text, core_str_from_cstr("POST /press HTTP/1.1\r\nSec-Fetch-Site: same-origin\r\nOrigin: https://club.example.org\r\n"
                                               "Host: club.example.org\r\nContent-Type: application/json\r\nContent-Length: "));
    core_buf_put_u64(&text, strlen(body));
    if (token_name != NULL) core_buf_put_str(&text, core_str_from_cstr("\r\nCf-Access-Jwt-Assertion: "));
    if (token_name != NULL) core_buf_put_str(&text, hostsim_token(token_name));
    core_buf_put_str(&text, core_str_from_cstr("\r\n\r\n"));
    core_buf_put_str(&text, core_str_from_cstr(body));
    if (core_buf_overflow(&text)) return 0;
    clubd_kit_sim.client_count = 0;
    client = hostsim_client_at(&clubd_kit_sim, hostsim_now(&clubd_kit_sim), press_text, core_buf_len(&text) & UINT32_MAX);
    return hostsim_client_pages(&clubd_kit_sim, client) ? client : 0;
}

static uint16_t press_play(const char *body, const char *token_name) {
    uint32_t client = press_send(body, token_name);
    return client != 0 && page_kit_wait() ? page_kit_status(client) : 0;
}

static bool press_find_article(void) {
    const char *said = strstr(keys_kit_reply, "Created article ");
    unsigned long number = said == NULL ? 0 : strtoul(said + strlen("Created article "), NULL, 10);
    int written;
    if (number == 0 || number > UINT32_MAX) return false;
    press_article = (uint32_t)number;
    written = snprintf(press_article_words, sizeof press_article_words, "%lu", number);
    if (written <= 0 || (size_t)written >= sizeof press_article_words) return false;
    written = snprintf(press_read, sizeof press_read,
                       "{\"tap\":\"knowhow.read\",\"thing\":\"%s\",\"seen\":\"1\",\"number\":\"000102030405060708090a0b0c0d0e0f\"}", press_article_words);
    return written > 0 && (size_t)written < sizeof press_read;
}

static bool press_change_article(void) {
    char arguments[PRESS_BODY_BYTES];
    int written = snprintf(arguments, sizeof arguments, "\"action\":\"update\",\"article\":%s,\"body\":\"Count the till twice.\"", press_article_words);
    return written > 0 && (size_t)written < sizeof arguments && keys_kit_call("caller01", "knowhow", arguments);
}

static bool press_start(const char *lines) {
    return page_kit_start(lines) && page_kit_club() &&
           keys_kit_call("caller01", "knowhow", "\"action\":\"create\",\"title\":\"Closing the bar\",\"body\":\"Count the till.\"") &&
           press_find_article();
}

static bool press_is_first(const rawfile_record *record) {
    return record->type == RAWFILE_EVENT || record->type == RAWFILE_RECEIVED;
}

static uint32_t press_in_log(uint16_t kind) {
    static rawfile_record record;
    ports_kfs_t files = hostsim_files(&clubd_kit_sim, HOSTSIM_PLACE_DATA);
    size_t size = 0;
    uint64_t place = RAWFILE_HEADER_BYTES;
    uint32_t found = 0;
    if (files.ops->read_at(files.ctx, core_str_from_cstr("events.raw"),
            (ports_kfs_window_t){0, press_log, sizeof press_log}, &size) != PORTS_KFS_OK) return PRESS_BAD;
    while (place < size && rawfile_parse(press_log + place, (uint32_t)(size - place), place, &record)) {
        found += press_is_first(&record) && record.system == CLUB_FRONT + 1u && record.head.kind == kind ? 1u : 0u;
        place += record.size;
    }
    return place == size ? found : PRESS_BAD;
}

static uint32_t press_never_written(void) {
    uint32_t found = 0;
    for (uint32_t index = 0; index < PRESS_KINDS; index++) found += press_in_log(press_never[index]);
    return found;
}

static bool press_has_read(uint32_t version, uint32_t person) {
    uint32_t bytes = 0;
    const knowhow_receipts *receipts = hostsim_state(&clubd_kit_sim, CLUB_HOUSE, "knowhow.receipts", &bytes);
    return bytes == sizeof *receipts && knowhow_keep_has_read(receipts, press_article, version, person);
}

static void t_a_press_is_the_tool_and_is_done(ctest_t *test) {
    CHECK(test, press_start(PRESS_ON));
    CHECK(test, !press_has_read(1, 2));
    CHECK_EQ_U64(test, press_play(press_read, "page02"), 200);
    CHECK_EQ_STR(test, page_kit_reply, "{\"outcome\":\"done\",\"words\":\"Done.\"}");
    CHECK(test, press_has_read(1, 2));
    CHECK(test, !press_has_read(1, 1));
    CHECK_EQ_U64(test, press_in_log(MCP_PRESS_ASKED), 1);
    CHECK_EQ_U64(test, press_in_log(MCP_PRESS_ANSWERED), 1);
}

static void t_the_same_number_again_does_nothing_new(ctest_t *test) {
    CHECK(test, press_start(PRESS_ON));
    CHECK_EQ_U64(test, press_play(press_read, "page02"), 200);
    CHECK_EQ_U64(test, press_play(press_read, "page02"), 200);
    CHECK_EQ_STR(test, page_kit_reply, "{\"outcome\":\"done\",\"words\":\"Done.\"}");
    CHECK_EQ_U64(test, press_in_log(MCP_PRESS_ASKED), 1);
    CHECK_EQ_U64(test, press_in_log(MCP_PRESS_ANSWERED), 1);
}

static void t_a_changed_article_takes_no_yes(ctest_t *test) {
    CHECK(test, press_start(PRESS_ON));
    CHECK(test, press_change_article());
    CHECK_EQ_U64(test, press_play(press_read, "page02"), 200);
    CHECK_EQ_STR(test, page_kit_reply, "{\"outcome\":\"refused\",\"words\":\"Not done. It may have changed meanwhile: load the page again.\"}");
    CHECK(test, !press_has_read(1, 2));
    CHECK(test, !press_has_read(2, 2));
}

static void t_a_press_never_asks_who_is_calling(ctest_t *test) {
    uint32_t before;
    CHECK(test, press_start(PRESS_ON));
    before = press_never_written();
    CHECK(test, before < PRESS_BAD);
    CHECK_EQ_U64(test, press_play(press_read, "page02"), 200);
    CHECK_EQ_U64(test, press_in_log(MCP_PRESS_ASKED), 1);
    CHECK_EQ_U64(test, press_never_written(), before);
}

static void t_nobody_signed_in_writes_nothing(ctest_t *test) {
    page_kit_record before;
    page_kit_record after;
    CHECK(test, press_start(PRESS_ON));
    CHECK(test, page_kit_stop(&before));
    CHECK(test, press_start(PRESS_ON));
    CHECK_EQ_U64(test, press_play(press_read, NULL), 401);
    CHECK_EQ_U64(test, press_in_log(MCP_PRESS_ASKED), 0);
    CHECK(test, page_kit_stop(&after));
    CHECK_EQ_U64(test, after.next_seq[CLUB_FRONT], before.next_seq[CLUB_FRONT]);
    CHECK_EQ_U64(test, after.next_seq[CLUB_HOUSE], before.next_seq[CLUB_HOUSE]);
}

static void press_refused(ctest_t *test, const char *body, const char *answer) {
    CHECK_EQ_U64(test, press_play(body, "page02"), 200);
    CHECK_EQ_STR(test, page_kit_reply, answer);
    CHECK_EQ_U64(test, press_in_log(MCP_PRESS_ASKED), 0);
}

static void t_what_has_no_button_is_refused_before_it_is_written(ctest_t *test) {
    static const char no_button[] = "{\"outcome\":\"not_done\",\"words\":\"This button does not work here. Load the page again.\"}";
    static const char old_page[] = "{\"outcome\":\"not_done\",\"words\":\"This page is old. Load it again.\"}";
    CHECK(test, press_start(PRESS_ON));
    press_refused(test, "{\"tap\":\"posting.approve\",\"thing\":\"1\",\"seen\":\"1\",\"number\":\"000102030405060708090a0b0c0d0e0f\"}", no_button);
    press_refused(test, "{\"tap\":\"notifications.mark_done\",\"thing\":\"1\",\"seen\":\"1\",\"number\":\"000102030405060708090a0b0c0d0e0f\"}", no_button);
    press_refused(test, "{\"tap\":\"cash.void\",\"thing\":\"1\",\"seen\":\"1\",\"number\":\"000102030405060708090a0b0c0d0e0f\"}", no_button);
    press_refused(test, "{\"tap\":\"posting.switch_set\",\"thing\":\"1\",\"seen\":\"1\",\"number\":\"000102030405060708090a0b0c0d0e0f\"}", no_button);
    press_refused(test, "{\"tap\":\"knowhow.read\",\"thing\":\"one\",\"seen\":\"1\",\"number\":\"000102030405060708090a0b0c0d0e0f\"}", old_page);
    press_refused(test, "{\"tap\":\"knowhow.read\",\"thing\":\"1\",\"seen\":\"0\",\"number\":\"000102030405060708090a0b0c0d0e0f\"}", old_page);
    press_refused(test, "{\"yes\":\"000102030405060708090a0b0c0d0e0f\"}",
                  "{\"outcome\":\"not_done\",\"words\":\"This question is no longer open. Look at the page again.\"}");
}

static void t_what_is_done_at_once_takes_no_named_fields(ctest_t *test) {
    char body[PRESS_BODY_BYTES];
    CHECK(test, press_start(PRESS_ON));
    int written = snprintf(body, sizeof body, "{\"tap\":\"knowhow.read\",\"fields\":{\"article\":%s,\"version\":1},"
                           "\"number\":\"000102030405060708090a0b0c0d0e0f\"}", press_article_words);
    CHECK(test, written > 0 && (size_t)written < sizeof body);
    press_refused(test, body, "{\"outcome\":\"not_done\",\"words\":\"This button does not work here. Load the page again.\"}");
    CHECK(test, !press_has_read(1, 2));
    CHECK_EQ_U64(test, press_play(press_read, "page02"), 200);
    CHECK(test, press_has_read(1, 2));
}

static void t_without_the_switch_there_is_no_press(ctest_t *test) {
    CHECK(test, press_start("PAGE_BLOCKS=on\n"));
    CHECK_EQ_U64(test, press_play(press_read, "page02"), 404);
    CHECK_EQ_U64(test, press_in_log(MCP_PRESS_ASKED), 0);
    CHECK(test, press_start("PAGE_BLOCKS=on\nPAGE_PRESS=posting\n"));
    CHECK_EQ_U64(test, press_play(press_read, "page02"), 200);
    CHECK_EQ_U64(test, press_in_log(MCP_PRESS_ASKED), 0);
    CHECK(test, !press_has_read(1, 2));
}

static void t_a_page_that_is_off_takes_its_press_with_it(ctest_t *test) {
    CHECK(test, press_start("PAGE_BLOCKS=on\nPAGE_PRESS=knowhow\nPAGE_OFF=/knowhow\n"));
    press_refused(test, press_read, "{\"outcome\":\"not_done\",\"words\":\"This button does not work here. Load the page again.\"}");
    CHECK(test, !press_has_read(1, 2));
    CHECK(test, press_start("PAGE_BLOCKS=on\nPAGE_PRESS=knowhow\nPAGE_OFF=/posts\n"));
    CHECK_EQ_U64(test, press_play(press_read, "page02"), 200);
    CHECK(test, press_has_read(1, 2));
}

static void t_a_done_press_stays_done_when_the_page_goes_off(ctest_t *test) {
    CHECK(test, press_start(PRESS_ON));
    CHECK_EQ_U64(test, press_play(press_read, "page02"), 200);
    clubd_plan_off_set(PRESS_KNOWHOW_OFF);
    CHECK_EQ_U64(test, press_play(press_read, "page02"), 200);
    clubd_plan_off_set(0);
    CHECK_EQ_STR(test, page_kit_reply, "{\"outcome\":\"done\",\"words\":\"Done.\"}");
    CHECK_EQ_U64(test, press_in_log(MCP_PRESS_ASKED), 1);
}

static pageserve_press press_direct(uint64_t ticket, uint8_t first) {
    pageserve_press press = {.handle = {.ticket = ticket, .person = 2, .place = 0},
                             .tap = core_str_from_cstr("knowhow.read"),
                             .thing = core_str_from_cstr(press_article_words),
                             .seen = core_str_from_cstr("1"),
                             .starts = 1,
                             .person = {.number = 2, .standing = PAGESERVE_KNOWN},
                             .form = PRESSBODY_TAP};
    press.number[0] = first;
    return press;
}

static pageserve_step press_direct_step(const pageserve_press *press) {
    static char room[PRESS_TEXT_BYTES];
    core_buf_t text;
    pageserve_press_answer answer = {.text = &text};
    return core_buf_init(&text, room, sizeof room) ? clubd_press_step(NULL, &press->handle, &answer) : PAGESERVE_FAILED;
}

static void t_a_cut_press_runs_on_beside_the_next_in_its_place(ctest_t *test) {
    pageserve_press cut;
    pageserve_press next;
    CHECK(test, press_start(PRESS_ON));
    cut = press_direct(900001, 1);
    next = press_direct(900002, 2);
    CHECK(test, clubd_press_begin(NULL, &cut));
    clubd_press_drop(NULL, &cut.handle);
    CHECK(test, clubd_press_begin(NULL, &next));
    clubd_press_drop(NULL, &cut.handle);
    CHECK_EQ_I64(test, hostsim_run_for(&clubd_kit_sim, PRESS_REST_MS), HOSTSIM_RUNNING);
    CHECK_EQ_I64(test, press_direct_step(&cut), PAGESERVE_FAILED);
    CHECK_EQ_I64(test, press_direct_step(&next), PAGESERVE_DONE);
    CHECK_EQ_U64(test, press_in_log(MCP_PRESS_ASKED), 2);
    CHECK_EQ_U64(test, press_in_log(MCP_PRESS_ANSWERED), 2);
    CHECK(test, press_has_read(1, 2));
}

static uint16_t press_look(const char *address, const char *token_name) {
    char target[PRESS_BODY_BYTES];
    int written = snprintf(target, sizeof target, "/look?at=%s&wide=412&line=38", address);
    clubd_kit_sim.client_count = 0;
    return written > 0 && (size_t)written < sizeof target ? page_kit_get(target, token_name) : 0;
}

static bool press_admit_viewer(void) {
    clubd_kit_sim.memory.pages.viewer = hostsim_setting("reader_client_id");
    clubd_kit_sim.memory.pages.server.config.signin.site.token.audience = hostsim_setting("audience");
    return true;
}

static void press_check_article_hidden(ctest_t *test, const char *path, const char *token) {
    CHECK_EQ_U64(test, press_look(path, token), 200);
    CHECK(test, !page_kit_says("\"to_confirm\":true") && !page_kit_says("\"tap\":\"knowhow.read\""));
}

static void press_check_article_shown(ctest_t *test, const char *path, const char *token) {
    CHECK_EQ_U64(test, press_look(path, token), 200);
    CHECK(test, page_kit_says("\"to_confirm\":true") && page_kit_says("\"tap\":\"knowhow.read\""));
}

static void t_article_page_shows_the_button_only_with_the_switch_and_person(ctest_t *test) {
    char path[PRESS_BODY_BYTES];
    CHECK(test, press_start("PAGE_BLOCKS=on\nPAGE_VIEWER_CLIENT_ID=0123456789abcdef0123456789abcdef.access\n"));
    (void)snprintf(path, sizeof path, "/knowhow/%s", press_article_words);
    press_check_article_hidden(test, path, "page02");
    CHECK(test, press_start("PAGE_BLOCKS=on\nPAGE_PRESS=knowhow\nPAGE_VIEWER_CLIENT_ID=0123456789abcdef0123456789abcdef.access\n"));
    press_check_article_shown(test, path, "page02");
    CHECK(test, press_admit_viewer());
    press_check_article_hidden(test, path, "service_reader");
}

static void t_removed_person_gets_no_button(ctest_t *test) {
    char path[PRESS_BODY_BYTES];
    CHECK(test, press_start(PRESS_ON));
    (void)snprintf(path, sizeof path, "/knowhow/%s", press_article_words);
    CHECK(test, keys_kit_call("caller01", "people", "\"action\":\"remove\",\"person\":2"));
    CHECK_EQ_U64(test, press_look(path, "page02"), 200);
    CHECK(test, !page_kit_says("\"to_confirm\":true") && !page_kit_says("\"tap\":\"knowhow.read\""));
}

static bool press_row_body(char *out, size_t cap) {
    const char *tap = strstr(page_kit_reply, "\"tap\":\"");
    const char *thing = strstr(page_kit_reply, "\"thing\":\"");
    const char *seen = strstr(page_kit_reply, "\"seen\":\"");
    if (tap == NULL || thing == NULL || seen == NULL) return false;
    tap += strlen("\"tap\":\"");
    thing += strlen("\"thing\":\"");
    seen += strlen("\"seen\":\"");
    size_t tap_len = strcspn(tap, "\"");
    size_t thing_len = strcspn(thing, "\"");
    size_t seen_len = strcspn(seen, "\"");
    if (tap_len > 64u || thing_len > 64u || seen_len > 64u) return false;
    int written = snprintf(out, cap, "{\"tap\":\"%.*s\",\"thing\":\"%.*s\",\"seen\":\"%.*s\",\"number\":\"000102030405060708090a0b0c0d0e0f\"}",
                           (int)tap_len, tap, (int)thing_len, thing, (int)seen_len, seen);
    return written > 0 && (size_t)written < cap;
}

static bool press_write_long(const char *last) {
    static char arguments[PRESS_TEXT_BYTES];
    core_buf_t text;
    if (!core_buf_init(&text, arguments, sizeof arguments)) return false;
    core_buf_put_str(&text, core_str_from_cstr("\"action\":\"update\",\"article\":"));
    core_buf_put_str(&text, core_str_from_cstr(press_article_words));
    core_buf_put_str(&text, core_str_from_cstr(",\"body\":\""));
    for (uint32_t line = 0; line < PRESS_LONG_LINES; line++) core_buf_put_str(&text, core_str_from_cstr("Count one drawer.\\n"));
    core_buf_put_str(&text, core_str_from_cstr(last));
    core_buf_put_str(&text, core_str_from_cstr("\""));
    return !core_buf_overflow(&text) && keys_kit_call("caller01", "knowhow", arguments);
}

static bool press_read_on(char *path, size_t cap) {
    char lead[PRESS_BODY_BYTES];
    (void)snprintf(lead, sizeof lead, "/knowhow/%s.", press_article_words);
    const char *found = strstr(page_kit_reply, lead);
    size_t bytes = found == NULL ? cap : strcspn(found, "\"");
    if (bytes >= cap) return false;
    memcpy(path, found, bytes);
    path[bytes] = 0;
    return true;
}

static bool press_to_the_last_page(char *path, size_t cap) {
    (void)snprintf(path, cap, "/knowhow/%s", press_article_words);
    if (press_look(path, "page02") != 200) return false;
    return page_kit_says("\"to_next\":\"") && !page_kit_says("\"tap\":\"knowhow.read\"") && press_read_on(path, cap);
}

static void press_check_read_again(ctest_t *test, const char *path) {
    CHECK_EQ_U64(test, press_look(path, "page02"), 200);
    CHECK(test, page_kit_says("\"changed_since\":true"));
    CHECK(test, page_kit_says("\"to_start\":\"") && !page_kit_says("\"tap\":\"knowhow.read\""));
}

static void t_a_long_article_is_confirmed_on_its_last_page(ctest_t *test) {
    static char path[PRESS_BODY_BYTES];
    static char body[PRESS_BODY_BYTES];
    CHECK(test, press_start(PRESS_ON) && press_write_long("Lock the safe."));
    CHECK(test, press_to_the_last_page(path, sizeof path));
    CHECK_EQ_U64(test, press_look(path, "page02"), 200);
    CHECK(test, page_kit_says("Lock the safe.") && press_row_body(body, sizeof body) && strstr(body, "\"seen\":\"2\"") != NULL);
    CHECK_EQ_STR(test, path + strlen("/knowhow/") + strlen(press_article_words), ".40.2");
    CHECK_EQ_U64(test, press_play(body, "page02"), 200);
    CHECK(test, press_has_read(2, 2));
    CHECK_EQ_U64(test, press_look(path, "page02"), 200);
    CHECK(test, page_kit_says("\"confirm\":\"read\"") && page_kit_says("\"to_confirm\":false"));
}

static void t_changed_between_the_first_page_and_the_last_is_read_again(ctest_t *test) {
    static char path[PRESS_BODY_BYTES];
    CHECK(test, press_start(PRESS_ON) && press_write_long("Lock the safe."));
    CHECK(test, press_to_the_last_page(path, sizeof path) && press_write_long("Lock the safe twice."));
    press_check_read_again(test, path);
    CHECK(test, page_kit_says("\"confirm\":\"again\""));
    CHECK(test, press_to_the_last_page(path, sizeof path));
    CHECK_EQ_U64(test, press_look(path, "page02"), 200);
    CHECK(test, page_kit_says("\"seen\":\"3\"") && !page_kit_says("\"changed_since\":true"));
}

static void t_changed_between_the_last_page_and_the_press_is_refused(ctest_t *test) {
    static char path[PRESS_BODY_BYTES];
    static char body[PRESS_BODY_BYTES];
    CHECK(test, press_start(PRESS_ON) && press_write_long("Lock the safe."));
    CHECK(test, press_to_the_last_page(path, sizeof path));
    CHECK_EQ_U64(test, press_look(path, "page02"), 200);
    CHECK(test, press_row_body(body, sizeof body) && press_write_long("Lock the safe twice."));
    CHECK_EQ_U64(test, press_play(body, "page02"), 200);
    CHECK(test, strstr(page_kit_reply, "\"outcome\":\"refused\"") != NULL);
    CHECK(test, !press_has_read(2, 2) && !press_has_read(3, 2));
    press_check_read_again(test, path);
}

static void t_page_then_press_then_page_shows_read_once(ctest_t *test) {
    static char path[PRESS_BODY_BYTES];
    static char body[PRESS_BODY_BYTES];
    CHECK(test, press_start(PRESS_ON));
    (void)snprintf(path, sizeof path, "/knowhow/%s", press_article_words);
    CHECK_EQ_U64(test, press_look(path, "page02"), 200);
    CHECK(test, page_kit_says("\"to_confirm\":true") && press_row_body(body, sizeof body));
    CHECK_EQ_U64(test, press_play(body, "page02"), 200);
    CHECK_EQ_STR(test, page_kit_reply, "{\"outcome\":\"done\",\"words\":\"Done.\"}");
    CHECK_EQ_U64(test, press_look(path, "page02"), 200);
    CHECK(test, page_kit_says("\"confirm\":\"read\"") && !page_kit_says("\"to_confirm\":true"));
    CHECK(test, page_kit_says("\"to_confirm\":false") && page_kit_says("\"tap\":\"knowhow.read\""));
    CHECK_EQ_U64(test, press_in_log(MCP_PRESS_ASKED), 1);
}

CTEST_SUITE("clubd_page_press",
            {"article_page_shows_the_button_only_with_the_switch_and_person", t_article_page_shows_the_button_only_with_the_switch_and_person},
            {"removed_person_gets_no_button", t_removed_person_gets_no_button},
            {"a_long_article_is_confirmed_on_its_last_page", t_a_long_article_is_confirmed_on_its_last_page},
            {"changed_between_the_first_page_and_the_last_is_read_again", t_changed_between_the_first_page_and_the_last_is_read_again},
            {"changed_between_the_last_page_and_the_press_is_refused", t_changed_between_the_last_page_and_the_press_is_refused},
            {"page_then_press_then_page_shows_read_once", t_page_then_press_then_page_shows_read_once},
            {"a_cut_press_runs_on_beside_the_next_in_its_place", t_a_cut_press_runs_on_beside_the_next_in_its_place},
            {"a_page_that_is_off_takes_its_press_with_it", t_a_page_that_is_off_takes_its_press_with_it},
            {"a_done_press_stays_done_when_the_page_goes_off", t_a_done_press_stays_done_when_the_page_goes_off},
            {"a_press_is_the_tool_and_is_done", t_a_press_is_the_tool_and_is_done},
            {"the_same_number_again_does_nothing_new", t_the_same_number_again_does_nothing_new},
            {"a_changed_article_takes_no_yes", t_a_changed_article_takes_no_yes},
            {"a_press_never_asks_who_is_calling", t_a_press_never_asks_who_is_calling},
            {"nobody_signed_in_writes_nothing", t_nobody_signed_in_writes_nothing},
            {"what_has_no_button_is_refused_before_it_is_written", t_what_has_no_button_is_refused_before_it_is_written},
            {"what_is_done_at_once_takes_no_named_fields", t_what_is_done_at_once_takes_no_named_fields},
            {"without_the_switch_there_is_no_press", t_without_the_switch_there_is_no_press})
