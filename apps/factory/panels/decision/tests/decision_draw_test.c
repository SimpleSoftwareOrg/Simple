#include "apps/factory/panels/decision/tests/decision_kit.h"

#include <string.h>

#include "ctest/ctest.h"

static decision_facts draw_sample;
static char draw_long[PANEL_WORDS_MOST + 1];

static bool draw_has(const char *words) {
    return strstr(panel_kit_page(), words) != NULL;
}

static bool draw_has_own_button(void) {
    const char *place = panel_kit_page();
    while ((place = strstr(place, "\"decisionC_")) != NULL) {
        const char *end = strchr(place, '}');
        const char *button = strstr(place, "\"Button\"");
        if (button != NULL && (end == NULL || button < end)) return true;
        place += 1;
    }
    return false;
}

static void draw_max_facts(void) {
    memset(draw_long, 'G', PANEL_WORDS_MOST);
    draw_long[PANEL_WORDS_MOST] = '\0';
    decision_kit_fill(&draw_sample, PANEL_ENTRY_READY);
    draw_sample.run = UINT64_MAX;
    draw_sample.tries = UINT32_MAX;
    draw_sample.pull = UINT32_MAX;
    draw_sample.asked = UINT32_MAX;
    draw_sample.met = UINT16_MAX;
    draw_sample.not_met = UINT16_MAX;
    draw_sample.not_checked = UINT16_MAX;
    draw_sample.passed = UINT16_MAX;
    draw_sample.failed = UINT16_MAX;
    draw_sample.pending = UINT16_MAX;
    draw_sample.change.files = UINT32_MAX;
    draw_sample.change.added = UINT32_MAX;
    draw_sample.change.removed = UINT32_MAX;
    draw_sample.change.marks = UINT32_MAX;
    draw_sample.change.parts = UINT16_MAX;
    draw_sample.change.opened = 1;
    draw_sample.asks = PANEL_ASKS_PUBLISH;
    draw_sample.guarded_total = UINT32_MAX;
    for (uint32_t index = 0; index < PANEL_GUARDED_MOST; index++) {
        panel_words_set(&draw_sample.guarded[index], core_str_from_cstr(draw_long));
    }
    panel_words_set(&draw_sample.title, core_str_from_cstr(draw_long));
    panel_words_set(&draw_sample.ending, core_str_from_cstr(draw_long));
    panel_words_set(&draw_sample.refused, core_str_from_cstr(draw_long));
}

static void t_decision_judge(ctest_t *test) {
    const panel_kit_panel panel = {.name = "decision", .draw = decision_draw, .facts = &draw_sample,
                                   .facts_bytes = sizeof draw_sample, .parts_max = DECISION_KIT_LIMIT};
    decision_kit_fill(&draw_sample, PANEL_ENTRY_READY);
    CHECK_EQ_I64(test, panel_kit_judge(&panel), PANEL_KIT_FINE);
}

static void t_decision_order_and_words(ctest_t *test) {
    decision_kit_fill(&draw_sample, PANEL_ENTRY_READY);
    draw_sample.state = PANEL_IS_LIVE_YOU;
    panel_words_set(&draw_sample.refused, core_str_from_cstr("Earlier press refused"));
    CHECK(test, decision_kit_draws(&draw_sample, NULL));
    CHECK_EQ_STR(test, panel_kit_prop("decisionC_Body", "children"),
                 "[\"decisionC_head\",\"decisionC_title\",\"decisionC_status\",\"decisionC_run_line\","
                 "\"decisionC_points\",\"decisionC_points_note\",\"decisionC_checks\",\"decisionC_pull\","
                 "\"decisionC_change\",\"decisionC_marks\",\"decisionC_guarded\",\"decisionC_refused\"]");
    CHECK_EQ_STR(test, panel_kit_prop("decisionC_status", "text"), "\"finished: all steps ran\"");
    CHECK_EQ_STR(test, panel_kit_prop("decisionC_run_line", "text"), "\"run 41, try 2\"");
    CHECK_EQ_STR(test, panel_kit_prop("decisionC_points", "text"), "\"3 not checked, 1 not met, 5 met\"");
    CHECK_EQ_STR(test, panel_kit_prop("decisionC_points_note", "text"), "\"The agent says so itself.\"");
    CHECK_EQ_STR(test, panel_kit_prop("decisionC_checks", "text"), "\"Checks: 1 failed, 2 pending, 4 passed\"");
    CHECK_EQ_STR(test, panel_kit_prop("decisionC_pull", "text"), "\"Pull request #12\"");
    CHECK_EQ_STR(test, panel_kit_prop("decisionC_change", "text"), "\"3 files, +38 -2, 3 of 3 parts opened\"");
    CHECK_EQ_STR(test, panel_kit_prop("decisionC_marks", "text"),
                 "\"2 lines look like a key or a path: nothing on this page is hidden\"");
    CHECK_EQ_STR(test, panel_kit_prop("decisionC_refused", "text"), "\"Earlier press refused\"");
    CHECK(test, !draw_has("Live only for you"));
    CHECK(test, !draw_has("live only for you"));
    CHECK(test, !draw_has_own_button());
    CHECK(test, !draw_has("decision.answer"));
}

