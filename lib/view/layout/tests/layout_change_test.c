#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/layout/tests/layout_kit.h"

typedef struct example {
    const char *before;
    const char *change;
    const char *after;
} example;

typedef struct refusal {
    const char *before;
    const char *change;
    layout_rc reason;
    uint8_t reserved[4];
} refusal;

static const example moves[] = {
    {"row(500:tabs(runs,alarms),500:tabs(cost))", "move cost into runs 0", "tabs(cost,runs,alarms)"},
    {"row(500:tabs(runs,alarms),500:tabs(cost))", "move alarms into cost 1", "row(500:tabs(runs),500:tabs(cost,alarms*))"},
    {"tabs(a,b,c)", "move a into b 2", "tabs(b,c,a*)"},
    {"tabs(a,b,c*)", "move c into c 1", "tabs(a,c*,b)"},
    {"tabs(a)", "move a into a 0", "tabs(a)"},
    {"tabs(a,b,c*)", "move a left b", "row(500:tabs(a),500:tabs(b,c*))"},
    {"tabs(a,b*,c)", "move b right b", "row(500:tabs(a,c),500:tabs(b))"},
    {"tabs(a,b*,c)", "move a bottom a", "column(500:tabs(b,c),500:tabs(a))"},
    {"row(300:tabs(a),700:tabs(b))", "move a left a", "row(300:tabs(a),700:tabs(b))"},
    {"tabs(a)", "move a top .", "tabs(a)"},
    {"row(500:tabs(a),500:tabs(b))", "move a right b", "row(500:tabs(b),500:tabs(a))"},
    {"row(500:tabs(a,c),500:tabs(b))", "move c top b", "row(500:tabs(a),500:column(500:tabs(c),500:tabs(b)))"},
    {"row(400:tabs(a),600:tabs(b,c))", "move c right a", "row(200:tabs(a),200:tabs(c),600:tabs(b))"},
    {"row(400:tabs(a),600:tabs(b,c))", "move c bottom .", "column(500:row(400:tabs(a),600:tabs(b)),500:tabs(c))"},
    {"row(400:tabs(a),600:tabs(b,c))", "move c left .", "row(500:tabs(c),200:tabs(a),300:tabs(b))"},
    {"row(500:column(500:tabs(a),500:tabs(b)),500:column(500:tabs(c),500:tabs(d)))", "move a right d",
     "row(500:tabs(b),500:column(500:tabs(c),500:row(500:tabs(d),500:tabs(a))))"},
};

static const example others[] = {
    {"tabs(a)", "add cost", "tabs(a,cost*)"},
    {"row(500:tabs(a,b,c,d,e,f,g,h),500:tabs(i))", "add cost", "row(500:tabs(a,b,c,d,e,f,g,h),500:tabs(i,cost*))"},
    {"tabs(a,b)", "add cost right b", "row(500:tabs(a,b),500:tabs(cost))"},
    {"tabs(a,b)", "add cost into b 1", "tabs(a,cost*,b)"},
    {"row(333:tabs(a),667:tabs(b))", "add cost left a", "row(166:tabs(cost),166:tabs(a),668:tabs(b))"},
    {"row(1:tabs(a),999:tabs(b))", "add cost left a", "row(1:tabs(cost),1:tabs(a),998:tabs(b))"},
    {"tabs(a,b,c*)", "close c", "tabs(a,b)"},
    {"tabs(a,b,c*)", "close a", "tabs(b,c*)"},
    {"tabs(a,b*,c)", "close c", "tabs(a,b*)"},
    {"row(200:tabs(a),300:tabs(b),500:tabs(c))", "close a", "row(375:tabs(b),625:tabs(c))"},
    {"row(100:tabs(a),300:tabs(b),300:tabs(c),300:tabs(d))", "close d", "row(142:tabs(a),430:tabs(b),428:tabs(c))"},
    {"row(600:tabs(a),400:column(500:tabs(b),500:tabs(c)))", "share 2 437", "row(600:tabs(a),400:column(437:tabs(b),563:tabs(c)))"},
    {"row(500:column(500:tabs(a),500:tabs(b)),300:tabs(c),200:tabs(d))", "share 2 250",
     "row(200:column(500:tabs(a),500:tabs(b)),600:tabs(c),200:tabs(d))"},
    {"row(500:column(500:tabs(a),500:tabs(b)),300:tabs(c),200:tabs(d))", "share 3 333",
     "row(500:column(500:tabs(a),500:tabs(b)),166:tabs(c),334:tabs(d))"},
    {"row(500:tabs(a),500:tabs(b))", "share 1 0", "row(50:tabs(a),950:tabs(b))"},
    {"row(500:tabs(a),500:tabs(b))", "share 1 1000", "row(950:tabs(a),50:tabs(b))"},
    {"row(998:tabs(a),1:tabs(b),1:tabs(c))", "share 2 50", "row(998:tabs(a),1:tabs(b),1:tabs(c))"},
};

