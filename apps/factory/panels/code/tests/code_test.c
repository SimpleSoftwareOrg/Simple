#include "apps/factory/panels/code/code.h"

#include <string.h>

#include "apps/factory/panels/panel/tests/panel_kit.h"
#include "ctest/ctest.h"
#include "systems/factory_work/run/patch/patch.h"
#include "systems/factory_work/run/patch_page/patch_page.h"

enum {
    CODE_LIMIT = CODE_PARTS + 1,
    CODE_OUT = 65536,
    CODE_LONG_LINE = 4096,
    CODE_PAGE_WIDTH = 48,
    CODE_PAGE_ROWS = 240,
    CODE_WALK_MAX = 128,
    CODE_SAVED = 512,
    CODE_JOINED = 524288
};

static code_facts code_sample;
static char code_out[CODE_OUT];
static char code_out_ref[CODE_OUT];
static char code_long[PANEL_CODE_MOST + 4];
static char code_patch[PATCH_BYTES_MAX + 128];
static char code_whole[CODE_JOINED];
static char code_forward[CODE_JOINED];
static char code_backward[CODE_JOINED];
static char code_part_buf[PANEL_CODE_MOST + 16];
static char code_saved_prev[CODE_SAVED];
static char code_saved_next[CODE_SAVED];
static uint32_t code_drawn;
static uint32_t code_offsets[CODE_WALK_MAX];
static uint32_t code_lengths[CODE_WALK_MAX];

static const char code_key_head[] = "sk" "-";
static const char code_key_tail[] = "abcdefghijklmnopqrst";

static uint32_t code_wrap(panels_pen *pen, const void *facts) {
    code_drawn = code_draw(pen, facts);
    return code_drawn;
}

static bool code_shows(void) {
    const panel_kit_panel panel = {.name = "code", .draw = code_wrap, .parts_max = CODE_LIMIT};
    return panel_kit_draws(&panel, &code_sample);
}

static void code_set_text(const char *text, uint32_t bytes) {
    code_sample.text_bytes = bytes;
    if (bytes > 0u && bytes <= PANEL_CODE_MOST) memcpy(code_sample.text, text, bytes);
}

static void code_reset(uint32_t part, uint16_t parts, uint16_t opened) {
    memset(&code_sample, 0, sizeof code_sample);
    code_sample.head = panel_kit_head();
    code_sample.head.total = parts;
    code_sample.run = 41u;
    panel_words_set(&code_sample.title, core_str_from_cstr("Fix parser"));
    code_sample.change.digest[0] = 0xab;
    code_sample.change.digest[1] = 0xcd;
    code_sample.change.digest[2] = 0xef;
    code_sample.change.digest[3] = 0x01;
    code_sample.change.bytes = 5325u;
    code_sample.change.files = 3u;
    code_sample.change.added = 38u;
    code_sample.change.removed = 2u;
    code_sample.change.marks = 4u;
    code_sample.change.parts = parts;
    code_sample.change.opened = opened;
    code_sample.part = part;
    code_sample.has = PANEL_HAS_CHANGE | PANEL_HAS_MARKS;
    code_set_text("+added\n-removed\n", 16u);
}

static uint32_t code_parse_part(const char *action) {
    const char *place = strstr(action, "\"part\":\"");
    uint32_t value = 0u;
    if (place == NULL) return 0u;
    place += 8;
    while (*place >= '0' && *place <= '9') {
        value = value * 10u + (uint32_t)(*place - '0');
        place++;
    }
    return value;
}

static uint32_t code_append_one(const viewlog_text *lines, viewlog_cursor *cursor, char *into, uint32_t cap) {
    viewlog_out out = {.bytes = into, .cap = cap, .room = cap, .len = 0u};
    viewlog_said said = viewlog_append(lines, cursor, &out);
    if (said != VIEWLOG_SAID_UNIT) return 0u;
    into[out.len] = '\0';
    return out.len;
}

static void t_code_judge(ctest_t *test) {
    const panel_kit_panel panel = {.name = "code", .draw = code_draw, .facts = &code_sample,
                                   .facts_bytes = sizeof code_sample, .parts_max = CODE_LIMIT};
    code_reset(2u, 3u, 2u);
    CHECK_EQ_I64(test, panel_kit_judge(&panel), PANEL_KIT_FINE);
}

