#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/layout/layouts_txt.h"
#include "lib/view/layout/tests/layout_kit.h"

typedef struct reason_word {
    const char *word;
    layout_rc reason;
    uint8_t reserved[4];
} reason_word;

static const reason_word reasons[] = {
    {"good", LAYOUT_OK, {0}},           {"bad long", LAYOUT_LONG, {0}},     {"bad word", LAYOUT_WORD, {0}},
    {"bad end", LAYOUT_END, {0}},       {"bad name", LAYOUT_NAME, {0}},     {"bad share", LAYOUT_SHARE, {0}},
    {"bad star", LAYOUT_STAR, {0}},     {"bad empty", LAYOUT_EMPTY, {0}},   {"bad twice", LAYOUT_TWICE, {0}},
    {"bad single", LAYOUT_SINGLE, {0}}, {"bad same", LAYOUT_SAME, {0}},     {"bad sum", LAYOUT_SUM, {0}},
    {"bad panels", LAYOUT_PANELS, {0}}, {"bad tabs", LAYOUT_TABS, {0}},     {"bad groups", LAYOUT_GROUPS, {0}},
    {"bad splits", LAYOUT_SPLITS, {0}}, {"bad depth", LAYOUT_DEPTH, {0}},   {"bad size", LAYOUT_SIZE, {0}},
    {"bad order", LAYOUT_ORDER, {0}},   {"bad again", LAYOUT_AGAIN, {0}},   {"bad inside", LAYOUT_INSIDE, {0}},
    {"bad no_centre", LAYOUT_NO_CENTRE, {0}}, {"bad columns", LAYOUT_COLUMNS, {0}}, {"bad phone", LAYOUT_PHONE, {0}}};

enum { REASONS = sizeof reasons / sizeof reasons[0], LINE_MAX_BYTES = 700 };

static const char *word_of(layout_rc reason) {
    uint32_t index = 0;
    while (index < REASONS && reasons[index].reason != reason) index++;
    return index == REASONS ? "no reason of a text" : reasons[index].word;
}

