#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/panels/src/panels_internal.h"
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

static const char bytes_640[] =
    "column(500:row(500:column(500:tiles(1:p00_xxxxxxxxxxxxxxxxxxxx,1:p01_xxxxxxxxxxxxxxx),500:tiles(1:p0"
    "2_xxxxxxxxxxxxxxxxxxxx,1:p03_xxxxxxxxxxxxxxxxxxxx)),500:column(500:tiles(1:p04_xxxxxxxxxxxxxxxxxxxx,"
    "1:p05_xxxxxxxxxxxxxxxxxxxx),500:tiles(1:p06_xxxxxxxxxxxxxxxxxxxx,1:p07_xxxxxxxxxxxxxxxxxxxx))),500:r"
    "ow(500:column(500:tiles(1:p08_xxxxxxxxxxxxxxxxxxxx,1:p09_xxxxxxxxxxxxxxxxxxxx),500:tiles(1:p10_xxxxx"
    "xxxxxxxxxxxxxxx,1:p11_xxxxxxxxxxxxxxxxxxxx)),500:column(500:tiles(1:p12_xxxxxxxxxxxxxxxxxxxx,1:p13_x"
    "xxxxxxxxxxxxxxxxxxx),500:tiles(1:p14_xxxxxxxxxxxxxxxxxxxx,1:p15_xxxxxxxxxxxxxxxxxxxx))));phone(p00_x"
    "xxxxxxxxxxxxxxxxxxx,p01_xxxxxxxxxxxxxxx)";

static uint32_t draw_tab(panels_pen *pen, const void *context) {
    (void)context;
    panels_part(pen, "", "Card");
    panels_child(pen, "tab");
    panels_part(pen, "tab", "Text");
    return 2;
}

static void t_runs_and_runs_tab_stand_on_one_page(ctest_t *test) {
    panels_kit_begin();
    panels_kit_row("runs")->scrolls = true;
    panels_kit_row("runs")->draw = draw_tab;
    CHECK_EQ_I64(test, kit_show("tabs(runs,runs_tab)"), A2UI_VIEW_OK);
    CHECK(test, kit_has("runsC") && kit_has("runsC_tab"));
    CHECK(test, kit_has("runs_tabC") && kit_has("runs_tabC_l001"));
    check_ids_stand_once(test);
}

static void t_a_content_that_does_not_scroll_stands_in_a_list(ctest_t *test) {
    size_t before;
    panels_kit_begin();
    panels_kit_row("runs")->scrolls = true;
    CHECK_EQ_I64(test, kit_show("tabs(runs)"), A2UI_VIEW_OK);
    CHECK_EQ_STR(test, kit_prop("runsC", "children"), "[\"runsC_l001\"]");
    CHECK(test, !kit_has("runsC_Body"));
    before = kit_surface()->comp_count;
    panels_kit_row("runs")->scrolls = false;
    CHECK_EQ_I64(test, kit_show("tabs(runs)"), A2UI_VIEW_OK);
    CHECK_EQ_STR(test, kit_prop("runsC", "children"), "[\"runsC_Body\"]");
    CHECK_EQ_STR(test, kit_prop("runsC_Body", "children"), "[\"runsC_l001\"]");
    CHECK_EQ_U64(test, kit_surface()->comp_count, before + 1);
}

static void t_a_panel_that_is_not_in_the_table_is_left_out(ctest_t *test) {
    panels_kit_begin();
    CHECK_EQ_I64(test, kit_show("row(500:tabs(gone,runs*),500:column(500:tabs(lost),500:tabs(cost)))"), A2UI_VIEW_OK);
    CHECK_EQ_STR(test, layout_shown(), "\"row(500:tabs(runs),500:tabs(cost))\"");
    CHECK_EQ_STR(test, kit_prop("Dock", "children"), "[\"Mark\",\"runsC\",\"costC\"]");
    CHECK_EQ_I64(test, kit_show("tabs(gone,lost)"), A2UI_VIEW_OK);
    CHECK_EQ_STR(test, layout_shown(), "\"tabs(runs)\"");
    CHECK_EQ_I64(test, kit_show("tabs()"), A2UI_VIEW_OK);
    CHECK_EQ_STR(test, layout_shown(), "\"tabs(runs)\"");
    panels_kit_begin();
    kit_table_ends_before("runs");
    CHECK_EQ_I64(test, kit_show("tabs(cost)"), A2UI_VIEW_BAD_ARG);
}