static uint32_t code_build_big_patch(void) {
    core_buf_t buf;
    uint32_t line_count = 0u;
    (void)core_buf_init(&buf, code_patch, sizeof code_patch);
    core_buf_put_str(&buf, core_str_from_cstr("diff --git a/big.txt b/big.txt\nindex 1111111..2222222 100644\n"
                                              "--- a/big.txt\n+++ b/big.txt\n@@ -0,0 +1,4200 @@\n"));
    while (core_buf_len(&buf) + 64u <= PATCH_BYTES_MAX) {
        core_buf_put_str(&buf, core_str_from_cstr("+line "));
        core_buf_put_u64(&buf, line_count);
        core_buf_put_str(&buf, core_str_from_cstr(" abcdefghijklmnopqrstuvwxyz01234567890123456789\n"));
        line_count++;
    }
    return core_buf_len(&buf) & UINT32_MAX;
}

static uint32_t code_cut_part(uint32_t patch_len, uint32_t zero_part, uint32_t *len_out) {
    const patch_page_ask ask = {.part = zero_part, .width = CODE_PAGE_WIDTH, .bytes = PANEL_CODE_MOST, .rows = CODE_PAGE_ROWS};
    core_buf_t into;
    patch_page got;
    (void)core_buf_init(&into, code_part_buf, sizeof code_part_buf);
    got = patch_page_write(&into, (core_str_t){code_patch, patch_len}, &ask);
    *len_out = core_buf_len(&into) & UINT32_MAX;
    return got.parts;
}

static void code_walk_backward(ctest_t *test, uint32_t parts) {
    uint32_t cur = parts;
    uint32_t step = parts;
    while (step > 0u) {
        uint32_t len;
        step--;
        len = code_lengths[step];
        code_reset(cur, (uint16_t)parts, (uint16_t)parts);
        code_set_text(code_forward + code_offsets[step], len);
        CHECK(test, code_shows());
        CHECK_EQ_MEM(test, code_forward + code_offsets[step], len, code_whole + code_offsets[step], len);
        memcpy(code_backward + code_offsets[step], code_forward + code_offsets[step], len);
        if (step > 0u) {
            CHECK(test, strcmp(panel_kit_prop("codeC_prev", "action"), "none") != 0);
            cur = code_parse_part(panel_kit_prop("codeC_prev", "action"));
            CHECK_EQ_U64(test, cur, step);
        } else {
            CHECK_EQ_STR(test, panel_kit_prop("codeC_prev", "action"), "none");
        }
    }
}

static uint32_t code_walk_step(ctest_t *test, uint32_t step, uint32_t parts, uint32_t len) {
    code_set_text(code_part_buf, len);
    CHECK(test, code_shows());
    if (step + 1u < parts) {
        CHECK_EQ_U64(test, code_parse_part(panel_kit_prop("codeC_next", "action")), step + 2u);
        return step + 2u;
    }
    CHECK_EQ_STR(test, panel_kit_prop("codeC_next", "action"), "none");
    return 0u;
}

static uint32_t code_walk_forward(ctest_t *test, uint32_t patch_len, uint32_t parts, uint32_t first_len) {
    uint32_t cur = 1u;
    uint32_t used = 0u;
    uint32_t len = first_len;
    for (uint32_t step = 0u; step < parts; step++) {
        if (step > 0u) CHECK_EQ_U64(test, code_cut_part(patch_len, cur - 1u, &len), parts);
        CHECK(test, len > 0u && len <= PANEL_CODE_MOST);
        code_reset(cur, (uint16_t)parts, (uint16_t)(step + 1u));
        code_offsets[step] = used;
        code_lengths[step] = len;
        memcpy(code_forward + used, code_part_buf, len);
        used += len;
        cur = code_walk_step(test, step, parts, len);
    }
    return used;
}

