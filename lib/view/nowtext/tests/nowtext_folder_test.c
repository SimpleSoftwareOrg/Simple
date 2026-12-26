#include <stdbool.h>
#include <stdint.h>

#include "ctest/ctest.h"
#include "lib/base/core/str.h"
#include "lib/view/nowtext/nowtext.h"
#include "lib/view/nowtext/tests/nowtext_kit.h"

enum { AGENTS = 5, SEVERAL = 4 };

static const core_str_t inside[] = {{"lib/a/b", 7}};
static const core_str_t around[] = {{"lib", 3}};
static const core_str_t beside[] = {{"lib/ab", 6}};
static const core_str_t several[SEVERAL] = {{"apps/x", 6}, {"tools/y", 7}, {"lib/a", 5}, {"docs", 4}};
static nowtext_question g_question;
static nowtext_answer g_answer;
static nowtext_row g_agents[AGENTS];
static nowtext_row g_trouble;
static nowtext_row g_landed[3];
static nowtext_row g_waiting[2];

static bool meets(const char *asked, const char *folder) {
    return nowtext_meets(core_str_from_cstr(asked), core_str_from_cstr(folder));
}

static void set_agent(uint32_t place, const char *title, const core_str_t *folders, uint32_t count) {
    g_agents[place] = nowtext_kit_row(place + 1u, title, "demo", place + 1u);
    g_agents[place].folders = folders;
    g_agents[place].folder_count = count;
}

static void ask_all(void) {
    g_question = nowtext_kit_question();
    set_agent(0, "Inside", inside, 1);
    set_agent(1, "Around", around, 1);
    set_agent(2, "Beside", beside, 1);
    set_agent(3, "Several", several, SEVERAL);
    set_agent(4, "None", NULL, 0);
    g_trouble = nowtext_kit_row(0, "The disk is full", "", 12);
    g_landed[0] = nowtext_kit_row(44, "Shorter names", "demo", 5);
    g_waiting[0] = nowtext_kit_row(21, "Approve the price", "demo", 40);
    g_waiting[0].waits_for = NOWTEXT_PERSON;
    g_waiting[1] = nowtext_kit_row(30, "Build the page", "demo", 3);
    g_question.trouble = (nowtext_list){.rows = &g_trouble, .count = 1};
    g_question.work = (nowtext_list){.rows = g_agents, .count = AGENTS};
    g_question.landed = (nowtext_list){.rows = g_landed, .count = 1};
    g_question.waiting = (nowtext_list){.rows = g_waiting, .count = 2};
}

static void t_a_folder_beside_with_the_same_beginning_is_not_a_hit(ctest_t *test) {
    CHECK(test, !meets("lib/a", "lib/ab"));
    CHECK(test, !meets("lib/ab", "lib/a"));
}

static void t_folders_that_hold_each_other_meet(ctest_t *test) {
    CHECK(test, meets("lib/a", "lib/a"));
    CHECK(test, meets("lib", "lib/a/b"));
    CHECK(test, meets("lib/a/b", "lib"));
    CHECK(test, meets("lib/a/", "lib/a"));
    CHECK(test, meets("lib/a", "lib/a//"));
    CHECK(test, meets("lib/a/", "lib/a/b"));
    CHECK(test, meets("lib/a/b", "lib/a//"));
}

static void t_folders_that_do_not_meet(ctest_t *test) {
    CHECK(test, !meets("lib/a", "lib/b"));
    CHECK(test, !meets("a", "A"));
    CHECK(test, !meets("", "lib"));
    CHECK(test, !meets("lib", ""));
    CHECK(test, !meets("/", "lib"));
    CHECK(test, !meets("", "/lib"));
}

static void t_a_folder_shows_who_works_around_it(ctest_t *test) {
    ask_all();
    g_question.folder = core_str_from_cstr("lib/a");
    CHECK_EQ_STR(test, nowtext_kit_behind(&g_question, &g_answer),
                 "Only folder lib/a.\n"
                 "Trouble:\n- The disk is full, for 12 min\n"
                 "At work:\n- #1 Inside (demo) in lib/a/b, 1 min\n- #2 Around (demo) in lib, 2 min\n"
                 "- #4 Several (demo) in lib/a and 3 more, 4 min\n");
    for (uint32_t section = 0; section < NOWTEXT_SECTIONS; section++) CHECK_EQ_U64(test, g_answer.left_out[section], 0);
}

static void t_nobody_in_the_folder(ctest_t *test) {
    ask_all();
    g_question.trouble.count = 0;
    g_question.folder = core_str_from_cstr("web");
    g_question.project = core_str_from_cstr("demo");
    CHECK_EQ_STR(test, nowtext_kit_behind(&g_question, &g_answer), "Only project demo, folder web.\nNobody works in this folder.\n");
}

static void t_a_project_shows_its_own_rows(ctest_t *test) {
    g_question = nowtext_kit_question();
    g_landed[0] = nowtext_kit_row(1, "A", "demo", 0);
    g_landed[1] = nowtext_kit_row(2, "B", "demo2", 0);
    g_landed[2] = nowtext_kit_row(3, "C", "", 0);
    g_question.landed = (nowtext_list){.rows = g_landed, .count = 3};
    g_question.project = core_str_from_cstr("demo");
    CHECK_EQ_STR(test, nowtext_kit_behind(&g_question, &g_answer), "Only project demo.\nLanded:\n- #1 A (demo), 0 min ago\n");
}

static void t_trouble_without_a_project_concerns_everybody(ctest_t *test) {
    ask_all();
    g_question.project = core_str_from_cstr("other");
    CHECK_EQ_STR(test, nowtext_kit_behind(&g_question, &g_answer), "Only project other.\nTrouble:\n- The disk is full, for 12 min\n");
    g_trouble.project = core_str_from_cstr("demo");
    CHECK_EQ_STR(test, nowtext_kit_behind(&g_question, &g_answer), "Only project other.\nNothing is going on.\n");
}

static void t_a_filter_that_shows_as_nothing_is_still_named(ctest_t *test) {
    ask_all();
    g_question.trouble.count = 0;
    g_question.project = core_str_from_cstr(" ");
    CHECK_EQ_STR(test, nowtext_kit_behind(&g_question, &g_answer), "Only project without a readable name.\nNothing is going on.\n");
    g_question.project = core_str_from_cstr("demo");
    g_question.folder = core_str_from_cstr("\xE2\x80\xAE");
    CHECK_EQ_STR(test, nowtext_kit_behind(&g_question, &g_answer),
                 "Only project demo, folder without a readable name.\nNobody works in this folder.\n");
}

CTEST_SUITE("nowtext_folder", {"a_folder_beside_with_the_same_beginning_is_not_a_hit", t_a_folder_beside_with_the_same_beginning_is_not_a_hit},
            {"folders_that_hold_each_other_meet", t_folders_that_hold_each_other_meet},
            {"folders_that_do_not_meet", t_folders_that_do_not_meet},
            {"a_folder_shows_who_works_around_it", t_a_folder_shows_who_works_around_it}, {"nobody_in_the_folder", t_nobody_in_the_folder},
            {"a_project_shows_its_own_rows", t_a_project_shows_its_own_rows},
            {"trouble_without_a_project_concerns_everybody", t_trouble_without_a_project_concerns_everybody},
            {"a_filter_that_shows_as_nothing_is_still_named", t_a_filter_that_shows_as_nothing_is_still_named})
