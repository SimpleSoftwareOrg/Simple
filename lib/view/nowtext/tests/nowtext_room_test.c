#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/view/nowtext/nowtext.h"
#include "lib/view/nowtext/tests/nowtext_kit.h"

enum { MANY = 200, FOLDERS = 3, WIDE_FOLDERS = 9, WIDE_SIGNS = 90, WIDE_ROOM = 400 };

typedef struct room_case {
    uint64_t bytes;
    uint32_t shown[NOWTEXT_SECTIONS];
    uint32_t left_out[NOWTEXT_SECTIONS];
} room_case;

static const core_str_t folders[FOLDERS] = {{"lib/a", 5}, {"lib/b/c", 7}, {"apps/one", 8}};
static nowtext_question g_question;
static nowtext_answer g_answer;
static nowtext_row g_like;
static nowtext_row g_trouble[MANY];
static nowtext_row g_work[MANY];
static nowtext_row g_landed[MANY];
static nowtext_row g_waiting[2 * MANY];
static core_str_t g_wide_folders[WIDE_FOLDERS];
static char g_wide[WIDE_ROOM];

static void fill_all(void) {
    g_question = nowtext_kit_question();
    g_like = nowtext_kit_row(0, "The disk is full", "", 0);
    nowtext_kit_fill(g_trouble, MANY, &g_like);
    g_like = nowtext_kit_row(0, "Read the notes", "demo", 0);
    g_like.kind = core_str_from_cstr("writer");
    g_like.folders = folders;
    g_like.folder_count = FOLDERS;
    g_like.sign_ms = g_question.now_ms - 720000u;
    nowtext_kit_fill(g_work, MANY, &g_like);
    g_like = nowtext_kit_row(0, "Shorter names", "demo", 0);
    nowtext_kit_fill(g_landed, MANY, &g_like);
    g_like = nowtext_kit_row(0, "Approve the price", "demo", 0);
    g_like.waits_for = NOWTEXT_PERSON;
    g_like.for_asker = true;
    nowtext_kit_fill(g_waiting, MANY, &g_like);
    g_like = nowtext_kit_row(0, "Build the page", "demo", 0);
    g_like.waits_for = NOWTEXT_MACHINE;
    nowtext_kit_fill(&g_waiting[MANY], MANY, &g_like);
}

static core_str_t check_room(ctest_t *test, const room_case *wanted) {
    core_str_t text = nowtext_kit_text(&g_question, &g_answer);
    CHECK_EQ_U64(test, text.len, wanted->bytes);
    CHECK(test, text.len <= 4000u);
    CHECK(test, nowtext_kit_is_clean(text));
    for (uint32_t section = 0; section < NOWTEXT_SECTIONS; section++) {
        CHECK_EQ_U64(test, g_answer.shown[section], wanted->shown[section]);
        CHECK_EQ_U64(test, g_answer.left_out[section], wanted->left_out[section]);
    }
    return text;
}

static void ask_everything(void) {
    g_question.trouble = (nowtext_list){.rows = g_trouble, .count = MANY};
    g_question.work = (nowtext_list){.rows = g_work, .count = MANY};
    g_question.landed = (nowtext_list){.rows = g_landed, .count = MANY};
    g_question.waiting = (nowtext_list){.rows = g_waiting, .count = 2 * MANY};
}

static void t_every_section_keeps_its_share(ctest_t *test) {
    static const room_case wanted = {3924, {42, 10, 13, 13, 9}, {158, 190, 187, 187, 191}};
    fill_all();
    ask_everything();
    (void)check_room(test, &wanted);
}

static void t_trouble_is_never_pushed_out_by_landed_changes(ctest_t *test) {
    static const room_case few = {3915, {10, 0, 0, 91, 0}, {0, 0, 0, 109, 0}};
    static const room_case many = {3899, {108, 0, 0, 12, 0}, {92, 0, 0, 188, 0}};
    fill_all();
    g_question.trouble = (nowtext_list){.rows = g_trouble, .count = 10};
    g_question.landed = (nowtext_list){.rows = g_landed, .count = MANY};
    (void)check_room(test, &few);
    g_question.trouble.count = MANY;
    (void)check_room(test, &many);
}