static void t_code_longest_patch(ctest_t *test) {
    const patch_page_ask whole_ask = {.part = 0u, .width = CODE_PAGE_WIDTH, .bytes = UINT32_MAX, .rows = UINT32_MAX};
    uint32_t patch_len = code_build_big_patch();
    uint32_t len = 0u;
    uint32_t parts;
    uint32_t used;
    core_buf_t whole_buf;
    CHECK(test, core_buf_init(&whole_buf, code_whole, sizeof code_whole));
    (void)patch_page_write(&whole_buf, (core_str_t){code_patch, patch_len}, &whole_ask);
    CHECK(test, !core_buf_overflow(&whole_buf));
    parts = code_cut_part(patch_len, 0u, &len);
    CHECK(test, parts > 2u && parts <= CODE_WALK_MAX);
    used = code_walk_forward(test, patch_len, parts, len);
    CHECK_EQ_U64(test, used, core_buf_len(&whole_buf));
    CHECK_EQ_MEM(test, code_forward, used, code_whole, core_buf_len(&whole_buf));
    code_walk_backward(test, parts);
    CHECK_EQ_MEM(test, code_backward, used, code_whole, core_buf_len(&whole_buf));
}

static void code_check_view_props(ctest_t *test) {
    CHECK_EQ_STR(test, panel_kit_prop("codeC_view", "label"), "\"Change\"");
    CHECK_EQ_STR(test, panel_kit_prop("codeC_view", "diff"), "true");
    CHECK_EQ_STR(test, panel_kit_prop("codeC_view", "maxLines"), "0");
    CHECK_EQ_STR(test, panel_kit_prop("codeC_view", "followTail"), "false");
    CHECK_EQ_STR(test, panel_kit_prop("codeC_view", "@catalogId"), "\"io.github.simplesoftwareorg.jui.log.v1\"");
    CHECK_EQ_STR(test, panel_kit_prop("codeC_marks", "juiVerbatim"), "true");
}

static void code_check_foreign(ctest_t *test, viewlog_cursor *cursor) {
    static const char foreign[] = "diff --git a/x b/x\n@@ -1 +1 @@\n+{\"@path\":\"/k\"}\n\n end\n";
    viewlog_text lines;
    code_set_text(foreign, (uint32_t)(sizeof foreign - 1u));
    CHECK(test, code_shows());
    CHECK(test, code_lines(&code_sample, &lines));
    CHECK_EQ_U64(test, lines.first, 0u);
    CHECK_EQ_U64(test, lines.end, 5u);
    viewlog_forget(cursor);
    CHECK(test, code_append_one(&lines, cursor, code_out, sizeof code_out) > 0u);
    CHECK(test, strstr(code_out, "\"lines\":[\"diff --git a/x b/x\",\"@@ -1 +1 @@\",\"+{\\\"@path\\\":\\\"/k\\\"}\",\"\",\" end\"]") != NULL);
    code_check_view_props(test);
}

static void t_code_text_limits_and_foreign(ctest_t *test) {
    viewlog_text lines;
    viewlog_cursor cursor = {0};
    memset(code_long, 'a', PANEL_CODE_MOST);
    code_reset(1u, 1u, 1u);
    code_set_text(code_long, PANEL_CODE_MOST);
    CHECK(test, code_shows() && code_lines(&code_sample, &lines));
    CHECK_EQ_U64(test, lines.bytes, PANEL_CODE_MOST);
    CHECK_EQ_U64(test, lines.first, 0u);
    CHECK_EQ_U64(test, lines.end, 1u);
    CHECK(test, lines.plain);
    code_sample.text_bytes = PANEL_CODE_MOST + 1u;
    CHECK(test, !code_lines(&code_sample, &lines) && !code_shows());
    memset(code_long, 'b', CODE_LONG_LINE);
    code_long[CODE_LONG_LINE] = '\n';
    code_reset(1u, 1u, 1u);
    code_set_text(code_long, CODE_LONG_LINE + 1u);
    CHECK(test, code_lines(&code_sample, &lines));
    CHECK(test, code_append_one(&lines, &cursor, code_out, sizeof code_out) > CODE_LONG_LINE);
    code_check_foreign(test, &cursor);
}

static void code_make_key(char room[64]) {
    core_buf_t buf;
    (void)core_buf_init(&buf, room, 64u);
    core_buf_put_str(&buf, core_str_from_cstr("+key "));
    core_buf_put_str(&buf, core_str_from_cstr(code_key_head));
    core_buf_put_str(&buf, core_str_from_cstr(code_key_tail));
    core_buf_put_char(&buf, '\n');
}