static void t_decision_not_known(ctest_t *test) {
    static const uint8_t bits[] = {PANEL_HAS_POINTS, PANEL_HAS_CHECKS, PANEL_HAS_CHANGE,
                                   PANEL_HAS_MARKS, PANEL_HAS_GUARDED, PANEL_HAS_PULL};
    static const char *const props[] = {"decisionC_points", "decisionC_checks", "decisionC_change",
                                        "decisionC_marks", "decisionC_guarded", "decisionC_pull"};
    static const char *const expected[] = {"\"Points: not known\"",
                                           "\"Checks: not known\"",
                                           "\"Change: not known\"",
                                           "\"Nobody looked for keys yet\"",
                                           "\"Not known whether it touches protected files.\"",
                                           "\"Pull request: not known\""};
    for (uint32_t index = 0; index < sizeof bits / sizeof bits[0]; index++) {
        decision_kit_fill(&draw_sample, PANEL_ENTRY_READY);
        draw_sample.met = 0;
        draw_sample.passed = 0;
        draw_sample.pull = 0;
        draw_sample.change.marks = 0;
        draw_sample.has ^= bits[index];
        CHECK(test, decision_kit_draws(&draw_sample, NULL));
        CHECK_EQ_STR(test, panel_kit_prop(props[index], "text"), expected[index]);
        CHECK_EQ_STR(test, panel_kit_prop("decisionC_points_note", "text"), "\"The agent says so itself.\"");
    }
    decision_kit_fill(&draw_sample, PANEL_ENTRY_READY);
    draw_sample.change.marks = 0;
    CHECK(test, decision_kit_draws(&draw_sample, NULL));
    CHECK_EQ_STR(test, panel_kit_prop("decisionC_marks", "text"), "\"No line looks like a key or a path\"");
}

static void check_protected_empty_names(ctest_t *test) {
    decision_kit_fill(&draw_sample, PANEL_ENTRY_READY);
    decision_kit_guarded(&draw_sample, 2, 0);
    draw_sample.asks = PANEL_ASKS_PUBLISH;
    draw_sample.asked = 5;
    CHECK(test, decision_kit_draws(&draw_sample, NULL));
    CHECK_EQ_STR(test, panel_kit_prop("decisionC_guarded", "text"), "\"This change touches 2 protected files:\"");
    CHECK_EQ_STR(test, panel_kit_prop("decisionC_guarded_more", "text"), "\"2 more\"");
    CHECK(test, strstr(panel_kit_prop("decisionC_ask_happens", "text"), "This change touches 2 protected files: 2 more") != NULL);
}

static void t_decision_protected_files(ctest_t *test) {
    static const uint32_t totals[] = {0, 1, 4, 6};
    static const uint32_t names[] = {0, 1, 4, 4};
    static const char *const headers[] = {"\"No protected files touched.\"",
                                          "\"This change touches 1 protected file:\"",
                                          "\"This change touches 4 protected files:\"",
                                          "\"This change touches 6 protected files:\""};
    for (uint32_t index = 0; index < 4; index++) {
        decision_kit_fill(&draw_sample, PANEL_ENTRY_READY);
        decision_kit_guarded(&draw_sample, totals[index], names[index]);
        draw_sample.asks = PANEL_ASKS_PUBLISH;
        draw_sample.asked = index + 1;
        CHECK(test, decision_kit_draws(&draw_sample, NULL));
        CHECK_EQ_STR(test, panel_kit_prop("decisionC_guarded", "text"), headers[index]);
        if (totals[index] > names[index]) {
            CHECK_EQ_STR(test, panel_kit_prop("decisionC_guarded_more", "text"), "\"2 more\"");
            CHECK(test, strstr(panel_kit_prop("decisionC_ask_happens", "text"), "2 more") != NULL);
        } else {
            CHECK_EQ_STR(test, panel_kit_prop("decisionC_guarded_more", "text"), "none");
        }
        if (names[index] > 0) {
            CHECK(test, strstr(panel_kit_prop("decisionC_ask_happens", "text"), "lib/auth/keys.c") != NULL);
        }
    }
    CHECK_EQ_STR(test, panel_kit_prop("decisionC_guarded_3", "text"), "\"docs/rules.md\"");
    CHECK(test, strstr(panel_kit_prop("decisionC_ask_happens", "text"), "docs/rules.md") != NULL);
    check_protected_empty_names(test);
}

