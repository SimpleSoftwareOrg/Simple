#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/agentrow/tests/agentrow_samples.h"

enum { TEST_ROOM = 16384, TEST_LONG = 600 * 1024, TEST_WHOLE = 1 << 20 };

static const char test_done[] = "{\"type\":\"result\",\"subtype\":\"success\",\"is_error\":false}\n";
static agentrow_scan test_scan;
static char test_room[TEST_ROOM];
static char test_text[TEST_LONG + 256];
static core_buf_t test_into;
static core_buf_t test_input;
static agentrow_mark test_marks[AGENTROW_MARKS_MAX + 1];

static const char *agentrow_test_read(uint32_t row, core_str_t text, size_t piece) {
    bool read = core_buf_init(&test_into, test_room, sizeof test_room) && agentrow_begin(&test_scan, agentrow_at(row)) &&
                agentrow_samples_put(&test_into, &test_scan, text, piece);
    return read ? core_buf_cstr(&test_into) : "not read";
}

static const char *agentrow_test_whole(uint32_t row, const char *text) {
    return agentrow_test_read(row, core_str_from_cstr(text), TEST_WHOLE);
}

static void agentrow_test_fill(size_t count) {
    for (size_t place = 0; place < count; place++) {
        core_buf_put_char(&test_input, 'x');
    }
}

static void agentrow_test_error(size_t before, const char *word, size_t after) {
    (void)core_buf_init(&test_input, test_text, sizeof test_text);
    core_buf_put_str(&test_input, core_str_from_cstr("{\"event\":\"result\",\"result\":{\"status\":\"ERROR\",\"error\":\""));
    agentrow_test_fill(before);
    core_buf_put_str(&test_input, core_str_from_cstr(word));
    agentrow_test_fill(after);
    core_buf_put_str(&test_input, core_str_from_cstr("\"}}\n"));
}

static void agentrow_test_samples(ctest_t *test) {
    for (size_t place = 0; place < AGENTROW_SAMPLES; place++) {
        const agentrow_sample *sample = &agentrow_samples[place];
        CHECK_EQ_STR(test, agentrow_test_whole(sample->row, sample->text), sample->wanted);
        CHECK_EQ_U64(test, test_scan.broken, 0);
    }
}

static void agentrow_test_pieces(ctest_t *test) {
    static const size_t pieces[] = {1, 7, TEST_WHOLE};
    for (size_t place = 0; place < AGENTROW_SAMPLES * 3u; place++) {
        const agentrow_sample *sample = &agentrow_samples[place / 3u];
        core_str_t text = core_str_from_cstr(sample->text);
        CHECK_EQ_STR(test, agentrow_test_read(sample->row, text, pieces[place % 3u]), sample->wanted);
        text.len--;
        CHECK_EQ_STR(test, agentrow_test_read(sample->row, text, pieces[place % 3u]), sample->wanted);
    }
}

static void agentrow_test_success_with_error(ctest_t *test) {
    CHECK_EQ_STR(test, agentrow_test_whole(AGENTROW_CLAUDE, "{\"type\":\"result\",\"subtype\":\"success\",\"is_error\":true}\n"), "failed[]\n");
    CHECK_EQ_STR(test, agentrow_test_whole(AGENTROW_CLAUDE, "{\"is_error\":true,\"subtype\":\"success\",\"type\":\"result\"}\n"), "failed[]\n");
    CHECK_EQ_STR(test, agentrow_test_whole(AGENTROW_CLAUDE, "{\"type\":\"result\",\"subtype\":\"success\"}\n"), "failed[]\n");
    CHECK_EQ_STR(test, agentrow_test_whole(AGENTROW_CLAUDE, test_done), "done[]\n");
}

