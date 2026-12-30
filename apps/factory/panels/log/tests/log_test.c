#include "apps/factory/panels/log/log.h"

#include <string.h>

#include "apps/factory/panels/panel/tests/panel_kit.h"
#include "ctest/ctest.h"

enum { LOG_LIMIT = LOG_PARTS + 1, LOG_OUT = 65536, LOG_LONG_LINE = 4096 };

static log_facts log_sample;
static char log_out[LOG_OUT];
static char log_out_ref[LOG_OUT];
static char log_long[PANEL_LOG_MOST + 4];
static uint32_t log_drawn;

static const char log_key_head[] = "sk" "-";
static const char log_key_tail[] = "abcdefghijklmnopqrst";

static uint32_t log_wrap(panels_pen *pen, const void *facts) {
    log_drawn = log_draw(pen, facts);
    return log_drawn;
}

static bool log_shows(void) {
    const panel_kit_panel panel = {.name = "log", .draw = log_wrap, .parts_max = LOG_LIMIT};
    return panel_kit_draws(&panel, &log_sample);
}

static void log_set_text(const char *text, uint32_t bytes, uint32_t count) {
    log_sample.lines = count;
    log_sample.text_bytes = bytes;
    if (bytes > 0u && bytes <= PANEL_LOG_MOST) memcpy(log_sample.text, text, bytes);
    log_sample.head.total = log_sample.older + log_sample.lines;
}

static void log_reset(uint32_t older, const char *text, uint32_t count) {
    memset(&log_sample, 0, sizeof log_sample);
    log_sample.head = panel_kit_head();
    log_sample.run = 41u;
    panel_words_set(&log_sample.title, core_str_from_cstr("Fix parser"));
    log_sample.state = PANEL_IS_AT_WORK;
    log_sample.older = older;
    log_set_text(text, (uint32_t)strlen(text), count);
}

static uint32_t log_append_one(const viewlog_text *lines, viewlog_cursor *cursor, char *into, uint32_t cap) {
    viewlog_out out = {.bytes = into, .cap = cap, .room = cap, .len = 0u};
    viewlog_said said = viewlog_append(lines, cursor, &out);
    if (said != VIEWLOG_SAID_UNIT) return 0u;
    into[out.len] = '\0';
    return out.len;
}

static void log_make_key(char room[64]) {
    core_buf_t buf;
    (void)core_buf_init(&buf, room, 64u);
    core_buf_put_str(&buf, core_str_from_cstr("token "));
    core_buf_put_str(&buf, core_str_from_cstr(log_key_head));
    core_buf_put_str(&buf, core_str_from_cstr(log_key_tail));
    core_buf_put_char(&buf, '\n');
}

static void t_log_judge(ctest_t *test) {
    const panel_kit_panel panel = {.name = "log", .draw = log_draw, .facts = &log_sample,
                                   .facts_bytes = sizeof log_sample, .parts_max = LOG_LIMIT};
    log_reset(0u, "hello\n", 1u);
    CHECK_EQ_I64(test, panel_kit_judge(&panel), PANEL_KIT_FINE);
}

static void t_log_hidden_words(ctest_t *test) {
    char secret_line[64];
    char token[32];
    core_buf_t tok;
    viewlog_text lines;
    viewlog_text ref;
    viewlog_cursor cursor = {0};
    viewlog_cursor ref_cursor = {0};
    uint32_t got_len;
    uint32_t ref_len;
    log_make_key(secret_line);
    (void)core_buf_init(&tok, token, sizeof token);
    core_buf_put_str(&tok, core_str_from_cstr(log_key_head));
    core_buf_put_str(&tok, core_str_from_cstr(log_key_tail));
    log_reset(0u, secret_line, 1u);
    CHECK(test, log_lines(&log_sample, &lines));
    CHECK(test, !lines.plain);
    CHECK(test, (lines.key >> 63) == 0u);
    got_len = log_append_one(&lines, &cursor, log_out, sizeof log_out);
    CHECK(test, got_len > 0u);
    CHECK(test, strstr(log_out, token) == NULL);
    CHECK(test, strstr(log_out, "*****") != NULL);
    ref = (viewlog_text){.key = lines.key, .first = 0u, .end = 1u, .text = secret_line, .bytes = (uint32_t)strlen(secret_line), .plain = false};
    ref_len = log_append_one(&ref, &ref_cursor, log_out_ref, sizeof log_out_ref);
    CHECK_EQ_MEM(test, log_out, got_len, log_out_ref, ref_len);
}

