#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/panels/tests/panels_kit.h"

static void check_ids_stand_once(ctest_t *test) {
    const a2ui_view_surface_t *surface = kit_surface();
    for (size_t index = 0; index < surface->comp_count; index++) {
        for (size_t other = index + 1; other < surface->comp_count; other++) {
            CHECK(test, !core_str_eq(surface->mem.comps[index].comp_id, surface->mem.comps[other].comp_id));
        }
    }
}

static const char *layout_shown(void) {
    static char value[LAYOUT_TEXT_MAX + 3];
    core_str_t json = kit_surface()->mem.data[0].json;
    memcpy(value, json.ptr, json.len);
    value[json.len] = '\0';
    return value;
}

static uint32_t draw_tab(panels_pen *pen, const void *context) {
    (void)context;
    panels_part(pen, "", "Card");
    panels_child(pen, "tab");
    panels_part(pen, "tab", "Text");
    return 2;
}

static void t_runs_and_runs_tab_stand_on_one_page(ctest_t *test) {
    kit_begin();
    kit_row("runs")->scrolls = true;
    kit_row("runs")->draw = draw_tab;
    CHECK_EQ_I64(test, kit_show("tabs(runs,runs_tab)"), A2UI_VIEW_OK);
    CHECK(test, kit_has("runsC") && kit_has("runsC_tab"));
    CHECK(test, kit_has("runs_tabC") && kit_has("runs_tabC_l001"));
    check_ids_stand_once(test);
}

static void t_a_content_that_does_not_scroll_stands_in_a_list(ctest_t *test) {
    size_t before;
    kit_begin();
    kit_row("runs")->scrolls = true;
    CHECK_EQ_I64(test, kit_show("tabs(runs)"), A2UI_VIEW_OK);
    CHECK_EQ_STR(test, kit_prop("runsC", "children"), "[\"runsC_l001\"]");
    CHECK(test, !kit_has("runsC_Body"));
    before = kit_surface()->comp_count;
    kit_row("runs")->scrolls = false;
    CHECK_EQ_I64(test, kit_show("tabs(runs)"), A2UI_VIEW_OK);
    CHECK_EQ_STR(test, kit_prop("runsC", "children"), "[\"runsC_Body\"]");
    CHECK_EQ_STR(test, kit_prop("runsC_Body", "children"), "[\"runsC_l001\"]");
    CHECK_EQ_U64(test, kit_surface()->comp_count, before + 1);
}

static void t_a_panel_that_is_not_in_the_table_is_left_out(ctest_t *test) {
    kit_begin();
    CHECK_EQ_I64(test, kit_show("row(500:tabs(gone,runs*),500:column(500:tabs(lost),500:tabs(cost)))"), A2UI_VIEW_OK);
    CHECK_EQ_STR(test, layout_shown(), "\"row(500:tabs(runs),500:tabs(cost))\"");
    CHECK_EQ_STR(test, kit_prop("Dock", "children"), "[\"Mark\",\"runsC\",\"costC\"]");
    CHECK_EQ_I64(test, kit_show("tabs(gone,lost)"), A2UI_VIEW_OK);
    CHECK_EQ_STR(test, layout_shown(), "\"tabs(runs)\"");
    CHECK_EQ_I64(test, kit_show("tabs()"), A2UI_VIEW_OK);
    CHECK_EQ_STR(test, layout_shown(), "\"tabs(runs)\"");
    kit_begin();
    kit_table_ends_before("runs");
    CHECK_EQ_I64(test, kit_show("tabs(cost)"), A2UI_VIEW_BAD_ARG);
}

static void t_the_closed_panels_can_be_added(ctest_t *test) {
    kit_begin();
    kit_table_ends_before("p04");
    CHECK_EQ_I64(test, kit_show("tabs(cost,runs)"), A2UI_VIEW_OK);
    CHECK(test, strstr(kit_sent(), "\"closed\":[{\"title\":\"runs_tab\",\"change\":\"add runs_tab\"},"
                                   "{\"title\":\"alarms\",\"change\":\"add alarms\"}]") != NULL);
    CHECK_EQ_I64(test, kit_show("tabs(cost,runs,alarms,runs_tab)"), A2UI_VIEW_OK);
    CHECK(test, strstr(kit_sent(), "\"path\":\"/closed\",\"value\":[]") != NULL);
}

static uint32_t draw_wrong(panels_pen *pen, const void *context) {
    (void)context;
    panels_part(pen, "", "Column");
    panels_part(pen, "Upper", "Text");
    return 2;
}

static uint32_t draw_nothing(panels_pen *pen, const void *context) {
    (void)pen;
    (void)context;
    return 0;
}

static uint32_t draw_rows(panels_pen *pen, const void *context) {
    (void)context;
    panels_part(pen, "", "List");
    panels_list(pen, "rows", "row");
    panels_part(pen, "row", "Card");
    panels_child(pen, "words");
    panels_part(pen, "words", "Text");
    panels_prop(pen, "text", "{\"@path\":\"t\"}");
    panels_data(pen, "rows", core_str_from_cstr("[{\"t\":\"one\"},{\"t\":\"two\"}]"));
    return 5;
}

static void t_a_panel_draws_only_under_its_own_name(ctest_t *test) {
    kit_begin();
    kit_row("runs")->draw = draw_wrong;
    CHECK_EQ_I64(test, kit_show("tabs(runs)"), A2UI_VIEW_BAD_ARG);
    kit_row("runs")->draw = draw_nothing;
    CHECK_EQ_I64(test, kit_show("tabs(runs)"), A2UI_VIEW_BAD_ARG);
    kit_row("runs")->draw = draw_rows;
    kit_row("runs")->scrolls = true;
    CHECK_EQ_I64(test, kit_show("tabs(runs)"), A2UI_VIEW_OK);
    CHECK_EQ_STR(test, kit_prop("runsC", "children"), "{\"path\":\"/runsC/rows\",\"componentId\":\"runsC_row\"}");
    CHECK_EQ_STR(test, kit_prop("runsC_row", "child"), "\"runsC_words\"");
    CHECK_EQ_U64(test, kit_count("\"path\":\"/runsC/rows\",\"value\":[{"), 1);
}

static void t_only_a_panel_of_the_table_may_be_added(ctest_t *test) {
    kit_begin();
    kit_table_ends_before("p04");
    CHECK(test, kit_can_take("add runs") && kit_can_take("add runs_tab left runs"));
    CHECK(test, !kit_can_take("add p04") && !kit_can_take("add ghost left runs"));
    CHECK(test, !kit_can_take("add") && !kit_can_take("add  runs"));
    CHECK(test, kit_can_take("close ghost") && kit_can_take("undo") && kit_can_take("share 1 300"));
}

CTEST_SUITE("panels_page",
            {"runs_and_runs_tab_stand_on_one_page", t_runs_and_runs_tab_stand_on_one_page},
            {"a_content_that_does_not_scroll_stands_in_a_list", t_a_content_that_does_not_scroll_stands_in_a_list},
            {"a_panel_that_is_not_in_the_table_is_left_out", t_a_panel_that_is_not_in_the_table_is_left_out},
            {"the_closed_panels_can_be_added", t_the_closed_panels_can_be_added},
            {"a_panel_draws_only_under_its_own_name", t_a_panel_draws_only_under_its_own_name},
            {"only_a_panel_of_the_table_may_be_added", t_only_a_panel_of_the_table_may_be_added})
