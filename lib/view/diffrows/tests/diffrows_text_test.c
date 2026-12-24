#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/view/diffrows/diffrows.h"
#include "lib/view/diffrows/tests/diffrows_kit.h"

enum { ROOM = 1024, SIGNS = 14, LONG_NAME = 230 };

typedef struct text_case {
    const char *text;
    const char *shown;
} text_case;

static const text_case texts[SIGNS] = {
    {"a\tb", "a\tb"},
    {"\xD1\x8E \xE2\x82\xAC \xF0\x9F\x98\x80", "\xD1\x8E \xE2\x82\xAC \xF0\x9F\x98\x80"},
    {"a\xFF\xFE" "b", "a" "\xEF\xBF\xBD" "\xEF\xBF\xBD" "b"},
    {"\xD1", "\xEF\xBF\xBD"},
    {"\xE2\x82" "x", "\xEF\xBF\xBD" "\xEF\xBF\xBD" "x"},
    {"\xC0\xAF", "\xEF\xBF\xBD" "\xEF\xBF\xBD"},
    {"\xED\xA0\x80", "\xEF\xBF\xBD" "\xEF\xBF\xBD" "\xEF\xBF\xBD"},
    {"a\x1B[31m", "a" "\xEF\xBF\xBD" "[31m"},
    {"a\r", "a" "\xEF\xBF\xBD"},
    {"a\x7F", "a" "\xEF\xBF\xBD"},
    {"a\xE2\x80\xAE" "b", "a" "\xEF\xBF\xBD" "b"},
    {"a\xE2\x80\x8B" "b", "a" "\xEF\xBF\xBD" "b"},
    {"\xE2\x9D\xA4\xEF\xB8\x8F", "\xE2\x9D\xA4\xEF\xB8\x8F"},
    {"a\xEF\xB8\x8F", "a" "\xEF\xBF\xBD"},
};

static const char goes_on[] = "\xE2\x80\xA6";
static diffrows g_rows;
static char g_patch[ROOM];

static const diffrows_line *shown(core_str_t text) {
    core_buf_t patch;
    if (!core_buf_init(&patch, g_patch, sizeof g_patch)) return diffrows_kit_line(&g_rows, UINT32_MAX);
    core_buf_put_str(&patch, core_str_from_cstr("diff --git a/one b/one\n@@ -0,0 +1 @@\n+"));
    core_buf_put_str(&patch, text);
    core_buf_put_str(&patch, core_str_from_cstr("\n"));
    if (diffrows_index(&g_rows, core_buf_str(&patch)).answer != DIFFROWS_READ) return diffrows_kit_line(&g_rows, UINT32_MAX);
    return diffrows_kit_line(&g_rows, 1);
}

static void t_what_is_no_text_becomes_a_sign(ctest_t *test) {
    for (size_t index = 0; index < SIGNS; index++) {
        const diffrows_line *line = shown(core_str_from_cstr(texts[index].text));
        CHECK_EQ_STR(test, line->text, texts[index].shown);
        CHECK_EQ_U64(test, line->length, strlen(texts[index].shown));
        CHECK(test, !line->cut);
    }
    CHECK_EQ_STR(test, shown((core_str_t){.ptr = "a\0b", .len = 3})->text, "a\xEF\xBF\xBD" "b");
}

static const diffrows_line *long_line(uint32_t letters, const char *end) {
    static char text[ROOM];
    memset(text, 'x', letters);
    memcpy(text + letters, end, strlen(end));
    return shown((core_str_t){.ptr = text, .len = letters + strlen(end)});
}

static void check_line(ctest_t *test, const diffrows_line *line, uint32_t kept, const char *shown_end) {
    bool cut = strcmp(shown_end, goes_on) == 0;
    CHECK_EQ_U64(test, line->length, kept + (cut ? strlen(goes_on) : 0));
    CHECK_EQ_U64(test, line->cut, cut);
    CHECK_EQ_STR(test, line->text + line->length - strlen(shown_end), shown_end);
}

static void t_a_long_line_is_cut_at_the_border_of_a_letter(ctest_t *test) {
    check_line(test, long_line(DIFFROWS_TEXT_BYTES, ""), DIFFROWS_TEXT_BYTES, "x");
    check_line(test, long_line(DIFFROWS_TEXT_BYTES, "x"), DIFFROWS_TEXT_BYTES, goes_on);
    check_line(test, long_line(DIFFROWS_TEXT_BYTES - 2, "\xD1\x8E"), DIFFROWS_TEXT_BYTES, "\xD1\x8E");
    check_line(test, long_line(DIFFROWS_TEXT_BYTES - 1, "\xD1\x8E"), DIFFROWS_TEXT_BYTES - 1, goes_on);
    check_line(test, long_line(DIFFROWS_TEXT_BYTES - 3, "\xF0\x9F\x98\x80"), DIFFROWS_TEXT_BYTES - 3, goes_on);
    check_line(test, long_line(DIFFROWS_TEXT_BYTES - 2, "\xFF"), DIFFROWS_TEXT_BYTES - 2, goes_on);
    check_line(test, long_line(2 * DIFFROWS_TEXT_BYTES, ""), DIFFROWS_TEXT_BYTES, goes_on);
}

static void put_long_name(core_buf_t *patch, const char *word) {
    core_buf_put_str(patch, core_str_from_cstr(word));
    for (uint32_t letter = 0; letter < LONG_NAME; letter++) core_buf_put_str(patch, core_str_from_cstr("n"));
    core_buf_put_str(patch, core_str_from_cstr("\n"));
}

static void t_a_long_heading_begins_with_what_happened(ctest_t *test) {
    core_buf_t patch;
    const diffrows_line *line;
    CHECK(test, core_buf_init(&patch, g_patch, sizeof g_patch));
    core_buf_put_str(&patch, core_str_from_cstr("diff --git a/one b/two\nold mode 100644\nnew mode 100755\n"));
    put_long_name(&patch, "rename from ");
    put_long_name(&patch, "rename to ");
    CHECK_EQ_U64(test, diffrows_index(&g_rows, core_buf_str(&patch)).answer, DIFFROWS_READ);
    line = diffrows_kit_line(&g_rows, 0);
    CHECK(test, line->cut);
    CHECK_EQ_U64(test, line->length, DIFFROWS_TEXT_BYTES + strlen(goes_on));
    CHECK_EQ_MEM(test, line->text, 34, "renamed, mode 100644 to 100755: nn", 34);
}

CTEST_SUITE("diffrows_text", {"what_is_no_text_becomes_a_sign", t_what_is_no_text_becomes_a_sign},
            {"a_long_line_is_cut_at_the_border_of_a_letter", t_a_long_line_is_cut_at_the_border_of_a_letter},
            {"a_long_heading_begins_with_what_happened", t_a_long_heading_begins_with_what_happened})