static void agentrow_test_values(ctest_t *test) {
    static const agentrow_mark marks[] = {
        {.sign = AGENTROW_WORK, .when = {{"a", "null", AGENTROW_IS}}},
        {.sign = AGENTROW_LOGIN, .when = {{"a", "true", AGENTROW_IS}}},
        {.sign = AGENTROW_FAILED, .when = {{"a", "1.50", AGENTROW_IS}}},
        {.sign = AGENTROW_LIMIT, .when = {{"b", "Ab", AGENTROW_HOLDS}}, .take = "c"},
        {.sign = AGENTROW_ANSWER, .when = {{"b", "Ab", AGENTROW_IS}, {"a", "5", AGENTROW_IS}}},
    };
    static const agentrow row = {.session = "s", .marks = marks, .mark_count = 5};
    static const char text[] =
        "{\"a\":null}\n{\"a\":true}\n{\"a\":1.50}\n{\"a\":1.5}\n{\"a\":\"true\"}\n{\"a\":\"True\"}\n{\"b\":\"xaBx\",\"c\":7}\n"
        "{\"b\":\"a b\"}\n{\"b\":\"a\",\"a\":5}\n{\"b\":\"AB\",\"c\":null}\n{\"b\":\"AB\",\"c\":true}\n{\"s\":12}\n{\"a\":5}\n";
    (void)core_buf_init(&test_into, test_room, sizeof test_room);
    CHECK(test, agentrow_begin(&test_scan, &row));
    CHECK(test, agentrow_samples_put(&test_into, &test_scan, core_str_from_cstr(text), TEST_WHOLE));
    CHECK_EQ_STR(test, core_buf_cstr(&test_into),
                 "work[]\nlogin[]\nfailed[]\nnone[]\nlogin[]\nnone[]\nlimit[]7\nnone[]\nnone[]\nlimit[]\nlimit[]\nnone[12]\nnone[]\n");
}

static void agentrow_test_first_mark(ctest_t *test) {
    CHECK_EQ_STR(test, agentrow_test_whole(AGENTROW_OPENCODE,
                                           "{\"type\":\"error\",\"error\":{\"type\":\"provider.quota\",\"message\":\"unauthorized\"}}\n"),
                 "login[]\n");
    CHECK_EQ_STR(test, agentrow_test_whole(AGENTROW_ANTIGRAVITY,
                                           "{\"event\":\"result\",\"result\":{\"error\":\"quota\",\"status\":\"SUCCESS\"}}\n"),
                 "done[]\n");
}

static void agentrow_test_last_value(ctest_t *test) {
    CHECK_EQ_STR(test, agentrow_test_whole(AGENTROW_CLAUDE,
                                           "{\"type\":\"result\",\"subtype\":\"success\",\"is_error\":false,\"is_error\":true,"
                                           "\"session_id\":\"a\",\"session_id\":\"b\"}\n"),
                 "failed[b]\n");
    CHECK_EQ_STR(test, agentrow_test_whole(AGENTROW_CLAUDE,
                                           "{\"type\":\"result\",\"subtype\":\"success\",\"is_error\":false,\"is_error\":{},"
                                           "\"subtype\":[],\"session_id\":\"a\",\"session_id\":{}}\n"),
                 "done[a]\n");
}

static void agentrow_test_places(ctest_t *test) {
    static const char *const elsewhere[] = {
        "[{\"type\":\"text\"}]\n",
        "{\"type\":[\"text\"]}\n",
        "{\"part\":{\"type\":\"text\"}}\n",
        "{\"part\":[{\"type\":\"text\"}]}\n",
        "{\"part\":[[],{\"type\":\"text\"}]}\n",
        "{\"\":{\"type\":\"text\"}}\n",
        "{\"error\":{\"type\":\"provider.auth\"},\"typ\":\"error\"}\n",
        "{\"type.x\":{\"type\":\"text\"}}\n",
        "\"text\"\n",
        "{\"part\":{\"part\":{\"part\":{\"part\":{\"type\":\"text\"}}}}}\n",
    };
    for (size_t place = 0; place < sizeof elsewhere / sizeof elsewhere[0]; place++) {
        CHECK_EQ_STR(test, agentrow_test_whole(AGENTROW_OPENCODE, elsewhere[place]), "none[]\n");
    }
    CHECK_EQ_STR(test, agentrow_test_whole(AGENTROW_OPENCODE, "{\"part\":[{\"a\":[1]},2],\"x\":{\"y\":{}},\"type\":\"text\"}\n"), "answer[]\n");
    CHECK_EQ_STR(test, agentrow_test_whole(AGENTROW_OPENCODE, "{\"type\":\"error\",\"error.type\":\"provider.auth\"}\n"), "failed[]\n");
    CHECK_EQ_STR(test, agentrow_test_whole(AGENTROW_ANTIGRAVITY,
                                           "{\"event\":\"result\",\"result\":[{\"status\":\"SUCCESS\"}]}\n"
                                           "{\"event\":\"result\",\"status\":\"SUCCESS\"}\n"),
                 "failed[]\nfailed[]\n");
}