static void t_a_text_of_640_bytes_is_shown_whole(ctest_t *test) {
    static layout tree;
    core_str_t shown;
    a2ui_view_rc_t fault;
    panels_kit_begin();
    CHECK_EQ_U64(test, strlen(bytes_640), LAYOUT_TEXT_MAX);
    CHECK_EQ_I64(test, layout_read(&tree, core_str_from_cstr(bytes_640)), LAYOUT_OK);
    for (uint32_t panel = 0; panel < tree.panel_count; panel++) panels_kit_row("runs")[panel].name = tree.panels[panel].name;
    fault = kit_show(bytes_640);
    CHECK_EQ_I64(test, fault, A2UI_VIEW_OK);
    if (fault != A2UI_VIEW_OK) return;
    shown = core_str_from_cstr(layout_shown());
    CHECK_EQ_U64(test, shown.len, LAYOUT_TEXT_MAX + 2);
    CHECK_EQ_MEM(test, shown.ptr + 1, LAYOUT_TEXT_MAX, bytes_640, LAYOUT_TEXT_MAX);
    CHECK_EQ_U64(test, kit_known()->count, LAYOUT_PANELS_MAX);
}

static void t_panels_in_sides_and_tiles_are_open_too(ctest_t *test) {
    panels_kit_begin();
    kit_table_ends_before("p07");
    CHECK_EQ_I64(test,
                 kit_show("left(280:tabs(runs,gone*));bottom(-220:tabs(cost));"
                          "row(500:tabs(alarms),500:tiles(2:p04,1:p05));phone(p05,gone,runs)"),
                 A2UI_VIEW_OK);
    CHECK_EQ_STR(test, layout_shown(),
                 "\"left(280:tabs(runs));bottom(-220:tabs(cost));row(500:tabs(alarms),500:tiles(2:p04,1:p05));phone(p05,runs)\"");
    CHECK_EQ_STR(test, kit_prop("Dock", "children"), "[\"Mark\",\"runsC\",\"costC\",\"alarmsC\",\"p04C\",\"p05C\"]");
    CHECK(test, kit_has("runsC_l001") && kit_has("costC_l001") && kit_has("p05C_l001"));
    CHECK(test, strstr(kit_sent(), "\"closed\":[{\"title\":\"runs_tab\",\"change\":\"add runs_tab\"},"
                                   "{\"title\":\"p06\",\"change\":\"add p06\"}]") != NULL);
    CHECK(test, kit_can_take("add p06 side left"));
    CHECK(test, !kit_can_take("add gone side left"));
    CHECK_EQ_I64(test, kit_show("left(280:tabs(cost));tabs(gone)"), A2UI_VIEW_OK);
    CHECK_EQ_STR(test, layout_shown(), "\"tabs(runs)\"");
}

static void t_the_closed_panels_can_be_added(ctest_t *test) {
    panels_kit_begin();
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
    panels_kit_begin();
    panels_kit_row("runs")->draw = draw_wrong;
    CHECK_EQ_I64(test, kit_show("tabs(runs)"), A2UI_VIEW_BAD_ARG);
    panels_kit_row("runs")->draw = draw_nothing;
    CHECK_EQ_I64(test, kit_show("tabs(runs)"), A2UI_VIEW_BAD_ARG);
    panels_kit_row("runs")->draw = draw_rows;
    panels_kit_row("runs")->scrolls = true;
    CHECK_EQ_I64(test, kit_show("tabs(runs)"), A2UI_VIEW_OK);
    CHECK_EQ_STR(test, kit_prop("runsC", "children"), "{\"path\":\"/runsC/rows\",\"componentId\":\"runsC_row\"}");
    CHECK_EQ_STR(test, kit_prop("runsC_row", "child"), "\"runsC_words\"");
    CHECK_EQ_U64(test, panels_kit_count("\"path\":\"/runsC/rows\",\"value\":[{"), 1);
}

static void t_only_a_panel_of_the_table_may_be_added(ctest_t *test) {
    panels_kit_begin();
    kit_table_ends_before("p04");
    CHECK(test, kit_can_take("add runs") && kit_can_take("add runs_tab left runs"));
    CHECK(test, !kit_can_take("add p04") && !kit_can_take("add ghost left runs"));
    CHECK(test, !kit_can_take("add") && !kit_can_take("add  runs"));
    CHECK(test, kit_can_take("close ghost") && kit_can_take("undo") && kit_can_take("share 1 300"));
}