static uint32_t check_line(ctest_t *test, const char *line) {
    static layout tree;
    for (uint32_t index = 0; index < REASONS; index++) {
        size_t length = strlen(reasons[index].word);
        const char *text = line + length + 1;
        if (strncmp(line, reasons[index].word, length) != 0 || line[length] != ' ') continue;
        CHECK_EQ_STR(test, word_of(kit_read(&tree, text)), reasons[index].word);
        if (index == 0) CHECK_EQ_STR(test, layout_kit_write(&tree), text);
        if (index > 0) CHECK(test, kit_is_empty(&tree));
        return 1u << index;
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

static void t_the_tree_of_a_wide_text(ctest_t *test) {
    static layout tree;
    CHECK_EQ_I64(test, kit_read(&tree, "right(280:tabs(a));bottom(-220:row(500:tabs(b),500:tabs(c)));tiles(2:d,1:e);phone(e,a)"), LAYOUT_OK);
    CHECK_EQ_U64(test, tree.node_count, 5);
    CHECK_EQ_U64(test, tree.sides[LAYOUT_SIDE_LEFT].size, 0);
    CHECK_EQ_U64(test, tree.sides[LAYOUT_SIDE_RIGHT].size, 280);
    CHECK_EQ_U64(test, tree.sides[LAYOUT_SIDE_RIGHT].folded, 0);
    CHECK_EQ_U64(test, tree.sides[LAYOUT_SIDE_BOTTOM].size, 220);
    CHECK_EQ_U64(test, tree.sides[LAYOUT_SIDE_BOTTOM].folded, 1);
    CHECK_EQ_U64(test, tree.nodes[0].parent, 0);
    CHECK_EQ_U64(test, tree.nodes[1].parent, 1);
    CHECK_EQ_U64(test, tree.nodes[3].parent, 1);
    CHECK_EQ_U64(test, tree.nodes[4].parent, 4);
    CHECK_EQ_U64(test, tree.nodes[4].kind, LAYOUT_TILES);
    CHECK_EQ_U64(test, tree.nodes[4].share, LAYOUT_WHOLE);
    CHECK_EQ_U64(test, tree.panels[3].columns, 2);
    CHECK_EQ_U64(test, tree.panels[3].phone, 0);
    CHECK_EQ_U64(test, tree.panels[4].phone, 1);
    CHECK_EQ_U64(test, tree.panels[0].phone, 2);
}

static void t_a_folded_side_keeps_its_size(ctest_t *test) {
    static const char *const folded = "left(-333:tabs(a));tabs(b)";
    static layout tree;
    CHECK_EQ_I64(test, kit_read(&tree, folded), LAYOUT_OK);
    CHECK_EQ_U64(test, tree.sides[LAYOUT_SIDE_LEFT].size, 333);
    CHECK_EQ_U64(test, tree.sides[LAYOUT_SIDE_LEFT].folded, 1);
    CHECK_EQ_STR(test, layout_kit_write(&tree), folded);
}

static void t_sides_out_of_order_are_refused(ctest_t *test) {
    static layout tree;
    CHECK_EQ_I64(test, kit_read(&tree, "left(280:tabs(a));right(280:tabs(b));bottom(220:tabs(c));tabs(d)"), LAYOUT_OK);
    CHECK_EQ_I64(test, kit_read(&tree, "right(280:tabs(b));left(280:tabs(a));tabs(d)"), LAYOUT_ORDER);
    CHECK_EQ_I64(test, kit_read(&tree, "bottom(220:tabs(c));right(280:tabs(b));tabs(d)"), LAYOUT_ORDER);
    CHECK_EQ_I64(test, kit_read(&tree, "tabs(d);left(280:tabs(a))"), LAYOUT_ORDER);
    CHECK_EQ_I64(test, kit_read(&tree, "phone(d);tabs(d)"), LAYOUT_ORDER);
}

static void t_a_side_twice_is_refused(ctest_t *test) {
    static layout tree;
    CHECK_EQ_I64(test, kit_read(&tree, "left(280:tabs(a));left(280:tabs(b));tabs(d)"), LAYOUT_AGAIN);
    CHECK_EQ_I64(test, kit_read(&tree, "left(280:tabs(a));bottom(220:tabs(b));left(280:tabs(c));tabs(d)"), LAYOUT_AGAIN);
    CHECK_EQ_I64(test, kit_read(&tree, "left(280:tabs(a));tabs(d);left(280:tabs(b))"), LAYOUT_AGAIN);
    CHECK_EQ_I64(test, kit_read(&tree, "tabs(a,b);phone(a);phone(b)"), LAYOUT_AGAIN);
}

static void t_a_panel_stands_once_also_across_sides(ctest_t *test) {
    static layout tree;
    CHECK_EQ_I64(test, kit_read(&tree, "left(280:tabs(a));tabs(b,a)"), LAYOUT_TWICE);
    CHECK_EQ_I64(test, kit_read(&tree, "left(280:tabs(a));right(280:tabs(a));tabs(b)"), LAYOUT_TWICE);
    CHECK_EQ_I64(test, kit_read(&tree, "bottom(220:tabs(a));tiles(1:b,1:a)"), LAYOUT_TWICE);
}

static void t_phone_names_a_panel_of_the_layout(ctest_t *test) {
    static layout tree;
    CHECK_EQ_I64(test, kit_read(&tree, "left(280:tabs(a));tabs(b);phone(b,a)"), LAYOUT_OK);
    CHECK_EQ_I64(test, kit_read(&tree, "left(280:tabs(a));tabs(b);phone(b,c)"), LAYOUT_PHONE);
    CHECK_EQ_I64(test, kit_read(&tree, "left(280:tabs(a));tabs(b);phone(b,b)"), LAYOUT_TWICE);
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
    CHECK_EQ_STR(test, layout_kit_write(&tree), "not written");
}

CTEST_SUITE("layout_text",
            {"every_text_of_the_shared_file", t_every_text_of_the_shared_file},
            {"the_tree_of_a_text", t_the_tree_of_a_text},
            {"a_panel_stands_only_once", t_a_panel_stands_only_once},
            {"the_tree_of_a_wide_text", t_the_tree_of_a_wide_text},
            {"a_folded_side_keeps_its_size", t_a_folded_side_keeps_its_size},
            {"sides_out_of_order_are_refused", t_sides_out_of_order_are_refused},
            {"a_side_twice_is_refused", t_a_side_twice_is_refused},
            {"a_panel_stands_once_also_across_sides", t_a_panel_stands_once_also_across_sides},
            {"phone_names_a_panel_of_the_layout", t_phone_names_a_panel_of_the_layout},
            {"a_text_needs_room", t_a_text_needs_room})