static void agentrow_test_other_kind(ctest_t *test) {
    CHECK_EQ_STR(test, agentrow_test_whole(AGENTROW_CLAUDE,
                                           "{\"type\":\"x\",\"subtype\":\"success\",\"is_error\":false,"
                                           "\"error\":\"authentication_failed\",\"rate_limit_info\":{\"status\":\"rejected\"}}\n"),
                 "none[]\n");
    CHECK_EQ_STR(test, agentrow_test_whole(AGENTROW_ANTIGRAVITY,
                                           "{\"event\":\"x\",\"result\":{\"status\":\"SUCCESS\",\"error\":\"quota invalid credential "
                                           "unauthorized authentication_error authentication failed\"}}\n"),
                 "none[]\n");
    CHECK_EQ_STR(test, agentrow_test_whole(AGENTROW_OPENCODE,
                                           "{\"type\":\"x\",\"error\":{\"type\":\"provider.quota\",\"message\":\"quota usage limit "
                                           "invalid credential unauthorized authentication_error authentication failed\"}}\n"),
                 "none[]\n");
}

static void agentrow_test_not_read(ctest_t *test) {
    CHECK_EQ_STR(test, agentrow_test_whole(AGENTROW_OPENCODE,
                                           "{\"type\":\"error\",\"error\":{\"name\":\"provider.auth\","
                                           "\"data\":{\"message\":\"unauthorized\"}}}\n"),
                 "failed[]\n");
}

static void agentrow_test_deep(ctest_t *test) {
    static const agentrow_mark marks[] = {{.sign = AGENTROW_DONE, .when = {{"a.b.c.d", "1", AGENTROW_IS}}}};
    static const agentrow row = {.session = "a.b.c.d.e", .marks = marks, .mark_count = 1};
    static const char text[] = "{\"a\":{\"b\":{\"c\":{\"d\":1}}}}\n{\"a\":{\"b\":{\"c\":{\"d\":{\"e\":1}}}}}\n";
    (void)core_buf_init(&test_into, test_room, sizeof test_room);
    CHECK(test, agentrow_begin(&test_scan, &row));
    CHECK(test, agentrow_samples_put(&test_into, &test_scan, core_str_from_cstr(text), TEST_WHOLE));
    CHECK_EQ_STR(test, core_buf_cstr(&test_into), "done[]\nnone[]\n");
}

static void agentrow_test_session_size(ctest_t *test) {
    for (size_t count = AGENTROW_SESSION_MAX - 1u; count <= AGENTROW_SESSION_MAX + 1u; count++) {
        size_t wanted = count > AGENTROW_SESSION_MAX ? 0u : count;
        (void)core_buf_init(&test_input, test_text, sizeof test_text);
        core_buf_put_str(&test_input, core_str_from_cstr("{\"type\":\"text\",\"sessionID\":\""));
        agentrow_test_fill(count);
        core_buf_put_str(&test_input, core_str_from_cstr("\"}\n"));
        CHECK_EQ_U64(test, strlen(agentrow_test_read(AGENTROW_OPENCODE, core_buf_str(&test_input), 7)), strlen("answer[]\n") + wanted);
    }
}

