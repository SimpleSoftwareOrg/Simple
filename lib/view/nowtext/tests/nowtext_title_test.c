#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/view/nowtext/nowtext.h"
#include "lib/view/nowtext/tests/nowtext_kit.h"

enum { ROOM = 2048 };

static const char begin[] = "Landed:\n- #1 ";
static const char end[] = ", 0 min ago\n";
static const char goes_on[] = "\xE2\x80\xA6";
static const char wide[] = "\xF0\xA0\x80\x80";
static nowtext_question g_question;
static nowtext_answer g_answer;
static nowtext_row g_row;
static char g_title[ROOM];
static char g_wanted[ROOM];
static char g_shown[ROOM];

static const char *repeated(char *room, const char *before, const char *sign, uint32_t count) {
    core_buf_t into;
    if (!core_buf_init(&into, room, ROOM)) return "";
    core_buf_put_str(&into, core_str_from_cstr(before));
    for (uint32_t index = 0; index < count; index++) core_buf_put_str(&into, core_str_from_cstr(sign));
    return core_buf_cstr(&into);
}

static const char *with_end(char *room, const char *last) {
    core_buf_t into = {.data = room, .cap = ROOM, .len = strlen(room)};
    core_buf_put_str(&into, core_str_from_cstr(last));
    return core_buf_cstr(&into);
}

static const char *shown(const char *title) {
    core_str_t text;
    core_buf_t into;
    g_question = nowtext_kit_question();
    g_row = nowtext_kit_row(1, title, "", 0);
    g_question.landed = (nowtext_list){.rows = &g_row, .count = 1};
    text = core_str_from_cstr(nowtext_kit_behind(&g_question, &g_answer));
    if (!core_str_starts_with(text, core_str_from_cstr(begin)) || text.len < strlen(begin) + strlen(end)) return "another line";
    if (strcmp(text.ptr + text.len - strlen(end), end) != 0 || !core_buf_init(&into, g_shown, sizeof g_shown)) return "another end";
    core_buf_put(&into, text.ptr + strlen(begin), text.len - strlen(begin) - strlen(end));
    return core_buf_cstr(&into);
}

static void t_line_ends_become_one_blank(ctest_t *test) {
    CHECK_EQ_STR(test, shown("One\nTwo"), "One Two");
    CHECK_EQ_STR(test, shown(" \r\n One \t\n Two  "), "One Two");
    CHECK_EQ_STR(test, shown("a \xE2\x80\xAE b"), "a b");
    CHECK_EQ_STR(test, shown("One\xC2\x85Two"), "One Two");
    CHECK_EQ_STR(test, shown("One\xE2\x80\xA8Two"), "One Two");
    CHECK_EQ_STR(test, shown("One\xE2\x80\xA9Two"), "One Two");
    CHECK_EQ_STR(test, shown("\xE2\x80\xA8One \xC2\x85\n\xE2\x80\xA9 Two\xE2\x80\xA9"), "One Two");
}

static void t_hidden_signs_are_taken_out(ctest_t *test) {
    CHECK_EQ_STR(test, shown("a\xE2\x80\xAE" "b\xE2\x80\x8B" "c"), "abc");
    CHECK_EQ_STR(test, shown("a\x01" "b\x7F" "c"), "abc");
    CHECK_EQ_STR(test, shown("\xE2\x80\xAE\n"), "without a title");
}

static void t_an_emoji_keeps_its_look(ctest_t *test) {
    CHECK_EQ_STR(test, shown("\xE2\x9C\x94\xEF\xB8\x8F ok"), "\xE2\x9C\x94\xEF\xB8\x8F ok");
}

static void t_a_bad_byte_is_marked(ctest_t *test) {
    CHECK_EQ_STR(test, shown("a\xFF" "b\xC3"), "a\xEF\xBF\xBD" "b\xEF\xBF\xBD");
}

static void t_eighty_signs_are_shown(ctest_t *test) {
    const char *eighty = repeated(g_wanted, "", "x", 80);
    CHECK_EQ_STR(test, shown(repeated(g_title, "", "x", 80)), eighty);
    CHECK_EQ_STR(test, shown(with_end(g_title, "\n")), eighty);
    (void)repeated(g_wanted, "", "x", 79);
    (void)with_end(g_wanted, goes_on);
    CHECK_EQ_STR(test, shown(repeated(g_title, "", "x", 81)), g_wanted);
    (void)repeated(g_title, "", "x", 79);
    CHECK_EQ_STR(test, shown(with_end(g_title, " y")), g_wanted);
}

static void t_the_title_of_the_issue(ctest_t *test) {
    (void)repeated(g_wanted, "One ", wide, 75);
    (void)with_end(g_wanted, goes_on);
    CHECK_EQ_STR(test, shown(repeated(g_title, "One\n\xE2\x80\xAE", wide, 300)), g_wanted);
    CHECK_EQ_U64(test, strlen(g_shown), 307);
}

static void put_cut(core_buf_t *into, const char *before, uint32_t count) {
    core_buf_put_str(into, core_str_from_cstr(before));
    for (uint32_t index = 0; index < count; index++) core_buf_put_char(into, 'x');
    core_buf_put_str(into, core_str_from_cstr(goes_on));
}

static void t_the_other_names_are_shorter(ctest_t *test) {
    core_str_t name = core_str_from_cstr(repeated(g_title, "", "x", 60));
    core_buf_t wanted;
    g_question = nowtext_kit_question();
    g_row = nowtext_kit_row(1, "A", g_title, 0);
    g_row.kind = name;
    g_row.folders = &name;
    g_row.folder_count = 1;
    g_question.work = (nowtext_list){.rows = &g_row, .count = 1};
    CHECK(test, core_buf_init(&wanted, g_wanted, sizeof g_wanted));
    put_cut(&wanted, "At work:\n- #1 A (", 23);
    put_cut(&wanted, ", ", 15);
    put_cut(&wanted, ") in ", 47);
    core_buf_put_str(&wanted, core_str_from_cstr(", 0 min\n"));
    CHECK_EQ_STR(test, nowtext_kit_behind(&g_question, &g_answer), core_buf_cstr(&wanted));
}

CTEST_SUITE("nowtext_title", {"line_ends_become_one_blank", t_line_ends_become_one_blank},
            {"hidden_signs_are_taken_out", t_hidden_signs_are_taken_out}, {"an_emoji_keeps_its_look", t_an_emoji_keeps_its_look},
            {"a_bad_byte_is_marked", t_a_bad_byte_is_marked}, {"eighty_signs_are_shown", t_eighty_signs_are_shown},
            {"the_title_of_the_issue", t_the_title_of_the_issue}, {"the_other_names_are_shorter", t_the_other_names_are_shorter})
