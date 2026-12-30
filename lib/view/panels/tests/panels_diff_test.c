#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/panels/tests/panels_kit.h"

static const char two[] = "row(500:tabs(runs),500:tabs(cost))";

static void begin(ctest_t *test, const char *layout) {
    panels_kit_begin();
    CHECK_EQ_I64(test, kit_show(layout), A2UI_VIEW_OK);
    CHECK_EQ_U64(test, panels_kit_count("createSurface"), 1);
}

static void t_a_move_answers_with_data_lines_only(ctest_t *test) {
    begin(test, two);
    CHECK_EQ_I64(test, kit_show("tabs(cost,runs)"), A2UI_VIEW_OK);
    CHECK_EQ_STR(test, kit_sent(),
                 "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"wall\",\"path\":\"/dock/layout\",\"value\":\"tabs(cost,runs)\"}}\n"
                 "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"wall\",\"path\":\"/dock/revision\",\"value\":2}}\n");
}

static void check_data_only(ctest_t *test, uint32_t lines) {
    CHECK_EQ_U64(test, panels_kit_count("deleteSurface"), 0);
    CHECK_EQ_U64(test, panels_kit_count("updateComponents"), 0);
    CHECK_EQ_U64(test, panels_kit_count("null"), 0);
    CHECK_EQ_U64(test, panels_kit_count("\n"), lines);
}

static void t_closing_a_panel_sends_no_delete_surface(ctest_t *test) {
    begin(test, two);
    CHECK_EQ_I64(test, kit_show("tabs(runs)"), A2UI_VIEW_OK);
    check_data_only(test, 3);
    CHECK(test, kit_has("costC"));
    CHECK_EQ_I64(test, kit_show("tabs(runs,alarms*)"), A2UI_VIEW_OK);
    CHECK_EQ_I64(test, kit_show("tabs(runs)"), A2UI_VIEW_OK);
    check_data_only(test, 3);
    CHECK_EQ_I64(test, kit_show(two), A2UI_VIEW_OK);
    check_data_only(test, 3);
}

static void t_adding_a_panel_sends_its_parts_and_the_dock(ctest_t *test) {
    begin(test, two);
    CHECK_EQ_I64(test, kit_show("row(500:tabs(runs,alarms*),500:tabs(cost))"), A2UI_VIEW_OK);
    CHECK_EQ_U64(test, panels_kit_count("deleteSurface"), 0);
    CHECK_EQ_U64(test, panels_kit_count("updateComponents"), 1);
    CHECK_EQ_U64(test, panels_kit_count("\"id\":"), 4);
    CHECK_EQ_U64(test, panels_kit_count("\"id\":\"Dock\""), 1);
    CHECK_EQ_U64(test, panels_kit_count("\"id\":\"alarmsC\""), 1);
    CHECK_EQ_U64(test, panels_kit_count("\"id\":\"alarmsC_Body\""), 1);
    CHECK_EQ_U64(test, panels_kit_count("\"id\":\"alarmsC_l001\""), 1);
    CHECK_EQ_STR(test, kit_prop("Dock", "children"), "[\"Mark\",\"runsC\",\"costC\",\"alarmsC\"]");
    CHECK_EQ_STR(test, kit_prop("Dock", "tabs"),
                 "[{\"value\":\"runs\",\"title\":\"runs\"},{\"value\":\"cost\",\"title\":\"cost\"},{\"value\":\"alarms\",\"title\":\"alarms\"}]");
}

static void t_the_17th_tab_sends_the_page_anew_without_the_closed_ones(ctest_t *test) {
    char layout[] = "tabs(runs,p04)";
    begin(test, "tabs(runs)");
    for (uint32_t panel = 4; panel < 19; panel++) {
        layout[strlen("tabs(runs,p")] = (char)('0' + (int)(panel / 10));
        layout[strlen("tabs(runs,p0")] = (char)('0' + (int)(panel % 10));
        CHECK_EQ_I64(test, kit_show(layout), A2UI_VIEW_OK);
        CHECK_EQ_U64(test, panels_kit_count("deleteSurface"), 0);
    }
    CHECK_EQ_U64(test, kit_known()->count, PANELS_TABS_MAX);
    CHECK_EQ_I64(test, kit_show("tabs(runs,p19)"), A2UI_VIEW_OK);
    CHECK_EQ_U64(test, panels_kit_count("deleteSurface"), 1);
    CHECK_EQ_STR(test, kit_prop("Dock", "children"), "[\"Mark\",\"runsC\",\"p19C\"]");
}

static void t_a_page_that_is_too_full_is_sent_anew_without_the_closed_ones(ctest_t *test) {
    begin(test, "tabs(runs,cost)");
    kit_size_of("cost")->components = 300;
    kit_size_of("alarms")->components = 200;
    CHECK_EQ_I64(test, kit_show("tabs(runs)"), A2UI_VIEW_OK);
    CHECK_EQ_U64(test, panels_kit_count("deleteSurface"), 0);
    CHECK_EQ_I64(test, kit_show("tabs(runs,alarms)"), A2UI_VIEW_OK);
    CHECK_EQ_U64(test, panels_kit_count("deleteSurface"), 1);
    CHECK_EQ_STR(test, kit_prop("Dock", "children"), "[\"Mark\",\"runsC\",\"alarmsC\"]");
    CHECK(test, kit_has("alarmsC_l199"));
}

static void t_a_move_on_a_full_page_answers_with_data_lines_only(ctest_t *test) {
    panels_kit_begin();
    kit_size_of("runs")->components = 300;
    kit_size_of("cost")->components = 200;
    CHECK_EQ_I64(test, kit_show("tabs(runs,cost)"), A2UI_VIEW_OK);
    CHECK(test, kit_has("runsC_l299") && !kit_has("costC_l001"));
    CHECK_EQ_I64(test, kit_show("tabs(cost,runs)"), A2UI_VIEW_OK);
    check_data_only(test, 2);
}

CTEST_SUITE("panels_diff",
            {"a_move_answers_with_data_lines_only", t_a_move_answers_with_data_lines_only},
            {"closing_a_panel_sends_no_delete_surface", t_closing_a_panel_sends_no_delete_surface},
            {"adding_a_panel_sends_its_parts_and_the_dock", t_adding_a_panel_sends_its_parts_and_the_dock},
            {"the_17th_tab_sends_the_page_anew_without_the_closed_ones", t_the_17th_tab_sends_the_page_anew_without_the_closed_ones},
            {"a_page_that_is_too_full_is_sent_anew_without_the_closed_ones", t_a_page_that_is_too_full_is_sent_anew_without_the_closed_ones},
            {"a_move_on_a_full_page_answers_with_data_lines_only", t_a_move_on_a_full_page_answers_with_data_lines_only})