static void t_code_hidden_words(ctest_t *test) {
    char secret_line[64];
    char token[32];
    core_buf_t tok;
    viewlog_text lines;
    viewlog_text ref;
    viewlog_cursor cursor = {0};
    viewlog_cursor ref_cursor = {0};
    uint32_t got_len;
    uint32_t ref_len;
    code_make_key(secret_line);
    (void)core_buf_init(&tok, token, sizeof token);
    core_buf_put_str(&tok, core_str_from_cstr(code_key_head));
    core_buf_put_str(&tok, core_str_from_cstr(code_key_tail));
    code_reset(1u, 1u, 1u);
    code_sample.change.marks = 1u;
    code_set_text(secret_line, (uint32_t)strlen(secret_line));
    CHECK(test, code_shows());
    CHECK_EQ_STR(test, panel_kit_prop("codeC_marks", "text"), "\"1 line looks like a key or a path: nothing on this page is hidden\"");
    CHECK(test, code_lines(&code_sample, &lines));
    CHECK(test, (lines.key >> 63) == 1u);
    got_len = code_append_one(&lines, &cursor, code_out, sizeof code_out);
    CHECK(test, got_len > 0u);
    CHECK(test, strstr(code_out, token) != NULL);
    ref = (viewlog_text){.key = lines.key, .first = 0u, .end = 1u, .text = secret_line, .bytes = (uint32_t)strlen(secret_line), .plain = true};
    ref_len = code_append_one(&ref, &ref_cursor, code_out_ref, sizeof code_out_ref);
    CHECK_EQ_MEM(test, code_out, got_len, code_out_ref, ref_len);
}

static void code_check_other_keys(ctest_t *test, uint64_t base_key) {
    viewlog_text other_run;
    viewlog_text other_digest;
    code_sample.run = 42u;
    CHECK(test, code_lines(&code_sample, &other_run));
    CHECK(test, other_run.key != base_key);
    code_sample.run = 41u;
    code_sample.change.digest[7] = 0x99u;
    CHECK(test, code_lines(&code_sample, &other_digest));
    CHECK(test, other_digest.key != base_key);
}

static void t_code_turn_page_and_keys(ctest_t *test) {
    viewlog_text first;
    viewlog_text second;
    viewlog_cursor cursor = {0};
    code_reset(1u, 2u, 1u);
    CHECK(test, code_lines(&code_sample, &first));
    code_reset(2u, 2u, 2u);
    CHECK(test, code_lines(&code_sample, &second));
    CHECK(test, first.key != second.key);
    CHECK(test, code_append_one(&first, &cursor, code_out, sizeof code_out) > 0u);
    CHECK(test, strstr(code_out, "\"clear\":true") == NULL);
    CHECK(test, code_append_one(&second, &cursor, code_out, sizeof code_out) > 0u);
    CHECK(test, strstr(code_out, "\"clear\":true") != NULL);
    code_check_other_keys(test, second.key);
}

static void t_code_wide_keys(ctest_t *test) {
    viewlog_text low;
    viewlog_text high;
    code_reset(2u, 300u, 2u);
    CHECK(test, code_lines(&code_sample, &low));
    code_reset(258u, 300u, 2u);
    CHECK(test, code_lines(&code_sample, &high));
    CHECK(test, high.key != low.key);
    code_reset(2u, 300u, 2u);
    code_sample.run = 297u;
    CHECK(test, code_lines(&code_sample, &high));
    CHECK(test, high.key != low.key);
}

static void t_code_children_and_words(ctest_t *test) {
    code_reset(2u, 3u, 2u);
    code_sample.title.bytes = 0u;
    CHECK(test, code_shows());
    CHECK_EQ_STR(test, panel_kit_prop("codeC_title", "text"), "\"No title\"");
    CHECK_EQ_STR(test, panel_kit_prop("codeC_prev_t", "text"), "\"Previous part\"");
    CHECK_EQ_STR(test, panel_kit_prop("codeC_next_t", "text"), "\"Next part\"");
    CHECK_EQ_STR(test, panel_kit_prop("codeC_buttons", "children"), "[\"codeC_prev\",\"codeC_next\"]");
    CHECK_EQ_STR(test, panel_kit_prop("codeC_Body", "children"),
                 "[\"codeC_head\",\"codeC_title\",\"codeC_size\",\"codeC_marks\",\"codeC_which\","
                 "\"codeC_waits\",\"codeC_buttons\",\"codeC_view\"]");
}

