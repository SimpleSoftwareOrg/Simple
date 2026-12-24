#include <string.h>

#include "ctest/ctest.h"
#include "tools/layoutpage/layoutpage.h"
#include "tools/layoutpage/session_client_txt.h"
#include "tools/layoutpage/session_server_txt.h"

static layoutpage page;
static char answer_bytes[LAYOUTPAGE_ANSWER_MAX];
static core_buf_t answer;

static layoutpage_rc begin(void) {
    return core_buf_init(&answer, answer_bytes, sizeof answer_bytes) ? layoutpage_begin(&page, &answer) : LAYOUTPAGE_BROKEN;
}

static layoutpage_rc send(core_str_t line) {
    return core_buf_init(&answer, answer_bytes, sizeof answer_bytes) ? layoutpage_line(&page, line, &answer) : LAYOUTPAGE_BROKEN;
}

static void check_answer(ctest_t *test, core_str_t *left) {
    core_str_t text = core_buf_str(&answer);
    if (!core_str_starts_with(*left, text)) {
        CHECK_EQ_STR(test, core_buf_cstr(&answer), left->ptr);
        return;
    }
    left->ptr += text.len;
    left->len -= text.len;
}

static void t_a_session_is_pinned_byte_for_byte(ctest_t *test) {
    static const layoutpage_rc results[] = {LAYOUTPAGE_SHOWN, LAYOUTPAGE_SHOWN, LAYOUTPAGE_SHOWN, LAYOUTPAGE_SHOWN, LAYOUTPAGE_SHOWN,
                                            LAYOUTPAGE_SHOWN, LAYOUTPAGE_REFUSED, LAYOUTPAGE_REFUSED, LAYOUTPAGE_SHOWN};
    core_str_t lines = core_str_from_cstr((const char *)session_client_txt);
    core_str_t left = core_str_from_cstr((const char *)session_server_txt);
    core_str_t line;
    uint32_t count = 0;
    CHECK_EQ_I64(test, begin(), LAYOUTPAGE_SHOWN);
    check_answer(test, &left);
    while (count < sizeof results / sizeof results[0] && core_str_split_once(lines, core_str_from_cstr("\n"), &line, &lines)) {
        CHECK_EQ_I64(test, send(line), results[count]);
        check_answer(test, &left);
        count++;
    }
    CHECK_EQ_U64(test, count, sizeof results / sizeof results[0]);
    CHECK_EQ_U64(test, left.len, 0);
    CHECK_EQ_U64(test, lines.len, 0);
}

static void t_a_line_that_is_no_change_gets_no_answer(ctest_t *test) {
    static const char *const lines[] = {
        "",
        "{",
        "{\"version\":\"1.0\",\"action\":{\"name\":\"buy\",\"surfaceId\":\"layoutpage\",\"sourceComponentId\":\"a\","
        "\"timestamp\":\"2030-01-01T00:00:00Z\",\"context\":{\"change\":\"undo\",\"base\":0}}}",
        "{\"version\":\"1.0\",\"action\":{\"name\":\"layout.change\",\"surfaceId\":\"other\",\"sourceComponentId\":\"a\","
        "\"timestamp\":\"2030-01-01T00:00:00Z\",\"context\":{\"change\":\"standard\",\"base\":0}}}",
        "{\"version\":\"1.0\",\"action\":{\"name\":\"layout.change\",\"surfaceId\":\"layoutpage\",\"sourceComponentId\":\"a\","
        "\"timestamp\":\"2030-01-01T00:00:00Z\",\"context\":{\"change\":\"close runs\",\"base\":4294967296}}}",
        "{\"version\":\"1.0\",\"action\":{\"name\":\"layout.change\",\"surfaceId\":\"layoutpage\",\"sourceComponentId\":\"a\","
        "\"timestamp\":\"2030-01-01T00:00:00Z\",\"context\":{\"base\":0}}}",
    };
    CHECK_EQ_I64(test, begin(), LAYOUTPAGE_SHOWN);
    for (size_t index = 0; index < sizeof lines / sizeof lines[0]; index++) {
        CHECK_EQ_I64(test, send(core_str_from_cstr(lines[index])), LAYOUTPAGE_NO_ACTION);
        CHECK_EQ_U64(test, core_buf_str(&answer).len, 0);
    }
    CHECK_EQ_U64(test, page.history.revision, 1);
}

static void t_a_panel_the_program_does_not_have_is_refused(ctest_t *test) {
    CHECK_EQ_I64(test, begin(), LAYOUTPAGE_SHOWN);
    CHECK_EQ_I64(test,
                 send(core_str_from_cstr("{\"version\":\"1.0\",\"action\":{\"name\":\"layout.change\",\"surfaceId\":\"layoutpage\","
                                         "\"sourceComponentId\":\"Dock\",\"timestamp\":\"2030-01-01T00:00:00Z\","
                                         "\"context\":{\"change\":\"add ghost left runs\",\"base\":1}}}")),
                 LAYOUTPAGE_REFUSED);
    CHECK_EQ_U64(test, page.history.revision, 1);
    CHECK_EQ_STR(test, page.history.texts[page.history.steps], page.history.standard);
    CHECK(test, core_buf_str(&answer).len > 0);
}

static layoutpage_rc change(const char *words) {
    static char bytes[512];
    core_buf_t line;
    if (!core_buf_init(&line, bytes, sizeof bytes)) return LAYOUTPAGE_BROKEN;
    core_buf_put_str(&line, core_str_from_cstr("{\"version\":\"1.0\",\"action\":{\"name\":\"layout.change\",\"surfaceId\":\"layoutpage\","
                                               "\"sourceComponentId\":\"Dock\",\"timestamp\":\"2030-01-01T00:00:00Z\",\"context\":{\"change\":\""));
    core_buf_put_str(&line, core_str_from_cstr(words));
    core_buf_put_str(&line, core_str_from_cstr("\",\"base\":"));
    core_buf_put_char(&line, (char)('0' + (int)(page.history.revision % 10)));
    core_buf_put_str(&line, core_str_from_cstr("}}}"));
    return send(core_buf_str(&line));
}

static void t_a_side_and_tiles_reach_the_page(ctest_t *test) {
    CHECK_EQ_I64(test, begin(), LAYOUTPAGE_SHOWN);
    CHECK_EQ_I64(test, change("move cost side left"), LAYOUTPAGE_SHOWN);
    CHECK(test, strstr(core_buf_cstr(&answer), "/closed") == NULL);
    CHECK_EQ_I64(test, change("tiles machines"), LAYOUTPAGE_SHOWN);
    CHECK_EQ_I64(test, change("phone cost 0"), LAYOUTPAGE_SHOWN);
    CHECK_EQ_STR(test, core_buf_cstr(&answer),
                 "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"layoutpage\",\"path\":\"/dock/layout\","
                 "\"value\":\"left(320:tabs(cost));row(600:tabs(runs,alarms),400:tiles(1:machines));phone(cost)\"}}\n"
                 "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"layoutpage\",\"path\":\"/dock/revision\",\"value\":4}}\n");
}

CTEST_SUITE("layoutpage",
            {"a_session_is_pinned_byte_for_byte", t_a_session_is_pinned_byte_for_byte},
            {"a_line_that_is_no_change_gets_no_answer", t_a_line_that_is_no_change_gets_no_answer},
            {"a_side_and_tiles_reach_the_page", t_a_side_and_tiles_reach_the_page},
            {"a_panel_the_program_does_not_have_is_refused", t_a_panel_the_program_does_not_have_is_refused})
