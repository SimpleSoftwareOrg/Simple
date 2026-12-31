#include "ctest/ctest.h"
#include "lib/view/layout/tests/layout_kit.h"

static void t_a_panel_moves_to_a_side(ctest_t *test) {
    CHECK_EQ_STR(test, kit_after("left(280:tabs(a));tabs(b,c)", "move b side left"), "left(280:tabs(a,b*));tabs(c)");
    CHECK_EQ_STR(test, kit_after("left(-280:tabs(a));tabs(b)", "add c side left"), "left(-280:tabs(a,c*));tabs(b)");
    CHECK_EQ_STR(test, kit_after("left(500:tabs(a));tabs(b)", "move a side left"), "left(500:tabs(a));tabs(b)");
    CHECK_EQ_STR(test, kit_after("left(500:tabs(a));right(-400:tabs(c));tabs(b)", "move a side right"), "right(-400:tabs(c,a*));tabs(b)");
    CHECK_EQ_STR(test, kit_after("left(500:column(300:tabs(a),700:tabs(c)));tabs(b)", "move c side left"), "left(500:tabs(a,c*));tabs(b)");
    CHECK_EQ_STR(test, kit_after("left(500:column(300:tabs(a,b,c,d,e,f,g,h),700:tabs(i)));tabs(j)", "add k side left"),
                 "left(500:column(300:tabs(a,b,c,d,e,f,g,h),700:tabs(i,k*)));tabs(j)");
}

static void t_a_missing_side_is_made_with_its_usual_size(ctest_t *test) {
    CHECK_EQ_STR(test, kit_after("tabs(a,b)", "move a side left"), "left(320:tabs(a));tabs(b)");
    CHECK_EQ_STR(test, kit_after("tabs(a,b)", "add c side right"), "right(320:tabs(c));tabs(a,b)");
    CHECK_EQ_STR(test, kit_after("tabs(a,b)", "add c side bottom"), "bottom(220:tabs(c));tabs(a,b)");
    CHECK_EQ_STR(test, kit_after("left(280:tabs(a));bottom(220:tabs(b));tabs(c,d)", "move d side right"),
                 "left(280:tabs(a));right(320:tabs(d));bottom(220:tabs(b));tabs(c)");
    CHECK_EQ_STR(test, kit_after("row(125:tabs(a),125:tabs(b),125:tabs(c),125:tabs(d),125:tabs(e),125:tabs(f),125:tabs(g),125:tabs(h))", "move a side left"),
                 "left(320:tabs(a));row(148:tabs(b),142:tabs(c),142:tabs(d),142:tabs(e),142:tabs(f),142:tabs(g),142:tabs(h))");
}

static void t_an_empty_side_is_gone(ctest_t *test) {
    CHECK_EQ_STR(test, kit_after("left(280:tabs(a));tabs(b)", "close a"), "tabs(b)");
    CHECK_EQ_STR(test, kit_after("left(280:tabs(a));right(-300:tabs(c));tabs(b)", "move a into b 0"), "right(-300:tabs(c));tabs(a,b)");
}

static void t_the_centre_keeps_its_last_panel(ctest_t *test) {
    static const char *const lines[] = {"close b", "move b side left", "move b side right", "move b into a 0", "move b top a"};
    static layout tree;
    static layout spare;
    CHECK_EQ_I64(test, kit_read(&tree, "left(280:tabs(a));tabs(b)"), LAYOUT_OK);
    for (size_t index = 0; index < sizeof lines / sizeof lines[0]; index++) {
        CHECK_EQ_I64(test, layout_change(&tree, core_str_from_cstr(lines[index]), &spare), LAYOUT_LAST);
    }
    CHECK_EQ_STR(test, layout_kit_write(&tree), "left(280:tabs(a));tabs(b)");
}

static void t_a_size_is_held_between_its_ends(ctest_t *test) {
    CHECK_EQ_STR(test, kit_after("left(280:tabs(a));tabs(b)", "side left 320"), "left(320:tabs(a));tabs(b)");
    CHECK_EQ_STR(test, kit_after("right(280:tabs(a));tabs(b)", "side right 159"), "right(160:tabs(a));tabs(b)");
    CHECK_EQ_STR(test, kit_after("right(280:tabs(a));tabs(b)", "side right 160"), "right(160:tabs(a));tabs(b)");
    CHECK_EQ_STR(test, kit_after("bottom(280:tabs(a));tabs(b)", "side bottom 961"), "bottom(960:tabs(a));tabs(b)");
    CHECK_EQ_STR(test, kit_after("left(-280:tabs(a));tabs(b)", "side left 300"), "left(-300:tabs(a));tabs(b)");
}

static void t_folding_twice_changes_nothing(ctest_t *test) {
    CHECK_EQ_STR(test, kit_after("left(280:tabs(a));tabs(b)", "side left fold"), "left(-280:tabs(a));tabs(b)");
    CHECK_EQ_STR(test, kit_after("left(-280:tabs(a));tabs(b)", "side left fold"), "left(-280:tabs(a));tabs(b)");
}