static void agentrow_test_key_size(ctest_t *test) {
    static char name[AGENTROW_PATH_MAX + 2];
    static agentrow_mark mark;
    static agentrow row;
    mark = (agentrow_mark){.sign = AGENTROW_DONE, .when = {{name + 1, "1", AGENTROW_IS}}};
    row = (agentrow){.session = "s", .marks = &mark, .mark_count = 1};
    for (size_t count = AGENTROW_PATH_MAX - 2u; count <= AGENTROW_PATH_MAX; count++) {
        memset(name, 'k', sizeof name);
        name[count + 1u] = '\0';
        (void)core_buf_init(&test_into, test_room, sizeof test_room);
        (void)core_buf_init(&test_input, test_text, sizeof test_text);
        core_buf_put_str(&test_input, core_str_from_cstr("{\"s\":2,\""));
        core_buf_put_str(&test_input, core_str_from_cstr(name + 1));
        core_buf_put_str(&test_input, core_str_from_cstr("\":1}\n"));
        CHECK(test, agentrow_begin(&test_scan, &row));
        CHECK(test, agentrow_samples_put(&test_into, &test_scan, core_buf_str(&test_input), TEST_WHOLE));
        CHECK_EQ_STR(test, core_buf_cstr(&test_into), count < AGENTROW_PATH_MAX ? "done[2]\n" : "none[2]\n");
    }
}

static void agentrow_test_byte_700(ctest_t *test) {
    agentrow_test_error(700, "Quota. Resets in 5m", 0);
    CHECK(test, strstr(agentrow_test_read(AGENTROW_ANTIGRAVITY, core_buf_str(&test_input), 7), "limit[]xxx") != NULL);
    CHECK(test, strstr(core_buf_cstr(&test_into), "xQuota. Resets in 5m\n") != NULL);
    CHECK_EQ_U64(test, core_buf_len(&test_into), strlen("limit[]Quota. Resets in 5m\n") + 700u);
}

static void agentrow_test_text_size(ctest_t *test) {
    static const size_t pieces[] = {7, TEST_WHOLE};
    for (size_t place = 0; place < 2u; place++) {
        agentrow_test_error(0, "quota", 5u * 1024u);
        core_buf_put_str(&test_input, core_str_from_cstr("{\"event\":\"result\",\"result\":{\"status\":\"SUCCESS\"}}\n"));
        CHECK_EQ_STR(test, agentrow_test_read(AGENTROW_ANTIGRAVITY, core_buf_str(&test_input), pieces[place]), "failed[]\ndone[]\n");
        CHECK_EQ_U64(test, test_scan.broken, 0);
        agentrow_test_error(0, "quota", AGENTROW_TEXT_MAX - 5u);
        CHECK_EQ_U64(test, strlen(agentrow_test_read(AGENTROW_ANTIGRAVITY, core_buf_str(&test_input), pieces[place])),
                     strlen("limit[]\n") + AGENTROW_TEXT_MAX);
        agentrow_test_error(0, "quota", AGENTROW_TEXT_MAX - 4u);
        CHECK_EQ_STR(test, agentrow_test_read(AGENTROW_ANTIGRAVITY, core_buf_str(&test_input), pieces[place]), "failed[]\n");
    }
}

static void agentrow_test_long_empty(ctest_t *test) {
    static const agentrow_mark marks[] = {{.sign = AGENTROW_DONE, .when = {{"a", "", AGENTROW_IS}}},
                                          {.sign = AGENTROW_WORK, .when = {{"a", "", AGENTROW_HOLDS}}}};
    static const agentrow row = {.session = "s", .marks = marks, .mark_count = 2};
    (void)core_buf_init(&test_into, test_room, sizeof test_room);
    (void)core_buf_init(&test_input, test_text, sizeof test_text);
    core_buf_put_str(&test_input, core_str_from_cstr("{\"a\":\"\"}\n{\"a\":\"x\"}\n{\"a\":\""));
    agentrow_test_fill(AGENTROW_TEXT_MAX + 1u);
    core_buf_put_str(&test_input, core_str_from_cstr("\"}\n"));
    CHECK(test, agentrow_begin(&test_scan, &row));
    CHECK(test, agentrow_samples_put(&test_into, &test_scan, core_buf_str(&test_input), TEST_WHOLE));
    CHECK_EQ_STR(test, core_buf_cstr(&test_into), "done[]\nwork[]\nnone[]\n");
}