static const example joined[] = {
    {"row(50:column(500:row(50:tabs(a),950:tabs(b)),500:tabs(c)),950:tabs(d))", "close c", "row(2:tabs(a),47:tabs(b),951:tabs(d))"},
    {"row(1:column(500:row(500:tabs(a),500:tabs(b)),500:tabs(c)),999:tabs(d))", "close c", "row(1:tabs(a),1:tabs(b),998:tabs(d))"},
};

static const example wide[] = {
    {"left(280:tabs(a));tabs(b)", "add c", "left(280:tabs(a));tabs(b,c*)"},
    {"left(280:tabs(a));tabs(b,c,d,e,f,g,h,i)", "add j", "left(280:tabs(a,j*));tabs(b,c,d,e,f,g,h,i)"},
    {"left(280:tabs(a));tabs(b)", "add c bottom .", "left(280:tabs(a));column(500:tabs(b),500:tabs(c))"},
    {"left(280:tabs(a));tabs(b)", "move b left .", "left(280:tabs(a));tabs(b)"},
    {"left(280:tabs(a));tabs(b,c)", "move b top a", "left(280:column(500:tabs(b),500:tabs(a)));tabs(c)"},
    {"bottom(-280:tabs(a,d));tabs(b,c)", "move a right a", "bottom(-280:row(500:tabs(d),500:tabs(a)));tabs(b,c)"},
    {"left(280:tabs(a));right(280:tabs(b));tabs(c,d)", "move a into d 1", "right(280:tabs(b));tabs(c,a*,d)"},
    {"left(280:tabs(a));tiles(2:b,1:c)", "move a into c 1", "tiles(2:b,1:a,1:c)"},
    {"tiles(2:b,3:c)", "move c into b 0", "tiles(3:c,2:b)"},
    {"tiles(2:b,3:c)", "move c left b", "row(500:tabs(c),500:tiles(2:b))"},
    {"left(280:column(500:tabs(a),500:tabs(b)));row(500:tabs(c),500:tabs(d))", "share 1 300",
     "left(280:column(300:tabs(a),700:tabs(b)));row(500:tabs(c),500:tabs(d))"},
    {"left(280:column(500:tabs(a),500:tabs(b)));row(500:tabs(c),500:tabs(d))", "share 2 300",
     "left(280:column(500:tabs(a),500:tabs(b)));row(300:tabs(c),700:tabs(d))"},
    {"tabs(a,b,c);phone(c,a,b)", "move b left a", "row(500:tabs(b),500:tabs(a,c));phone(c,a,b)"},
    {"tabs(a,b,c);phone(c,a,b)", "close a", "tabs(b,c);phone(c,b)"},
};

