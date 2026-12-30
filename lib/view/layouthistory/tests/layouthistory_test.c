#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/layouthistory/layouthistory.h"

enum { MANY_CHANGES = 20 };

static const char standard[] = "row(500:tabs(a,b),500:tabs(c))";

static const char bytes_640[] =
    "column(500:row(500:column(500:tiles(1:p00_xxxxxxxxxxxxxxxxxxxx,1:p01_xxxxxxxxxxxxxxx),500:tiles(1:p0"
    "2_xxxxxxxxxxxxxxxxxxxx,1:p03_xxxxxxxxxxxxxxxxxxxx)),500:column(500:tiles(1:p04_xxxxxxxxxxxxxxxxxxxx,"
    "1:p05_xxxxxxxxxxxxxxxxxxxx),500:tiles(1:p06_xxxxxxxxxxxxxxxxxxxx,1:p07_xxxxxxxxxxxxxxxxxxxx))),500:r"
    "ow(500:column(500:tiles(1:p08_xxxxxxxxxxxxxxxxxxxx,1:p09_xxxxxxxxxxxxxxxxxxxx),500:tiles(1:p10_xxxxx"
    "xxxxxxxxxxxxxxx,1:p11_xxxxxxxxxxxxxxxxxxxx)),500:column(500:tiles(1:p12_xxxxxxxxxxxxxxxxxxxx,1:p13_x"
    "xxxxxxxxxxxxxxxxxxx),500:tiles(1:p14_xxxxxxxxxxxxxxxxxxxx,1:p15_xxxxxxxxxxxxxxxxxxxx))));phone(p00_x"
    "xxxxxxxxxxxxxxxxxxx,p01_xxxxxxxxxxxxxxx)";

static layouthistory g_history;
static layouthistory_room g_room;

static layout_rc ask_from(uint32_t base, const char *change) {
    layouthistory_wish wish = {.change = core_str_from_cstr(change), .base = base};
    return layouthistory_change(&g_history, &wish, &g_room);
}

static layout_rc ask(const char *change) {
    return ask_from(g_history.revision, change);
}

static const char *present(void) {
    return layouthistory_text(&g_history).ptr;
}

static void begin(ctest_t *test) {
    memset(&g_history, 0xa5, sizeof g_history);
    CHECK_EQ_I64(test, layouthistory_begin(&g_history, core_str_from_cstr(standard), &g_room), LAYOUT_OK);
    CHECK_EQ_STR(test, present(), standard);
}

static void t_undo_gives_the_text_before_every_kind_of_change(ctest_t *test) {
    static const char *const changes[] = {"move a into c 0", "move b left c", "move b bottom .", "add d",   "add d right a",
                                          "add d into c 1",  "close a",       "share 1 300",     "standard",
                                          "add d side left", "tiles a",       "phone c 0"};
    static char before[LAYOUTHISTORY_TEXT_ROOM];
    begin(test);
    CHECK_EQ_I64(test, ask("share 1 700"), LAYOUT_OK);
    memcpy(before, present(), sizeof before);
    for (size_t index = 0; index < sizeof changes / sizeof changes[0]; index++) {
        CHECK_EQ_I64(test, ask(changes[index]), LAYOUT_OK);
        CHECK(test, strcmp(present(), before) != 0);
        CHECK_EQ_I64(test, ask("undo"), LAYOUT_OK);
        CHECK_EQ_STR(test, present(), before);
    }
}

static void t_standard_is_one_more_step(ctest_t *test) {
    begin(test);
    CHECK_EQ_I64(test, ask("close c"), LAYOUT_OK);
    CHECK_EQ_I64(test, ask("standard"), LAYOUT_OK);
    CHECK_EQ_STR(test, present(), standard);
    CHECK_EQ_I64(test, ask("undo"), LAYOUT_OK);
    CHECK_EQ_STR(test, present(), "tabs(a,b)");
    CHECK_EQ_I64(test, ask("undo"), LAYOUT_OK);
    CHECK_EQ_STR(test, present(), standard);
}