static void agentrow_test_broken(ctest_t *test) {
    static const char *const bad[] = {
        "{\"type\":\"text\"", "Warning: x", "{\"type\":\"text\"} x", "{\"sessionID\":\"a\",\"type\":\"text\",}", "}", "{\"type\":\"te\\q\"}",
        "{\"error\":{\"type\":\"provider.auth\"", "{\"a\":{\"b\":{\"c\":\"x\",",
    };
    for (size_t place = 0; place < sizeof bad / sizeof bad[0]; place++) {
        (void)core_buf_init(&test_input, test_text, sizeof test_text);
        core_buf_put_str(&test_input, core_str_from_cstr(bad[place]));
        core_buf_put_str(&test_input, core_str_from_cstr("\n{\"type\":\"tool_use\"}\n"));
        core_buf_put_str(&test_input, core_str_from_cstr(bad[place]));
        CHECK_EQ_STR(test, agentrow_test_read(AGENTROW_OPENCODE, core_buf_str(&test_input), 7), "work[]\n");
        CHECK_EQ_U64(test, test_scan.broken, 2);
        CHECK_EQ_STR(test, agentrow_test_read(AGENTROW_OPENCODE, core_buf_str(&test_input), TEST_WHOLE), "work[]\n");
        CHECK_EQ_U64(test, test_scan.broken, 2);
    }
}

static void agentrow_test_old_values(ctest_t *test) {
    static const char text[] = "{\"type\":\"error\",\"error\":{\"type\":\"provider.quota\",\"message\":\"resets in 1d\"}}\n"
                               "{\"type\":\"error\",\"error\":{\"type\":\"provider.quota\"}}\n";
    CHECK_EQ_STR(test, agentrow_test_whole(AGENTROW_OPENCODE, text), "limit[]resets in 1d\nlimit[]\n");
}

static void agentrow_test_broken_gives_nothing(ctest_t *test) {
    agentrow_line line;
    core_str_t rest = core_str_from_cstr("{\"sessionID\":\"a\",\"type\":\"text\",}\n");
    CHECK(test, agentrow_begin(&test_scan, agentrow_at(AGENTROW_OPENCODE)));
    CHECK(test, !agentrow_feed(&test_scan, &rest, &line));
    CHECK(test, line.sign == AGENTROW_NO_SIGN && line.session.len == 0u);
}

static void agentrow_test_long_line(const char *start, const char *end) {
    (void)core_buf_init(&test_input, test_text, sizeof test_text);
    core_buf_put_str(&test_input, core_str_from_cstr(start));
    agentrow_test_fill(TEST_LONG);
    core_buf_put_str(&test_input, core_str_from_cstr(end));
    core_buf_put_str(&test_input, core_str_from_cstr("\n{\"type\":\"tool_use\"}\n"));
}

static void agentrow_test_600_kb(ctest_t *test) {
    static const size_t pieces[] = {4096, TEST_WHOLE};
    for (size_t place = 0; place < 2u; place++) {
        agentrow_test_long_line("{\"type\":\"text\",\"text\":\"", "");
        CHECK_EQ_STR(test, agentrow_test_read(AGENTROW_OPENCODE, core_buf_str(&test_input), pieces[place]), "work[]\n");
        CHECK_EQ_U64(test, test_scan.broken, 1);
        agentrow_test_long_line("not a line of JSON ", "");
        CHECK_EQ_STR(test, agentrow_test_read(AGENTROW_OPENCODE, core_buf_str(&test_input), pieces[place]), "work[]\n");
        CHECK_EQ_U64(test, test_scan.broken, 1);
        agentrow_test_long_line("{\"text\":\"", "\",\"type\":\"text\"}");
        CHECK_EQ_STR(test, agentrow_test_read(AGENTROW_OPENCODE, core_buf_str(&test_input), pieces[place]), "answer[]\nwork[]\n");
        CHECK_EQ_U64(test, test_scan.broken, 0);
    }
}

static void agentrow_test_blank(ctest_t *test) {
    CHECK_EQ_STR(test, agentrow_test_whole(AGENTROW_OPENCODE, "\n\r\n  \n{\"type\":\"text\"}\r\n\n \t"), "answer[]\n");
    CHECK_EQ_U64(test, test_scan.broken, 0);
    CHECK_EQ_STR(test, agentrow_test_whole(AGENTROW_OPENCODE, ""), "");
    CHECK_EQ_U64(test, test_scan.broken, 0);
}