static void t_log_one_more_line(ctest_t *test) {
    viewlog_text first;
    viewlog_text second;
    viewlog_cursor cursor = {0};
    log_reset(10u, "one\ntwo\n", 2u);
    CHECK(test, log_lines(&log_sample, &first));
    CHECK_EQ_U64(test, first.first, 10u);
    CHECK_EQ_U64(test, first.end, 12u);
    CHECK(test, log_append_one(&first, &cursor, log_out, sizeof log_out) > 0u);
    CHECK(test, strstr(log_out, "\"lines\":[\"one\",\"two\"]") != NULL);
    log_reset(10u, "one\ntwo\nthree\n", 3u);
    CHECK(test, log_lines(&log_sample, &second));
    CHECK_EQ_U64(test, second.key, first.key);
    CHECK_EQ_U64(test, second.first, 10u);
    CHECK_EQ_U64(test, second.end, 13u);
    CHECK(test, log_append_one(&second, &cursor, log_out, sizeof log_out) > 0u);
    CHECK(test, strstr(log_out, "\"lines\":[\"three\"]") != NULL);
    CHECK(test, strstr(log_out, "\"clear\":true") == NULL);
}

static bool log_has_button_part(const char *page) {
    const char *place = strstr(page, "{\"id\":\"logC");
    while (place != NULL) {
        const char *end = strchr(place, '}');
        const char *btn = strstr(place, "\"component\":\"Button\"");
        if (btn != NULL && (end == NULL || btn < end)) return true;
        place = strstr(place + 11, "{\"id\":\"logC");
    }
    return strstr(page, "\"event\":{\"name\":\"log.") != NULL;
}

static void t_log_sentences_and_no_buttons(ctest_t *test) {
    log_reset(0u, "", 0u);
    CHECK(test, log_shows());
    CHECK_EQ_STR(test, panel_kit_prop("logC_Body", "children"), "[\"logC_head\"]");
    CHECK(test, !log_has_button_part(panel_kit_page()));
    log_reset(0u, "{\"component\":\"Button\"}\n", 1u);
    CHECK(test, log_shows());
    CHECK_EQ_STR(test, panel_kit_prop("logC_Body", "children"), "[\"logC_head\",\"logC_about\",\"logC_view\"]");
    CHECK_EQ_STR(test, panel_kit_prop("logC_about_title", "text"), "\"Fix parser\"");
    CHECK_EQ_STR(test, panel_kit_prop("logC_about_state", "text"), "\"At work\"");
    CHECK_EQ_STR(test, panel_kit_prop("logC_older", "text"), "none");
    CHECK_EQ_STR(test, panel_kit_prop("logC_view", "label"), "\"Log\"");
    CHECK_EQ_STR(test, panel_kit_prop("logC_view", "maxLines"), "40");
    CHECK_EQ_STR(test, panel_kit_prop("logC_view", "followTail"), "true");
    CHECK_EQ_STR(test, panel_kit_prop("logC_view", "diff"), "false");
    CHECK_EQ_STR(test, panel_kit_prop("logC_view", "@catalogId"), "\"io.github.simplesoftwareorg.jui.log.v1\"");
    CHECK(test, !log_has_button_part(panel_kit_page()));
    log_reset(1204u, "one\n", 1u);
    log_sample.state = PANEL_IS_FAILED;
    CHECK(test, log_shows());
    CHECK_EQ_STR(test, panel_kit_prop("logC_older", "text"), "\"1,204 older lines are not shown\"");
    CHECK_EQ_STR(test, panel_kit_prop("logC_about_state", "text"), "\"Failed\"");
    CHECK_EQ_STR(test, panel_kit_prop("logC_about_state", "juiTone"), "\"error\"");
    CHECK_EQ_U64(test, log_drawn, LOG_PARTS);
    log_reset(1u, "one\n", 1u);
    CHECK(test, log_shows());
    CHECK_EQ_STR(test, panel_kit_prop("logC_older", "text"), "\"1 older line is not shown\"");
}