static a2ui_view_rc_t draw_line(const void *context, a2ui_view_surface_t *out, a2ui_view_scratch_t *scratch) {
    a2ui_view_rc_t fault = a2ui_view_begin_component(out, core_str_from_cstr("Line"), core_str_from_cstr("Text"));
    if (fault == A2UI_VIEW_OK) fault = a2ui_view_prop_str(out, scratch, core_str_from_cstr("text"), core_str_from_cstr(context));
    return fault;
}

static void t_a_frame_stands_around_the_dock(ctest_t *test) {
    const panels_frame frame = {.children = "[\"Line\",\"Bar\",\"Dock\"]", .draw = draw_line, .context = "All is quiet", .parts = 1};
    panels_kit_begin();
    kit_frame(&frame);
    CHECK_EQ_I64(test, kit_show("tabs(runs)"), A2UI_VIEW_OK);
    CHECK_EQ_STR(test, kit_prop("root", "children"), "[\"Line\",\"Bar\",\"Dock\"]");
    CHECK_EQ_STR(test, kit_prop("Line", "text"), "\"All is quiet\"");
    CHECK(test, kit_has("runsC"));
    panels_kit_begin();
    CHECK_EQ_I64(test, kit_show("tabs(runs)"), A2UI_VIEW_OK);
    CHECK_EQ_STR(test, kit_prop("root", "children"), "[\"Bar\",\"Dock\"]");
}

static void t_a_frame_takes_its_parts_from_the_440(ctest_t *test) {
    panels_frame frame = {.children = "[\"Line\",\"Bar\",\"Dock\"]", .draw = draw_line, .context = "All is quiet", .parts = PANELS_PARTS_MAX - 2};
    panels_kit_begin();
    panels_kit_row("runs")->scrolls = true;
    kit_frame(&frame);
    CHECK_EQ_I64(test, kit_show("tabs(runs)"), A2UI_VIEW_OK);
    CHECK(test, kit_has("runsC_l001"));
    frame.parts++;
    kit_frame(&frame);
    CHECK_EQ_I64(test, kit_show("tabs(runs)"), A2UI_VIEW_OK);
    CHECK(test, !kit_has("runsC_l001"));
    CHECK_EQ_STR(test, kit_prop("runsC", "text"), "\"There is no room left on this page for this panel. Close another one.\"");
}

static void t_a_panel_behind_row_255_is_not_opened(ctest_t *test) {
    static panels_row rows[257];
    static panels_room room;
    static a2ui_view_surface_t out;
    static a2ui_view_scratch_t scratch;
    for (uint32_t index = 0; index < 257; index++) rows[index] = (panels_row){.name = "other"};
    rows[256].name = "late";
    const panels_page page = {.rows = rows, .row_count = 257, .room = &room, .layout = core_str_from_cstr("tabs(late)"),
                              .standard = core_str_from_cstr("tabs(late)")};
    CHECK(test, !panels_open(&page));
    CHECK_EQ_I64(test, panels_render(&page, &out, &scratch), A2UI_VIEW_BAD_ARG);
}

CTEST_SUITE("panels_page",
            {"runs_and_runs_tab_stand_on_one_page", t_runs_and_runs_tab_stand_on_one_page},
            {"a_content_that_does_not_scroll_stands_in_a_list", t_a_content_that_does_not_scroll_stands_in_a_list},
            {"a_panel_that_is_not_in_the_table_is_left_out", t_a_panel_that_is_not_in_the_table_is_left_out},
            {"a_text_of_640_bytes_is_shown_whole", t_a_text_of_640_bytes_is_shown_whole},
            {"panels_in_sides_and_tiles_are_open_too", t_panels_in_sides_and_tiles_are_open_too},
            {"the_closed_panels_can_be_added", t_the_closed_panels_can_be_added},
            {"a_panel_draws_only_under_its_own_name", t_a_panel_draws_only_under_its_own_name},
            {"only_a_panel_of_the_table_may_be_added", t_only_a_panel_of_the_table_may_be_added},
            {"a_frame_stands_around_the_dock", t_a_frame_stands_around_the_dock},
            {"a_frame_takes_its_parts_from_the_440", t_a_frame_takes_its_parts_from_the_440},
            {"a_panel_behind_row_255_is_not_opened", t_a_panel_behind_row_255_is_not_opened})