static void agentrow_test_no_more_after_end(ctest_t *test) {
    agentrow_line line;
    CHECK_EQ_STR(test, agentrow_test_whole(AGENTROW_CLAUDE, "{\"session_id\":\"s\",\"type\":\"result\"}"), "failed[s]\n");
    CHECK(test, !agentrow_finish(&test_scan, &line));
    CHECK(test, line.sign == AGENTROW_NO_SIGN && line.session.len == 0u && line.taken.len == 0u);
    CHECK_EQ_U64(test, test_scan.broken, 0);
}

static void agentrow_test_depth(ctest_t *test) {
    for (size_t depth = JPULL_DEPTH_CAP - 1u; depth <= JPULL_DEPTH_CAP; depth++) {
        (void)core_buf_init(&test_input, test_text, sizeof test_text);
        core_buf_put_str(&test_input, core_str_from_cstr("{\"a\":"));
        for (size_t place = 0; place < depth * 2u; place++) {
            core_buf_put_char(&test_input, place < depth ? '[' : ']');
        }
        core_buf_put_str(&test_input, core_str_from_cstr(",\"type\":\"text\"}\n"));
        CHECK_EQ_STR(test, agentrow_test_read(AGENTROW_OPENCODE, core_buf_str(&test_input), 7), depth < JPULL_DEPTH_CAP ? "answer[]\n" : "");
        CHECK_EQ_U64(test, test_scan.broken, depth < JPULL_DEPTH_CAP ? 0u : 1u);
    }
}

static bool agentrow_test_path_valid(const char *path) {
    size_t names = 1;
    for (const char *dot = strchr(path, '.'); dot != NULL; dot = strchr(dot + 1, '.')) {
        names++;
    }
    return path[0] != '\0' && strlen(path) <= AGENTROW_PATH_MAX && names <= AGENTROW_LEVELS;
}

static bool agentrow_test_mark_valid(const agentrow_mark *mark) {
    bool valid = mark->sign != AGENTROW_NO_SIGN && mark->when[0].path != NULL;
    for (size_t place = 0; place < AGENTROW_WHENS; place++) {
        const agentrow_when *when = &mark->when[place];
        valid = valid && (when->path == NULL || (agentrow_test_path_valid(when->path) && when->text != NULL && when->text[0] != '\0'));
    }
    return valid && (mark->take == NULL || agentrow_test_path_valid(mark->take));
}

static void agentrow_test_marks_complete(ctest_t *test) {
    for (uint32_t place = 0; agentrow_at(place) != NULL; place++) {
        const agentrow *row = agentrow_at(place);
        CHECK(test, agentrow_begin(&test_scan, row));
        CHECK(test, row->mark_count > 0u && agentrow_test_path_valid(row->session));
        for (uint32_t mark = 0; mark < row->mark_count; mark++) {
            CHECK(test, agentrow_test_mark_valid(&row->marks[mark]));
        }
    }
}

static void agentrow_test_refused_row(ctest_t *test) {
    static agentrow row;
    row = (agentrow){.session = "s", .marks = test_marks, .mark_count = AGENTROW_MARKS_MAX};
    memset(test_marks, 0, sizeof test_marks);
    test_marks[0].take = "a.b";
    test_marks[1].take = "a.b";
    CHECK(test, agentrow_begin(&test_scan, &row));
    row.mark_count = AGENTROW_MARKS_MAX + 1u;
    CHECK(test, !agentrow_begin(&test_scan, &row));
    row.mark_count = 2;
    test_marks[1].take = "a.c";
    CHECK(test, !agentrow_begin(&test_scan, &row));
    test_marks[1].take = NULL;
    row.session = NULL;
    CHECK(test, !agentrow_begin(&test_scan, &row));
    row.session = "s";
    row.marks = NULL;
    CHECK(test, !agentrow_begin(&test_scan, &row));
}