static void t_code_sentences_and_nav(ctest_t *test) {
    code_reset(0u, 0u, 0u);
    CHECK(test, code_shows());
    CHECK_EQ_STR(test, panel_kit_prop("codeC_Body", "children"), "[\"codeC_head\"]");
    code_reset(0u, 3u, 0u);
    CHECK(test, code_shows());
    CHECK_EQ_STR(test, panel_kit_prop("codeC_Body", "children"), "[\"codeC_head\"]");
    code_reset(1u, 1u, 1u);
    CHECK(test, code_shows());
    CHECK_EQ_STR(test, panel_kit_prop("codeC_which", "text"), "\"The whole change\"");
    CHECK_EQ_STR(test, panel_kit_prop("codeC_buttons", "children"), "none");
    CHECK_EQ_STR(test, panel_kit_prop("codeC_waits", "text"), "none");
    CHECK_EQ_STR(test, panel_kit_prop("codeC_size_v", "text"), "\"3 files, +38 \xE2\x88\x92" "2, 5.2 KB\"");
    CHECK_EQ_STR(test, panel_kit_prop("codeC_marks", "text"), "\"4 lines look like a key or a path: nothing on this page is hidden\"");
    code_reset(2u, 3u, 2u);
    code_sample.change.marks = 0u;
    code_sample.change.files = 1u;
    code_sample.change.bytes = 500u;
    CHECK(test, code_shows());
    CHECK_EQ_STR(test, panel_kit_prop("codeC_size_v", "text"), "\"1 file, +38 \xE2\x88\x92" "2, 500 B\"");
    CHECK_EQ_STR(test, panel_kit_prop("codeC_marks", "text"), "\"No line looks like a key or a path\"");
    CHECK_EQ_STR(test, panel_kit_prop("codeC_which", "text"), "\"Part 2 of 3, 2 opened\"");
    CHECK_EQ_STR(test, panel_kit_prop("codeC_waits", "text"), "\"Publish waits until every part was opened.\"");
    CHECK_EQ_STR(test, panel_kit_prop("codeC_prev", "action"),
                 "{\"event\":{\"name\":\"code.previous\",\"context\":{\"run\":\"41\",\"patch\":\"abcdef01\",\"part\":\"1\"}}}");
    CHECK_EQ_STR(test, panel_kit_prop("codeC_next", "action"),
                 "{\"event\":{\"name\":\"code.next\",\"context\":{\"run\":\"41\",\"patch\":\"abcdef01\",\"part\":\"3\"}}}");
    CHECK_EQ_U64(test, code_drawn, CODE_PARTS);
}

static void code_check_single_has_bits(ctest_t *test) {
    code_reset(1u, 2u, 1u);
    code_sample.has = PANEL_HAS_MARKS;
    CHECK(test, code_shows());
    CHECK_EQ_STR(test, panel_kit_prop("codeC_size_v", "text"), "\"not known\"");
    CHECK_EQ_STR(test, panel_kit_prop("codeC_marks", "text"),
                 "\"4 lines look like a key or a path: nothing on this page is hidden\"");
    code_sample.has = PANEL_HAS_CHANGE;
    CHECK(test, code_shows());
    CHECK_EQ_STR(test, panel_kit_prop("codeC_size_v", "text"), "\"3 files, +38 \xE2\x88\x92" "2, 5.2 KB\"");
    CHECK_EQ_STR(test, panel_kit_prop("codeC_marks", "text"), "\"Nobody looked for keys yet\"");
}

static void code_check_waits_vs_part(ctest_t *test) {
    code_reset(3u, 3u, 2u);
    CHECK(test, code_shows());
    CHECK_EQ_STR(test, panel_kit_prop("codeC_waits", "text"), "\"Publish waits until every part was opened.\"");
    code_reset(1u, 3u, 3u);
    CHECK(test, code_shows());
    CHECK_EQ_STR(test, panel_kit_prop("codeC_waits", "text"), "none");
}