static const char bytes_637[] =
    "row(500:tabs(p00_xxxxxxxxxxxxxxxxxxxx,p01_xxxxxxxxxxxxxxxxxxxx,p02_xxxxxxxxxxxxxxxxxxxx,p03_xxxxxxxx"
    "xxxxxxxxxxxx,p04_xxxxxxxxxxxxxxxxxxxx,p05_xxxxxxxxxxxxxxxxxxxx,p06_xxxxxxxxxxxxxxxxxxxx,p07_xxxxxxxx"
    "xxxxxxxxxxxx),500:tabs(p08_xxxxxxxxxxxxxxxxxxxx,p09_xxxxxxxxxxxxxxxxxxxx,p10_xxxxxxxxxxxxxxxxxxxx,p1"
    "1_xxxxxxxxxxxxxxxxxxxx,qq));phone(p00_xxxxxxxxxxxxxxxxxxxx,p01_xxxxxxxxxxxxxxxxxxxx,p02_xxxxxxxxxxxx"
    "xxxxxxxx,p03_xxxxxxxxxxxxxxxxxxxx,p04_xxxxxxxxxxxxxxxxxxxx,p05_xxxxxxxxxxxxxxxxxxxx,p06_xxxxxxxxxxxx"
    "xxxxxxxx,p07_xxxxxxxxxxxxxxxxxxxx,p08_xxxxxxxxxxxxxxxxxxxx,p09_xxxxxxxxxxxxxxxxxxxx,p10_xxxxxxxxxxxx"
    "xxxxxxxx,p11_xxxxxxxxxxxxxxxxxxxx,qq)";

static const char eight_tabs[] = "tabs(a,b,c,d,e,f,g,h)";
static const char eight_groups[] =
    "row(125:tabs(a),125:tabs(b),125:tabs(c),125:tabs(d),125:tabs(e),125:tabs(f),125:tabs(g),125:tabs(h,i))";
static const char four_deep[] =
    "row(500:column(500:row(500:column(500:tabs(a),500:tabs(b)),500:tabs(c)),500:tabs(d)),500:tabs(e,f))";