static void agentrow_test_last_of_twelve(ctest_t *test) {
    static agentrow row;
    row = (agentrow){.session = "s", .marks = test_marks, .mark_count = AGENTROW_MARKS_MAX};
    for (size_t place = 0; place < AGENTROW_MARKS_MAX; place++) {
        test_marks[place] = (agentrow_mark){.sign = AGENTROW_WORK, .when = {{"a", "1", AGENTROW_IS}}};
    }
    test_marks[AGENTROW_MARKS_MAX - 1] = (agentrow_mark){
        .sign = AGENTROW_DONE, .when = {{"b", "1", AGENTROW_IS}, {"b", "1", AGENTROW_IS}, {"c", "1", AGENTROW_IS}}};
    (void)core_buf_init(&test_into, test_room, sizeof test_room);
    CHECK(test, agentrow_begin(&test_scan, &row));
    CHECK(test, agentrow_samples_put(&test_into, &test_scan, core_str_from_cstr("{\"b\":1,\"c\":1}\n{\"b\":1}\n{\"c\":1}\n"), TEST_WHOLE));
    CHECK_EQ_STR(test, core_buf_cstr(&test_into), "done[]\nnone[]\nnone[]\n");
}

static void agentrow_test_no_row(ctest_t *test) {
    agentrow_line line;
    core_str_t rest = core_str_from_cstr(test_done);
    CHECK(test, !agentrow_begin(NULL, agentrow_at(0)));
    CHECK(test, !agentrow_begin(&test_scan, NULL));
    CHECK(test, !agentrow_feed(&test_scan, &rest, &line));
    CHECK(test, !agentrow_finish(&test_scan, &line));
}

static void agentrow_test_nothing_given(ctest_t *test) {
    agentrow_line line;
    core_str_t rest = core_str_from_cstr(test_done);
    core_str_t nothing = {NULL, 1};
    CHECK(test, agentrow_begin(&test_scan, agentrow_at(0)));
    CHECK(test, !agentrow_feed(NULL, &rest, &line));
    CHECK(test, !agentrow_feed(&test_scan, NULL, &line));
    CHECK(test, !agentrow_feed(&test_scan, &nothing, &line));
    CHECK(test, !agentrow_feed(&test_scan, &rest, NULL));
    CHECK(test, !agentrow_finish(NULL, &line));
    CHECK(test, !agentrow_finish(&test_scan, NULL));
    CHECK(test, agentrow_feed(&test_scan, &rest, &line));
    CHECK_EQ_U64(test, line.sign, AGENTROW_DONE);
}

CTEST_SUITE(
    "agentrow_read",
    {"every_program_gives_the_expected_signs", agentrow_test_samples},
    {"the_same_in_any_pieces", agentrow_test_pieces},
    {"a_success_that_is_marked_as_an_error_is_not_done", agentrow_test_success_with_error},
    {"values_are_compared_as_they_are_written", agentrow_test_values},
    {"the_first_mark_that_fits_counts", agentrow_test_first_mark},
    {"the_last_of_two_equal_keys_counts", agentrow_test_last_value},
    {"a_value_in_another_place_is_not_a_sign", agentrow_test_places},
    {"a_line_of_another_kind_has_no_sign", agentrow_test_other_kind},
    {"an_error_name_and_a_nested_message_are_not_read", agentrow_test_not_read},
    {"a_path_has_at_most_four_names", agentrow_test_deep},
    {"a_session_has_at_most_64_bytes", agentrow_test_session_size},
    {"a_path_has_at_most_64_bytes", agentrow_test_key_size},
    {"a_word_at_byte_700_is_found", agentrow_test_byte_700},
    {"a_text_of_5_kib_never_matches", agentrow_test_text_size},
    {"a_long_text_is_not_an_empty_one", agentrow_test_long_empty},
    {"a_broken_line_is_counted_and_passed_over", agentrow_test_broken},
    {"a_broken_line_gives_nothing", agentrow_test_broken_gives_nothing},
    {"a_limit_without_a_time_does_not_get_the_last_one", agentrow_test_old_values},
    {"a_line_of_600_kb_is_passed_over", agentrow_test_600_kb},
    {"a_blank_line_is_not_a_broken_one", agentrow_test_blank},
    {"after_the_end_there_is_nothing_more", agentrow_test_no_more_after_end},
    {"a_line_nested_too_deep_is_broken", agentrow_test_depth},
    {"marks_are_complete", agentrow_test_marks_complete},
    {"a_row_that_cannot_be_read_with_is_refused", agentrow_test_refused_row},
    {"the_last_of_twelve_marks_counts", agentrow_test_last_of_twelve},
    {"without_a_row_nothing_is_read", agentrow_test_no_row},
    {"nothing_given_is_refused", agentrow_test_nothing_given})