static void draw_hex_digest(char room[PANEL_DIGEST_BYTES * 2 + 1], const uint8_t digest[PANEL_DIGEST_BYTES]) {
    static const char digits[] = "0123456789abcdef";
    for (uint32_t index = 0; index < PANEL_DIGEST_BYTES; index++) {
        room[index * 2] = digits[digest[index] >> 4];
        room[index * 2 + 1] = digits[digest[index] & 0x0fU];
    }
    room[PANEL_DIGEST_BYTES * 2] = '\0';
}

static void check_dialog_fields(ctest_t *test, const char *action_name, const char *open_json, const char *open_path) {
    const char *action_json = panel_kit_prop("decisionC_ask_yes", "action");
    char hex_needle[PANEL_DIGEST_BYTES * 2 + 16];
    char hex_text[PANEL_DIGEST_BYTES * 2 + 1];
    core_buf_t line;
    draw_hex_digest(hex_text, draw_sample.change.digest);
    CHECK(test, core_buf_init(&line, hex_needle, sizeof hex_needle));
    core_buf_put_str(&line, core_str_from_cstr("\"digest\":\""));
    core_buf_put_str(&line, core_str_from_cstr(hex_text));
    core_buf_put_char(&line, '"');
    CHECK(test, strstr(action_json, "\"run\":\"41\"") != NULL);
    CHECK(test, strstr(action_json, action_name) != NULL);
    CHECK(test, strstr(action_json, "\"name\":\"decision.answer\"") != NULL);
    CHECK(test, strstr(action_json, core_buf_cstr(&line)) != NULL);
    CHECK(test, strstr(action_json, "\"agreed\":\"1\"") != NULL);
    CHECK_EQ_STR(test, panel_kit_prop("decisionC_ask", "children"),
                 "[\"decisionC_ask_words\",\"decisionC_ask_no\",\"decisionC_ask_yes\"]");
    CHECK_EQ_STR(test, panel_kit_prop("decisionC_ask_no", "action"),
                 "{\"event\":{\"name\":\"decision.back\",\"context\":{\"run\":\"41\"}}}");
    CHECK_EQ_STR(test, panel_kit_prop("decisionC_ask", "open"), open_json);
    CHECK_EQ_STR(test, panel_kit_data(open_path), "true");
}

static void t_decision_questions(ctest_t *test) {
    decision_kit_fill(&draw_sample, PANEL_ENTRY_READY);
    decision_kit_guarded(&draw_sample, 1, 1);
    draw_sample.asks = PANEL_ASKS_PUBLISH;
    draw_sample.asked = 4;
    CHECK(test, decision_kit_draws(&draw_sample, NULL));
    CHECK(test, strstr(panel_kit_prop("decisionC_Body", "children"), "\"decisionC_ask\"") != NULL);
    CHECK_EQ_STR(test, panel_kit_prop("decisionC_ask", "title"), "\"Publish run 41?\"");
    CHECK_EQ_STR(test, panel_kit_prop("decisionC_ask_happens", "text"),
                 "\"Publishes run 41 as a pull request. This change touches 1 protected file: lib/auth/keys.c\"");
    CHECK_EQ_STR(test, panel_kit_prop("decisionC_ask_stays", "text"), "\"Nothing changes when you leave it.\"");
    CHECK_EQ_STR(test, panel_kit_prop("decisionC_ask_no_t", "text"), "\"Leave it\"");
    CHECK_EQ_STR(test, panel_kit_prop("decisionC_ask_yes_t", "text"), "\"Publish\"");
    CHECK_EQ_STR(test, panel_kit_prop("decisionC_ask_yes", "variant"), "\"primary\"");
    CHECK_EQ_STR(test, panel_kit_prop("decisionC_ask_yes", "juiTone"), "none");
    check_dialog_fields(test, "\"action\":\"publish\"", "{\"@path\":\"/decisionC/ask4\"}", "/decisionC/ask4");
    decision_kit_fill(&draw_sample, PANEL_ENTRY_READY);
    draw_sample.asks = PANEL_ASKS_DISCARD;
    draw_sample.asked = 7;
    CHECK(test, decision_kit_draws(&draw_sample, NULL));
    CHECK(test, strstr(panel_kit_prop("decisionC_Body", "children"), "\"decisionC_ask\"") != NULL);
    CHECK_EQ_STR(test, panel_kit_prop("decisionC_ask", "title"), "\"Discard run 41?\"");
    CHECK_EQ_STR(test, panel_kit_prop("decisionC_ask_happens", "text"), "\"Discards run 41. This cannot be undone.\"");
    CHECK_EQ_STR(test, panel_kit_prop("decisionC_ask_yes_t", "text"), "\"Discard\"");
    CHECK_EQ_STR(test, panel_kit_prop("decisionC_ask_yes", "variant"), "\"primary\"");
    CHECK_EQ_STR(test, panel_kit_prop("decisionC_ask_yes", "juiTone"), "\"error\"");
    check_dialog_fields(test, "\"action\":\"discard\"", "{\"@path\":\"/decisionC/ask7\"}", "/decisionC/ask7");
}