static const refusal refusals[] = {
    {"tabs(a,b)", "move nnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnnn", LAYOUT_LONG, {0}},
    {"tabs(a,b)", "", LAYOUT_WORD, {0}},
    {"tabs(a,b)", "close", LAYOUT_WORD, {0}},
    {"tabs(a,b)", "show a", LAYOUT_WORD, {0}},
    {"tabs(a,b)", "close  a", LAYOUT_WORD, {0}},
    {"tabs(a,b)", "close a ", LAYOUT_WORD, {0}},
    {"tabs(a,b)", "close a b", LAYOUT_WORD, {0}},
    {"tabs(a,b)", "move a", LAYOUT_WORD, {0}},
    {"tabs(a,b)", "move a beside b", LAYOUT_WORD, {0}},
    {"tabs(a,b)", "move a left b 0", LAYOUT_WORD, {0}},
    {"tabs(a,b)", "move a into b", LAYOUT_WORD, {0}},
    {"tabs(a,b)", "move a into b 01", LAYOUT_WORD, {0}},
    {"tabs(a,b)", "move a into b 0 0", LAYOUT_WORD, {0}},
    {"tabs(a,b)", "share 1", LAYOUT_WORD, {0}},
    {"tabs(a,b)", "undo", LAYOUT_WORD, {0}},
    {"tabs(a,b)", "close A", LAYOUT_NAME, {0}},
    {"tabs(a,b)", "move a into . 0", LAYOUT_NAME, {0}},
    {"row(500:tabs(a),500:tabs(b))", "share 1 1001", LAYOUT_SHARE, {0}},
    {"row(500:tabs(a),500:tabs(b))", "share 0 500", LAYOUT_BAR, {0}},
    {"row(500:tabs(a),500:tabs(b))", "share 2 500", LAYOUT_BAR, {0}},
    {"tabs(a,b)", "close c", LAYOUT_UNKNOWN, {0}},
    {"tabs(a,b)", "move c left a", LAYOUT_UNKNOWN, {0}},
    {"tabs(a,b)", "move a left c", LAYOUT_UNKNOWN, {0}},
    {"tabs(a,b)", "add c into d 0", LAYOUT_UNKNOWN, {0}},
    {"tabs(a,b)", "add a", LAYOUT_THERE, {0}},
    {"tabs(a)", "close a", LAYOUT_LAST, {0}},
    {"row(500:tabs(a),500:tabs(b))", "move a into b 2", LAYOUT_PLACE, {0}},
    {"tabs(a,b)", "move a into b 2", LAYOUT_PLACE, {0}},
    {"row(500:tabs(a,b,c,d,e,f,g,h),500:tabs(i,j,k,l,m,n,o,p))", "add q", LAYOUT_PANELS, {0}},
    {eight_tabs, "add i", LAYOUT_TABS, {0}},
    {"row(500:tabs(a,b,c,d,e,f,g,h),500:tabs(i,j))", "move i into a 0", LAYOUT_TABS, {0}},
    {eight_groups, "add j left a", LAYOUT_GROUPS, {0}},
    {eight_groups, "move i left a", LAYOUT_GROUPS, {0}},
    {four_deep, "move f left a", LAYOUT_DEPTH, {0}},
    {bytes_637, "add zz", LAYOUT_LONG, {0}},
    {"left(280:tabs(a));tabs(b)", "close b", LAYOUT_LAST, {0}},
    {"left(280:tabs(a));tabs(b)", "move b into a 0", LAYOUT_LAST, {0}},
    {"left(280:tabs(a));tabs(b)", "move b top a", LAYOUT_LAST, {0}},
    {"left(280:tabs(a));tabs(b,c)", "move b left a", LAYOUT_INSIDE, {0}},
    {"bottom(220:tabs(a));tabs(b,c)", "add d top a", LAYOUT_INSIDE, {0}},
    {"left(280:tabs(a));tabs(b,c)", "tiles a", LAYOUT_INSIDE, {0}},
    {"tabs(a,b)", "move a side", LAYOUT_WORD, {0}},
    {"tabs(a,b)", "move a side top", LAYOUT_WORD, {0}},
    {"tabs(a,b)", "move a side left 0", LAYOUT_WORD, {0}},
    {"left(280:tabs(a));tabs(b)", "side left", LAYOUT_WORD, {0}},
    {"left(280:tabs(a));tabs(b)", "side left close", LAYOUT_WORD, {0}},
    {"left(280:tabs(a));tabs(b)", "side left 10000", LAYOUT_WORD, {0}},
    {"left(280:tabs(a));tabs(b)", "side a fold", LAYOUT_WORD, {0}},
    {"left(280:tabs(a));tabs(b)", "side left fold 1", LAYOUT_WORD, {0}},
    {"tiles(1:a)", "tile a", LAYOUT_WORD, {0}},
    {"tiles(1:a)", "tile a -", LAYOUT_WORD, {0}},
    {"tiles(1:a)", "tiles a b", LAYOUT_WORD, {0}},
    {"tabs(a)", "tabs", LAYOUT_WORD, {0}},
    {"tabs(a)", "open a 1", LAYOUT_WORD, {0}},
    {"tabs(a)", "phone a", LAYOUT_WORD, {0}},
    {"tabs(a)", "phone a x", LAYOUT_WORD, {0}},
    {"tabs(a)", "open A", LAYOUT_NAME, {0}},
    {"tabs(a)", "open b", LAYOUT_UNKNOWN, {0}},
    {"tabs(a)", "phone b -", LAYOUT_UNKNOWN, {0}},
    {"tabs(a)", "add a side left", LAYOUT_THERE, {0}},
    {"tabs(a,b);phone(a)", "phone b 2", LAYOUT_PLACE, {0}},
    {"tabs(a,b);phone(a)", "phone a 1", LAYOUT_PLACE, {0}},
    {"tiles(1:a)", "tile a 0", LAYOUT_COLUMNS, {0}},
    {"tiles(1:a)", "tile a 5", LAYOUT_COLUMNS, {0}},
    {"tabs(a)", "tile a 2", LAYOUT_NO_TILE, {0}},
    {"left(280:tabs(a));tabs(b)", "side right 300", LAYOUT_NO_SIDE, {0}},
    {"left(280:tabs(a));tabs(b)", "side bottom fold", LAYOUT_NO_SIDE, {0}},
    {"left(280:tabs(a,b,c,d,e,f,g,h));tabs(i,j)", "move i side left", LAYOUT_TABS, {0}},
    {eight_groups, "add j side left", LAYOUT_GROUPS, {0}},
    {eight_groups, "move i side left", LAYOUT_GROUPS, {0}},
};

static void check_examples(ctest_t *test, const example *examples, size_t count) {
    static layout tree;
    static layout spare;
    for (size_t index = 0; index < count; index++) {
        CHECK_EQ_I64(test, kit_read(&tree, examples[index].before), LAYOUT_OK);
        CHECK_EQ_I64(test, layout_change(&tree, core_str_from_cstr(examples[index].change), &spare), LAYOUT_OK);
        CHECK_EQ_STR(test, layout_kit_write(&tree), examples[index].after);
    }
}

