#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/layout/layouts_txt.h"
#include "lib/view/layout/tests/layout_kit.h"

static const char *const reasons[] = {
    [LAYOUT_OK] = "good",         [LAYOUT_LONG] = "bad long",     [LAYOUT_WORD] = "bad word",     [LAYOUT_END] = "bad end",
    [LAYOUT_NAME] = "bad name",   [LAYOUT_SHARE] = "bad share",   [LAYOUT_STAR] = "bad star",     [LAYOUT_EMPTY] = "bad empty",
    [LAYOUT_TWICE] = "bad twice", [LAYOUT_SINGLE] = "bad single", [LAYOUT_SAME] = "bad same",     [LAYOUT_SUM] = "bad sum",
    [LAYOUT_PANELS] = "bad panels", [LAYOUT_TABS] = "bad tabs",   [LAYOUT_GROUPS] = "bad groups", [LAYOUT_SPLITS] = "bad splits",
    [LAYOUT_DEPTH] = "bad depth"};

enum { REASONS = sizeof reasons / sizeof reasons[0], LINE_MAX_BYTES = 600 };

static uint32_t check_line(ctest_t *test, const char *line) {
    static layout tree;
    for (uint32_t reason = 0; reason < REASONS; reason++) {
        size_t length = strlen(reasons[reason]);
        if (strncmp(line, reasons[reason], length) != 0 || line[length] != ' ') continue;
        CHECK_EQ_STR(test, reasons[kit_read(&tree, line + length + 1)], reasons[reason]);
        if (reason == LAYOUT_OK) CHECK_EQ_STR(test, kit_write(&tree), line + length + 1);
        if (reason != LAYOUT_OK) CHECK(test, kit_is_empty(&tree));
        return 1u << reason;
    }
    CHECK_EQ_STR(test, line, "a line begins with good or bad and a reason");
    return 0;
}

static void t_every_text_of_the_shared_file(ctest_t *test) {
    core_str_t rest = core_str_from_cstr((const char *)layouts_txt);
    core_str_t line;
    uint32_t seen = 0;
    while (core_str_split_once(rest, core_str_from_cstr("\n"), &line, &rest)) {
        static char text[LINE_MAX_BYTES];
        memset(text, 0, sizeof text);
        CHECK(test, line.len < sizeof text);
        if (line.len < sizeof text) memcpy(text, line.ptr, line.len);
        seen |= check_line(test, text);
    }
    CHECK_EQ_U64(test, line.len, 0);
    CHECK_EQ_U64(test, seen, (1u << REASONS) - 1u);
}

static void t_the_tree_of_a_text(ctest_t *test) {
    static layout tree;
    CHECK_EQ_I64(test, kit_read(&tree, "row(600:tabs(runs,alarms*),400:column(300:tabs(machines),700:tabs(cost)))"), LAYOUT_OK);
    CHECK_EQ_U64(test, tree.node_count, 5);
    CHECK_EQ_U64(test, tree.panel_count, 4);
    CHECK_EQ_U64(test, tree.nodes[0].kind, LAYOUT_ROW);
    CHECK_EQ_U64(test, tree.nodes[0].share, LAYOUT_WHOLE);
    CHECK_EQ_U64(test, tree.nodes[1].open, 1);
    CHECK_EQ_U64(test, tree.nodes[2].kind, LAYOUT_COLUMN);
    CHECK_EQ_U64(test, tree.nodes[2].share, 400);
    CHECK_EQ_U64(test, tree.nodes[4].parent, 2);
    CHECK_EQ_U64(test, tree.nodes[4].share, 700);
    CHECK_EQ_STR(test, tree.panels[3].name, "cost");
    CHECK_EQ_U64(test, tree.panels[3].group, 4);
}

static void t_a_panel_stands_only_once(ctest_t *test) {
    static layout tree;
    CHECK_EQ_I64(test, kit_read(&tree, "row(500:tabs(runs),500:tabs(cost,runs))"), LAYOUT_TWICE);
    CHECK_EQ_I64(test, kit_read(&tree, "tabs(runs,runs)"), LAYOUT_TWICE);
    CHECK_EQ_I64(test, kit_read(&tree, "tabs(runs,run,runs2)"), LAYOUT_OK);
}

static void t_a_text_needs_room(ctest_t *test) {
    static const char *const whole = "tabs(runs,alarms*)";
    static layout tree;
    char bytes[64];
    core_buf_t text;
    CHECK_EQ_I64(test, kit_read(&tree, whole), LAYOUT_OK);
    CHECK(test, core_buf_init(&text, bytes, strlen(whole)) && !layout_write(&tree, &text));
    CHECK(test, core_buf_init(&text, bytes, strlen(whole) + 1) && layout_write(&tree, &text));
    CHECK_EQ_I64(test, kit_read(&tree, ""), LAYOUT_WORD);
    CHECK_EQ_STR(test, kit_write(&tree), "not written");
}

CTEST_SUITE("layout_text",
            {"every_text_of_the_shared_file", t_every_text_of_the_shared_file},
            {"the_tree_of_a_text", t_the_tree_of_a_text},
            {"a_panel_stands_only_once", t_a_panel_stands_only_once},
            {"a_text_needs_room", t_a_text_needs_room})