static void t_decision_failed_status(ctest_t *test) {
    decision_kit_fill(&draw_sample, PANEL_ENTRY_FAILED);
    CHECK(test, decision_kit_draws(&draw_sample, NULL));
    CHECK_EQ_STR(test, panel_kit_prop("decisionC_status", "text"), "\"failed: tests failed\"");
    draw_sample.ending.bytes = 0;
    CHECK(test, decision_kit_draws(&draw_sample, NULL));
    CHECK_EQ_STR(test, panel_kit_prop("decisionC_status", "text"), "\"failed\"");
}

static void t_decision_one_file_no_pull(ctest_t *test) {
    decision_kit_fill(&draw_sample, PANEL_ENTRY_READY);
    draw_sample.change.files = 1;
    draw_sample.pull = 0;
    CHECK(test, decision_kit_draws(&draw_sample, NULL));
    CHECK_EQ_STR(test, panel_kit_prop("decisionC_pull", "text"), "\"No pull request\"");
    CHECK_EQ_STR(test, panel_kit_prop("decisionC_change", "text"), "\"1 file, +38 -2, 3 of 3 parts opened\"");
}

static void t_decision_every_line_is_a_child(ctest_t *test) {
    decision_kit_fill(&draw_sample, PANEL_ENTRY_READY);
    decision_kit_guarded(&draw_sample, 6, 4);
    draw_sample.change.opened = 1;
    draw_sample.asks = PANEL_ASKS_PUBLISH;
    draw_sample.asked = 2;
    panel_words_set(&draw_sample.refused, core_str_from_cstr("Earlier press refused"));
    CHECK(test, decision_kit_draws(&draw_sample, NULL));
    CHECK_EQ_STR(test, panel_kit_prop("decisionC_Body", "children"),
                 "[\"decisionC_head\",\"decisionC_title\",\"decisionC_status\",\"decisionC_run_line\","
                 "\"decisionC_points\",\"decisionC_points_note\",\"decisionC_checks\",\"decisionC_pull\","
                 "\"decisionC_change\",\"decisionC_marks\",\"decisionC_open_first\",\"decisionC_guarded\","
                 "\"decisionC_guarded_0\",\"decisionC_guarded_1\",\"decisionC_guarded_2\",\"decisionC_guarded_3\","
                 "\"decisionC_guarded_more\",\"decisionC_refused\",\"decisionC_ask\"]");
    CHECK_EQ_STR(test, panel_kit_prop("decisionC_title", "text"), "\"Fix parser bounds\"");
}

static void t_decision_change_unknown_open_first(ctest_t *test) {
    decision_kit_fill(&draw_sample, PANEL_ENTRY_READY);
    draw_sample.has ^= PANEL_HAS_CHANGE;
    CHECK(test, decision_kit_draws(&draw_sample, NULL));
    CHECK_EQ_STR(test, panel_kit_prop("decisionC_open_first", "text"), "\"Open every part of the change first\"");
}