static void t_unfold_gives_the_old_size(ctest_t *test) {
    CHECK_EQ_STR(test, kit_after("bottom(-333:tabs(a));tabs(b)", "side bottom unfold"), "bottom(333:tabs(a));tabs(b)");
    CHECK_EQ_STR(test, kit_after("bottom(333:tabs(a));tabs(b)", "side bottom unfold"), "bottom(333:tabs(a));tabs(b)");
}

static void t_a_tile_gets_its_width(ctest_t *test) {
    CHECK_EQ_STR(test, kit_after("tiles(1:a,1:b)", "tile b 4"), "tiles(1:a,4:b)");
    CHECK_EQ_STR(test, kit_after("tiles(1:a,3:b)", "tile b 1"), "tiles(1:a,1:b)");
}

static void t_tabs_become_tiles_and_back_in_the_same_order(ctest_t *test) {
    CHECK_EQ_STR(test, kit_after("row(500:tabs(c,a*,b),500:tabs(d,e*))", "tiles a"), "row(500:tiles(1:c,1:a,1:b),500:tabs(d,e*))");
    CHECK_EQ_STR(test, kit_after("row(500:tiles(1:c,2:a,1:b),500:tiles(3:d))", "tabs b"), "row(500:tabs(c,a,b),500:tiles(3:d))");
    CHECK_EQ_STR(test, kit_after("tiles(2:a,1:b)", "tiles a"), "tiles(2:a,1:b)");
    CHECK_EQ_STR(test, kit_after("tabs(a,b*)", "tabs a"), "tabs(a,b*)");
    CHECK_EQ_STR(test, kit_after("left(280:tabs(a,b*));tabs(c)", "tabs a"), "left(280:tabs(a,b*));tabs(c)");
}

static void t_a_tab_opens(ctest_t *test) {
    CHECK_EQ_STR(test, kit_after("left(280:tabs(d,e));tabs(a,b,c)", "open c"), "left(280:tabs(d,e));tabs(a,b,c*)");
    CHECK_EQ_STR(test, kit_after("left(280:tabs(d,e*));tabs(a,b*)", "open d"), "left(280:tabs(d,e));tabs(a,b*)");
    CHECK_EQ_STR(test, kit_after("tiles(1:a,1:b)", "open b"), "tiles(1:a,1:b)");
}

static void t_the_last_tab_is_put_in_and_opened(ctest_t *test) {
    CHECK_EQ_STR(test, kit_after("tabs(a,b,c,d,e,f,g)", "add h"), "tabs(a,b,c,d,e,f,g,h*)");
    CHECK_EQ_STR(test, kit_after("tabs(a,b,c,d,e,f,g)", "add h into g 7"), "tabs(a,b,c,d,e,f,g,h*)");
    CHECK_EQ_STR(test, kit_after("tabs(a,b,c,d,e,f,g,h)", "open h"), "tabs(a,b,c,d,e,f,g,h*)");
}

static void t_a_panel_gets_its_place_on_the_phone(ctest_t *test) {
    CHECK_EQ_STR(test, kit_after("tabs(a,b)", "phone b 0"), "tabs(a,b);phone(b)");
    CHECK_EQ_STR(test, kit_after("tabs(a,b,c);phone(b,c)", "phone a 1"), "tabs(a,b,c);phone(b,a,c)");
    CHECK_EQ_STR(test, kit_after("tabs(a,b,c);phone(a,b,c)", "phone a 2"), "tabs(a,b,c);phone(b,c,a)");
    CHECK_EQ_STR(test, kit_after("tabs(a,b,c);phone(a,b,c)", "phone c 0"), "tabs(a,b,c);phone(c,a,b)");
    CHECK_EQ_STR(test, kit_after("tabs(a,b);phone(a,b)", "phone a -"), "tabs(a,b);phone(b)");
    CHECK_EQ_STR(test, kit_after("tabs(a,b);phone(a)", "phone a -"), "tabs(a,b)");
    CHECK_EQ_STR(test, kit_after("tabs(a,b);phone(a)", "phone b -"), "tabs(a,b);phone(a)");
}

CTEST_SUITE("layout_lines",
            {"a_panel_moves_to_a_side", t_a_panel_moves_to_a_side},
            {"a_missing_side_is_made_with_its_usual_size", t_a_missing_side_is_made_with_its_usual_size},
            {"an_empty_side_is_gone", t_an_empty_side_is_gone},
            {"the_centre_keeps_its_last_panel", t_the_centre_keeps_its_last_panel},
            {"a_size_is_held_between_its_ends", t_a_size_is_held_between_its_ends},
            {"folding_twice_changes_nothing", t_folding_twice_changes_nothing},
            {"unfold_gives_the_old_size", t_unfold_gives_the_old_size},
            {"a_tile_gets_its_width", t_a_tile_gets_its_width},
            {"tabs_become_tiles_and_back_in_the_same_order", t_tabs_become_tiles_and_back_in_the_same_order},
            {"a_tab_opens", t_a_tab_opens},
            {"the_last_tab_is_put_in_and_opened", t_the_last_tab_is_put_in_and_opened},
            {"a_panel_gets_its_place_on_the_phone", t_a_panel_gets_its_place_on_the_phone})