static void t_log_text_limits_and_clock(ctest_t *test) {
    viewlog_text lines;
    viewlog_cursor cursor = {0};
    memset(log_long, 'z', PANEL_LOG_MOST);
    log_reset(0u, "", 0u);
    log_set_text(log_long, PANEL_LOG_MOST, 1u);
    CHECK(test, log_shows());
    CHECK(test, log_lines(&log_sample, &lines));
    CHECK_EQ_U64(test, lines.bytes, PANEL_LOG_MOST);
    log_sample.text_bytes = PANEL_LOG_MOST + 1u;
    CHECK(test, !log_lines(&log_sample, &lines));
    CHECK(test, !log_shows());
    memset(log_long, 'q', LOG_LONG_LINE);
    log_long[LOG_LONG_LINE] = '\n';
    log_reset(0u, "", 0u);
    log_set_text(log_long, LOG_LONG_LINE + 1u, 1u);
    CHECK(test, log_lines(&log_sample, &lines));
    CHECK(test, log_append_one(&lines, &cursor, log_out, sizeof log_out) > LOG_LONG_LINE);
    log_sample.head.now_s += 61u;
    CHECK(test, log_shows());
    CHECK(test, !log_has_button_part(panel_kit_page()));
}

static bool log_both_reject(void) {
    viewlog_text lines;
    return !log_shows() && !log_lines(&log_sample, &lines);
}

static void t_log_other_run(ctest_t *test) {
    viewlog_cursor cursor;
    viewlog_text first;
    viewlog_text second;
    viewlog_forget(&cursor);
    log_reset(0u, "one\n", 1u);
    CHECK(test, log_lines(&log_sample, &first));
    CHECK(test, log_append_one(&first, &cursor, log_out, sizeof log_out) > 0u);
    log_sample.run += 1u;
    CHECK(test, log_lines(&log_sample, &second));
    CHECK(test, second.key != first.key);
    CHECK(test, log_append_one(&second, &cursor, log_out, sizeof log_out) > 0u);
    CHECK(test, strstr(log_out, "\"clear\":true") != NULL);
}

static void t_log_children_and_words(ctest_t *test) {
    log_reset(1234567u, "one\n", 1u);
    log_sample.state = PANEL_IS_DONE;
    log_sample.title.bytes = 0u;
    CHECK(test, log_shows());
    CHECK_EQ_STR(test, panel_kit_prop("logC_Body", "children"), "[\"logC_head\",\"logC_about\",\"logC_older\",\"logC_view\"]");
    CHECK_EQ_STR(test, panel_kit_prop("logC_older", "text"), "\"1,234,567 older lines are not shown\"");
    CHECK_EQ_STR(test, panel_kit_prop("logC_about_state", "juiTone"), "\"success\"");
    CHECK_EQ_STR(test, panel_kit_prop("logC_about_title", "text"), "\"No title\"");
    log_reset(UINT32_MAX, "one\ntwo\n", 2u);
    CHECK(test, log_both_reject());
}

static void t_log_unsound(ctest_t *test) {
    viewlog_text lines;
    memset(&log_sample, 0, sizeof log_sample);
    CHECK(test, log_both_reject());
    CHECK_EQ_U64(test, log_draw(NULL, &log_sample), 0u);
    CHECK(test, !log_lines(&log_sample, NULL));
    log_reset(0u, "one\ntwo\n", 2u);
    log_sample.lines = 1u;
    CHECK(test, log_both_reject());
    log_reset(0u, "one\ntwo\n", 2u);
    log_sample.lines = 3u;
    CHECK(test, log_both_reject());
    log_reset(0u, "one\ntwo", 1u);
    CHECK(test, log_both_reject());
    log_reset(0u, "one\n", 1u);
    log_sample.head.total = 9u;
    CHECK(test, log_both_reject());
    log_reset(0u, "one\n", 1u);
    log_sample.run = 0u;
    CHECK(test, !log_lines(&log_sample, &lines));
    log_reset(0u, "", 0u);
    CHECK(test, !log_lines(&log_sample, &lines));
}

CTEST_SUITE("log",
            {"judge", t_log_judge},
            {"hidden_words", t_log_hidden_words},
            {"one_more_line", t_log_one_more_line},
            {"other_run", t_log_other_run},
            {"children_and_words", t_log_children_and_words},
            {"sentences_and_no_buttons", t_log_sentences_and_no_buttons},
            {"text_limits_and_clock", t_log_text_limits_and_clock},
            {"unsound", t_log_unsound})