static void t_an_old_revision_is_refused(ctest_t *test) {
    static const char *const changes[] = {"close b", "undo", "standard"};
    static layouthistory before;
    begin(test);
    CHECK_EQ_U64(test, g_history.revision, 1);
    CHECK_EQ_I64(test, ask_from(1, "close a"), LAYOUT_OK);
    CHECK_EQ_U64(test, g_history.revision, 2);
    before = g_history;
    for (size_t index = 0; index < sizeof changes / sizeof changes[0]; index++) {
        CHECK_EQ_I64(test, ask_from(1, changes[index]), LAYOUT_OLD);
        CHECK_EQ_I64(test, ask_from(3, changes[index]), LAYOUT_OLD);
        CHECK_EQ_MEM(test, &g_history, sizeof g_history, &before, sizeof before);
    }
    CHECK_EQ_I64(test, ask_from(2, "undo"), LAYOUT_OK);
    CHECK_EQ_U64(test, g_history.revision, 3);
}

static void t_the_16th_step_back_is_refused(ctest_t *test) {
    static char texts[MANY_CHANGES + 1][LAYOUTHISTORY_TEXT_ROOM];
    uint32_t kept = MANY_CHANGES;
    begin(test);
    for (uint32_t change = 1; change <= MANY_CHANGES; change++) {
        char words[] = "share 1 5aa";
        words[strlen("share 1 5")] = (char)('0' + (int)(change / 10));
        words[strlen("share 1 5a")] = (char)('0' + (int)(change % 10));
        CHECK_EQ_I64(test, ask(words), LAYOUT_OK);
        memcpy(texts[change], present(), sizeof texts[change]);
    }
    CHECK_EQ_STR(test, texts[MANY_CHANGES], "row(520:tabs(a,b),480:tabs(c))");
    for (uint32_t step = 0; step < LAYOUTHISTORY_STEPS_MAX; step++) {
        CHECK_EQ_I64(test, ask("undo"), LAYOUT_OK);
        CHECK_EQ_STR(test, present(), texts[--kept]);
    }
    CHECK_EQ_I64(test, ask("undo"), LAYOUT_NO_STEP);
    CHECK_EQ_STR(test, present(), "row(505:tabs(a,b),495:tabs(c))");
}

static void t_a_refused_change_is_no_step(ctest_t *test) {
    static layouthistory before;
    begin(test);
    before = g_history;
    CHECK_EQ_I64(test, ask("close d"), LAYOUT_UNKNOWN);
    CHECK_EQ_I64(test, ask("redo"), LAYOUT_WORD);
    CHECK_EQ_I64(test, ask("undo"), LAYOUT_NO_STEP);
    CHECK_EQ_MEM(test, &g_history, sizeof g_history, &before, sizeof before);
}

static void t_a_standard_must_be_a_layout(ctest_t *test) {
    CHECK_EQ_I64(test, layouthistory_begin(&g_history, core_str_from_cstr("tabs()"), &g_room), LAYOUT_EMPTY);
    CHECK_EQ_U64(test, layouthistory_text(&g_history).len, 0);
    CHECK_EQ_I64(test, ask_from(0, "add a"), LAYOUT_WORD);
}

static void t_a_text_of_640_bytes_has_room(ctest_t *test) {
    memset(&g_history, 0xa5, sizeof g_history);
    CHECK_EQ_I64(test, layouthistory_begin(&g_history, core_str_from_cstr(bytes_640), &g_room), LAYOUT_OK);
    CHECK_EQ_U64(test, layouthistory_text(&g_history).len, LAYOUT_TEXT_MAX);
    CHECK_EQ_I64(test, ask("standard"), LAYOUT_OK);
    CHECK_EQ_STR(test, present(), bytes_640);
    CHECK_EQ_I64(test, ask("undo"), LAYOUT_OK);
    CHECK_EQ_STR(test, present(), bytes_640);
}

static void t_opening_a_tab_is_no_undo_step(ctest_t *test) {
    begin(test);
    CHECK_EQ_I64(test, ask("open b"), LAYOUT_OK);
    CHECK_EQ_STR(test, present(), "row(500:tabs(a,b*),500:tabs(c))");
    CHECK_EQ_U64(test, g_history.revision, 2);
    CHECK_EQ_I64(test, ask("undo"), LAYOUT_NO_STEP);
    CHECK_EQ_I64(test, ask_from(1, "open a"), LAYOUT_OLD);
    CHECK_EQ_I64(test, ask("open d"), LAYOUT_UNKNOWN);
    CHECK_EQ_U64(test, g_history.revision, 2);
}