static void t_code_unknown_and_edges(ctest_t *test) {
    code_check_single_has_bits(test);
    code_check_waits_vs_part(test);
    code_reset(1u, 2u, 1u);
    code_sample.has = 0u;
    code_sample.change.bytes = 2097152u;
    CHECK(test, code_shows());
    CHECK_EQ_STR(test, panel_kit_prop("codeC_size_v", "text"), "\"not known\"");
    CHECK_EQ_STR(test, panel_kit_prop("codeC_marks", "text"), "\"Nobody looked for keys yet\"");
    CHECK_EQ_STR(test, panel_kit_prop("codeC_buttons", "children"), "[\"codeC_next\"]");
    CHECK_EQ_STR(test, panel_kit_prop("codeC_prev", "action"), "none");
    code_reset(2u, 2u, 2u);
    code_sample.change.bytes = 2097152u;
    CHECK(test, code_shows());
    CHECK_EQ_STR(test, panel_kit_prop("codeC_size_v", "text"), "\"3 files, +38 \xE2\x88\x92" "2, 2.0 MB\"");
    CHECK_EQ_STR(test, panel_kit_prop("codeC_buttons", "children"), "[\"codeC_prev\"]");
    CHECK_EQ_STR(test, panel_kit_prop("codeC_next", "action"), "none");
    CHECK_EQ_STR(test, panel_kit_prop("codeC_waits", "text"), "none");
    code_reset(65534u, 65535u, 65534u);
    CHECK(test, code_shows());
    CHECK_EQ_STR(test, panel_kit_prop("codeC_which", "text"), "\"Part 65534 of 65535, 65534 opened\"");
    CHECK_EQ_STR(test, panel_kit_prop("codeC_next", "action"),
                 "{\"event\":{\"name\":\"code.next\",\"context\":{\"run\":\"41\",\"patch\":\"abcdef01\",\"part\":\"65535\"}}}");
    code_reset(65535u, 65535u, 65535u);
    CHECK(test, code_shows());
    CHECK_EQ_STR(test, panel_kit_prop("codeC_next", "action"), "none");
    CHECK_EQ_STR(test, panel_kit_prop("codeC_waits", "text"), "none");
}

static void t_code_clock(ctest_t *test) {
    code_reset(2u, 3u, 2u);
    CHECK(test, code_shows());
    strncpy(code_saved_prev, panel_kit_prop("codeC_prev", "action"), CODE_SAVED - 1u);
    strncpy(code_saved_next, panel_kit_prop("codeC_next", "action"), CODE_SAVED - 1u);
    code_sample.head.now_s += 61u;
    CHECK(test, code_shows());
    CHECK_EQ_STR(test, panel_kit_prop("codeC_prev", "action"), code_saved_prev);
    CHECK_EQ_STR(test, panel_kit_prop("codeC_next", "action"), code_saved_next);
}

static bool code_both_reject(void) {
    viewlog_text lines;
    return !code_shows() && !code_lines(&code_sample, &lines);
}

static void t_code_unsound(ctest_t *test) {
    viewlog_text lines;
    memset(&code_sample, 0, sizeof code_sample);
    CHECK(test, code_both_reject());
    CHECK_EQ_U64(test, code_draw(NULL, &code_sample), 0u);
    CHECK(test, !code_lines(&code_sample, NULL));
    code_reset(4u, 3u, 2u);
    CHECK(test, code_both_reject());
    code_reset(2u, 3u, 4u);
    CHECK(test, code_both_reject());
    code_reset(2u, 3u, 2u);
    code_sample.head.total = 0u;
    CHECK(test, code_both_reject());
    code_reset(2u, 3u, 2u);
    code_sample.head.total = 5u;
    CHECK(test, code_both_reject());
    code_reset(1u, 1u, 1u);
    code_sample.text_bytes = PANEL_CODE_MOST + 1u;
    CHECK(test, code_both_reject());
    code_reset(0u, 2u, 0u);
    CHECK(test, !code_lines(&code_sample, &lines));
    code_reset(1u, 1u, 1u);
    code_sample.text_bytes = 0u;
    CHECK(test, !code_lines(&code_sample, &lines));
}

CTEST_SUITE("code",
            {"judge", t_code_judge},
            {"longest_patch", t_code_longest_patch},
            {"text_limits_and_foreign", t_code_text_limits_and_foreign},
            {"hidden_words", t_code_hidden_words},
            {"turn_page_and_keys", t_code_turn_page_and_keys},
            {"wide_keys", t_code_wide_keys},
            {"children_and_words", t_code_children_and_words},
            {"sentences_and_nav", t_code_sentences_and_nav},
            {"unknown_and_edges", t_code_unknown_and_edges},
            {"clock", t_code_clock},
            {"unsound", t_code_unsound})