static void t_decision_guarded_long_more(ctest_t *test) {
    memset(draw_long, 'G', PANEL_WORDS_MOST);
    draw_long[PANEL_WORDS_MOST] = '\0';
    decision_kit_fill(&draw_sample, PANEL_ENTRY_READY);
    draw_sample.run = UINT64_MAX;
    draw_sample.guarded_total = UINT32_MAX;
    panel_words_set(&draw_sample.guarded[0], core_str_from_cstr(draw_long));
    panel_words_set(&draw_sample.guarded[1], core_str_from_cstr("apps/factory/ab.c"));
    draw_sample.asks = PANEL_ASKS_PUBLISH;
    CHECK(test, decision_kit_draws(&draw_sample, NULL));
    CHECK(test, strstr(panel_kit_prop("decisionC_ask_happens", "text"), ", 4294967294 more\"") != NULL);
}

static void t_decision_most(ctest_t *test) {
    uint32_t parts = 0;
    draw_max_facts();
    CHECK(test, decision_kit_draws(&draw_sample, &parts));
    CHECK(test, parts <= DECISION_PARTS);
    CHECK(test, strstr(panel_kit_prop("decisionC_open_first", "text"), "Open every part") != NULL);
    CHECK(test, strstr(panel_kit_prop("decisionC_ask_happens", "text"), " more") != NULL);
}

static void t_decision_unsound_and_empty(ctest_t *test) {
    panels_pen pen = {.fault = A2UI_VIEW_BAD_ARG};
    memset(&draw_sample, 0, sizeof draw_sample);
    CHECK(test, !decision_kit_draws(&draw_sample, NULL));
    CHECK_EQ_U64(test, decision_draw(&pen, &draw_sample), 0);
    decision_kit_fill(&draw_sample, PANEL_ENTRY_STARTED);
    CHECK(test, !decision_kit_draws(&draw_sample, NULL));
    decision_kit_fill(&draw_sample, PANEL_ENTRY_READY);
    draw_sample.change.parts = 2;
    draw_sample.change.opened = 3;
    CHECK(test, !decision_kit_draws(&draw_sample, NULL));
    decision_kit_fill(&draw_sample, PANEL_ENTRY_READY);
    decision_kit_guarded(&draw_sample, 1, 2);
    CHECK(test, !decision_kit_draws(&draw_sample, NULL));
    decision_kit_fill(&draw_sample, PANEL_ENTRY_READY);
    memset(draw_sample.change.digest, 0, PANEL_DIGEST_BYTES);
    CHECK(test, !decision_kit_draws(&draw_sample, NULL));
    memset(&draw_sample, 0, sizeof draw_sample);
    draw_sample.head = panel_kit_head();
    draw_sample.head.total = 0;
    CHECK(test, decision_kit_draws(&draw_sample, NULL));
    CHECK_EQ_STR(test, panel_kit_prop("decisionC_Body", "children"), "[\"decisionC_head\"]");
    draw_sample.change.parts = 2;
    draw_sample.change.opened = 3;
    CHECK(test, !decision_kit_draws(&draw_sample, NULL));
    draw_sample.change.opened = 0;
    decision_kit_guarded(&draw_sample, 1, 2);
    CHECK(test, !decision_kit_draws(&draw_sample, NULL));
}

static void t_decision_draw_clock(ctest_t *test) {
    char saved[256];
    decision_kit_fill(&draw_sample, PANEL_ENTRY_READY);
    draw_sample.asks = PANEL_ASKS_PUBLISH;
    draw_sample.asked = 3;
    CHECK(test, decision_kit_draws(&draw_sample, NULL));
    strncpy(saved, panel_kit_prop("decisionC_ask_yes", "action"), sizeof saved - 1);
    saved[sizeof saved - 1] = '\0';
    draw_sample.head.now_s += 61;
    CHECK(test, decision_kit_draws(&draw_sample, NULL));
    CHECK_EQ_STR(test, panel_kit_prop("decisionC_ask_yes", "action"), saved);
}

CTEST_SUITE("decision_draw",
            {"judge", t_decision_judge},
            {"order_and_words", t_decision_order_and_words},
            {"not_known", t_decision_not_known},
            {"change_unknown_open_first", t_decision_change_unknown_open_first},
            {"protected_files", t_decision_protected_files},
            {"questions", t_decision_questions},
            {"failed_status", t_decision_failed_status},
            {"one_file_no_pull", t_decision_one_file_no_pull},
            {"every_line_is_a_child", t_decision_every_line_is_a_child},
            {"guarded_long_more", t_decision_guarded_long_more},
            {"most", t_decision_most},
            {"unsound_and_empty", t_decision_unsound_and_empty},
            {"draw_clock", t_decision_draw_clock})