static void t_undo_keeps_the_choice_where_the_tab_still_stands(ctest_t *test) {
    begin(test);
    CHECK_EQ_I64(test, ask("add d into c 1"), LAYOUT_OK);
    CHECK_EQ_I64(test, ask("share 1 300"), LAYOUT_OK);
    CHECK_EQ_I64(test, ask("open b"), LAYOUT_OK);
    CHECK_EQ_I64(test, ask("open c"), LAYOUT_OK);
    CHECK_EQ_STR(test, present(), "row(300:tabs(a,b*),700:tabs(c,d))");
    CHECK_EQ_I64(test, ask("undo"), LAYOUT_OK);
    CHECK_EQ_STR(test, present(), "row(500:tabs(a,b*),500:tabs(c,d))");
    CHECK_EQ_I64(test, ask("open d"), LAYOUT_OK);
    CHECK_EQ_I64(test, ask("undo"), LAYOUT_OK);
    CHECK_EQ_STR(test, present(), "row(500:tabs(a,b*),500:tabs(c))");
    CHECK_EQ_I64(test, ask("standard"), LAYOUT_OK);
    CHECK_EQ_STR(test, present(), standard);
}

static void t_a_change_and_its_undo_leave_only_the_revision(ctest_t *test) {
    static const char *const changes[] = {"close c", "standard"};
    static layouthistory before;
    begin(test);
    CHECK_EQ_I64(test, ask("add d"), LAYOUT_OK);
    before = g_history;
    for (size_t index = 0; index < sizeof changes / sizeof changes[0]; index++) {
        CHECK_EQ_I64(test, ask(changes[index]), LAYOUT_OK);
        CHECK_EQ_I64(test, ask("undo"), LAYOUT_OK);
        CHECK_EQ_U64(test, g_history.revision, before.revision + 2);
        before.revision = g_history.revision;
        CHECK_EQ_MEM(test, &g_history, sizeof g_history, &before, sizeof before);
    }
}

static void t_a_whole_layout_is_one_step(ctest_t *test) {
    static const layout empty;
    static layouthistory before;
    static layout tree;
    begin(test);
    CHECK_EQ_I64(test, layout_read(&tree, core_str_from_cstr("tabs(a)")), LAYOUT_OK);
    CHECK_EQ_I64(test, layouthistory_put(&g_history, &tree, 1, &g_room), LAYOUT_OK);
    CHECK_EQ_STR(test, present(), "tabs(a)");
    CHECK_EQ_U64(test, g_history.revision, 2);
    before = g_history;
    CHECK_EQ_I64(test, layouthistory_put(&g_history, &tree, 1, &g_room), LAYOUT_OLD);
    CHECK_EQ_I64(test, layouthistory_put(&g_history, &empty, 2, &g_room), LAYOUT_LONG);
    CHECK_EQ_MEM(test, &g_history, sizeof g_history, &before, sizeof before);
    CHECK_EQ_I64(test, ask("undo"), LAYOUT_OK);
    CHECK_EQ_STR(test, present(), standard);
    CHECK_EQ_I64(test, ask("undo"), LAYOUT_NO_STEP);
}

CTEST_SUITE("layouthistory",
            {"undo_gives_the_text_before_every_kind_of_change", t_undo_gives_the_text_before_every_kind_of_change},
            {"standard_is_one_more_step", t_standard_is_one_more_step},
            {"an_old_revision_is_refused", t_an_old_revision_is_refused},
            {"the_16th_step_back_is_refused", t_the_16th_step_back_is_refused},
            {"a_refused_change_is_no_step", t_a_refused_change_is_no_step},
            {"a_standard_must_be_a_layout", t_a_standard_must_be_a_layout},
            {"a_text_of_640_bytes_has_room", t_a_text_of_640_bytes_has_room},
            {"opening_a_tab_is_no_undo_step", t_opening_a_tab_is_no_undo_step},
            {"undo_keeps_the_choice_where_the_tab_still_stands", t_undo_keeps_the_choice_where_the_tab_still_stands},
            {"a_change_and_its_undo_leave_only_the_revision", t_a_change_and_its_undo_leave_only_the_revision},
            {"a_whole_layout_is_one_step", t_a_whole_layout_is_one_step})