static void t_a_panel_moves(ctest_t *test) {
    check_examples(test, moves, sizeof moves / sizeof moves[0]);
}

static void t_panels_come_and_go_and_bars_move(ctest_t *test) {
    check_examples(test, others, sizeof others / sizeof others[0]);
}

static void t_a_joined_split_multiplies_its_shares(ctest_t *test) {
    check_examples(test, joined, sizeof joined / sizeof joined[0]);
}

static void t_the_lines_work_in_every_area(ctest_t *test) {
    check_examples(test, wide, sizeof wide / sizeof wide[0]);
}

static void t_a_change_may_lead_to_640_bytes(ctest_t *test) {
    static layout tree;
    static layout spare;
    CHECK_EQ_I64(test, kit_read(&tree, bytes_637), LAYOUT_OK);
    CHECK_EQ_I64(test, layout_change(&tree, core_str_from_cstr("add z"), &spare), LAYOUT_OK);
    CHECK_EQ_U64(test, strlen(layout_kit_write(&tree)), LAYOUT_TEXT_MAX);
}

static void t_a_refused_line_changes_nothing(ctest_t *test) {
    static layout tree;
    static layout before;
    static layout spare;
    for (size_t index = 0; index < sizeof refusals / sizeof refusals[0]; index++) {
        CHECK_EQ_I64(test, kit_read(&tree, refusals[index].before), LAYOUT_OK);
        before = tree;
        CHECK_EQ_I64(test, layout_change(&tree, core_str_from_cstr(refusals[index].change), &spare), refusals[index].reason);
        CHECK_EQ_MEM(test, &tree, sizeof tree, &before, sizeof before);
    }
    memset(&tree, 0, sizeof tree);
    CHECK_EQ_I64(test, layout_change(&tree, core_str_from_cstr("add a"), &spare), LAYOUT_EMPTY);
    CHECK(test, kit_is_empty(&tree));
}

static void t_a_line_may_have_96_bytes(ctest_t *test) {
    static layout tree;
    static layout spare;
    static char line[LAYOUT_CHANGE_MAX + 1];
    memset(line, 'n', sizeof line);
    memcpy(line, "close ", strlen("close "));
    CHECK_EQ_I64(test, kit_read(&tree, "tabs(a,b)"), LAYOUT_OK);
    CHECK_EQ_I64(test, layout_change(&tree, (core_str_t){line, LAYOUT_CHANGE_MAX}, &spare), LAYOUT_NAME);
    CHECK_EQ_I64(test, layout_change(&tree, (core_str_t){line, sizeof line}, &spare), LAYOUT_LONG);
}

static void t_eight_groups_still_move(ctest_t *test) {
    static layout tree;
    static layout spare;
    CHECK_EQ_I64(test, kit_read(&tree, eight_groups), LAYOUT_OK);
    CHECK_EQ_I64(test, layout_change(&tree, core_str_from_cstr("move a top c"), &spare), LAYOUT_OK);
    CHECK_EQ_U64(test, tree.node_count, 10);
    CHECK_EQ_I64(test, layout_change(&tree, core_str_from_cstr("move a bottom ."), &spare), LAYOUT_OK);
    CHECK_EQ_U64(test, tree.nodes[0].kind, LAYOUT_COLUMN);
}

CTEST_SUITE("layout_change",
            {"a_panel_moves", t_a_panel_moves},
            {"panels_come_and_go_and_bars_move", t_panels_come_and_go_and_bars_move},
            {"a_joined_split_multiplies_its_shares", t_a_joined_split_multiplies_its_shares},
            {"the_lines_work_in_every_area", t_the_lines_work_in_every_area},
            {"a_change_may_lead_to_640_bytes", t_a_change_may_lead_to_640_bytes},
            {"a_refused_line_changes_nothing", t_a_refused_line_changes_nothing},
            {"a_line_may_have_96_bytes", t_a_line_may_have_96_bytes},
            {"eight_groups_still_move", t_eight_groups_still_move})