static void t_one_section_may_take_all(ctest_t *test) {
    static const room_case wanted = {3902, {123, 0, 0, 0, 0}, {77, 0, 0, 0, 0}};
    static const char last[] = "min\n- 77 more left out\n";
    core_str_t text;
    fill_all();
    g_question.trouble = (nowtext_list){.rows = g_trouble, .count = MANY};
    text = check_room(test, &wanted);
    CHECK(test, text.len > strlen(last));
    CHECK_EQ_STR(test, text.ptr + text.len - strlen(last), last);
}

static void t_the_asker_is_kept_before_newer_rows(ctest_t *test) {
    static const room_case wanted = {3907, {0, 98, 0, 0, 0}, {0, 103, 0, 0, 0}};
    static const char first[] = "Waits for a person:\n- #999 Approve the price (demo), for you, 29968994 min\n- #1 ";
    fill_all();
    for (uint32_t index = 0; index < MANY; index++) g_waiting[index].for_asker = false;
    g_waiting[MANY] = g_waiting[0];
    g_waiting[MANY].for_asker = true;
    g_waiting[MANY].number = 999;
    g_waiting[MANY].since_ms = 0;
    g_question.waiting = (nowtext_list){.rows = g_waiting, .count = MANY + 1};
    (void)check_room(test, &wanted);
    CHECK(test, core_str_starts_with(core_str_from_cstr(nowtext_kit_behind(&g_question, &g_answer)), core_str_from_cstr(first)));
}

static void t_the_line_about_times_after_now_has_its_room(ctest_t *test) {
    static const char last[] = " more left out\nTimes after now, shown as 0 min: 200.\n";
    core_str_t text;
    fill_all();
    for (uint32_t index = 0; index < MANY; index++) g_trouble[index].since_ms = g_question.now_ms + 1u;
    g_question.trouble = (nowtext_list){.rows = g_trouble, .count = MANY};
    text = nowtext_kit_text(&g_question, &g_answer);
    CHECK(test, text.len > strlen(last) && text.len <= 4000u);
    CHECK_EQ_STR(test, text.ptr + text.len - strlen(last), last);
    CHECK_EQ_U64(test, g_answer.after_now, MANY);
}

static core_str_t wide_name(void) {
    core_buf_t into;
    if (!core_buf_init(&into, g_wide, sizeof g_wide)) return (core_str_t){NULL, 0};
    for (uint32_t index = 0; index < WIDE_SIGNS; index++) core_buf_put_str(&into, core_str_from_cstr("\xF0\xA0\x80\x80"));
    return core_buf_str(&into);
}

static void widen(nowtext_row *rows, uint32_t count, core_str_t name) {
    for (uint32_t index = 0; index < count; index++) {
        rows[index].title = name;
        rows[index].project = name;
        rows[index].kind = name;
        rows[index].folders = g_wide_folders;
        rows[index].folder_count = WIDE_FOLDERS;
        rows[index].number = UINT64_MAX;
        rows[index].since_ms = 0;
        rows[index].sign_ms = 0;
        if (rows[index].waits_for == NOWTEXT_MACHINE) rows[index].waits_for = NOWTEXT_ITEM;
    }
}

static void t_the_largest_rows_fit(ctest_t *test) {
    static const room_case wanted = {3579, {2, 1, 1, 1, 1}, {198, 199, 199, 199, 199}};
    core_str_t name = wide_name();
    fill_all();
    for (uint32_t index = 0; index < WIDE_FOLDERS; index++) g_wide_folders[index] = name;
    widen(g_trouble, MANY, name);
    widen(g_work, MANY, name);
    widen(g_landed, MANY, name);
    widen(g_waiting, 2 * MANY, name);
    ask_everything();
    g_question.now_ms = 7258118399999u;
    g_question.last_event = UINT64_MAX;
    g_question.project = name;
    (void)check_room(test, &wanted);
}

CTEST_SUITE("nowtext_room", {"every_section_keeps_its_share", t_every_section_keeps_its_share},
            {"trouble_is_never_pushed_out_by_landed_changes", t_trouble_is_never_pushed_out_by_landed_changes},
            {"one_section_may_take_all", t_one_section_may_take_all},
            {"the_line_about_times_after_now_has_its_room", t_the_line_about_times_after_now_has_its_room},
            {"the_asker_is_kept_before_newer_rows", t_the_asker_is_kept_before_newer_rows}, {"the_largest_rows_fit", t_the_largest_rows_fit})
