#include "ctest/ctest.h"
#include "lib/view/panels/tests/panels_kit.h"

static const char own_limit[] = "\"This panel has more parts or longer texts than it may have, so it is not shown.\"";
static const char no_room[] = "\"There is no room left on this page for this panel. Close another one.\"";

static const char sixteen[] = "row(500:tabs(runs,cost,alarms,p04,p05,p06,p07,p08),500:tabs(p09,p10,p11,p12,p13,p14,p15,p16))";

static void set(const char *name, uint32_t components, uint32_t drawn) {
    *kit_size_of(name) = (kit_size){.components = components, .drawn = drawn};
    panels_kit_row(name)->scrolls = true;
}

static void t_a_panel_with_one_part_too_many_becomes_a_sentence(ctest_t *test) {
    panels_kit_begin();
    set("runs", 10, 10);
    panels_kit_row("runs")->parts_max = 10;
    CHECK_EQ_I64(test, kit_show("tabs(runs,cost)"), A2UI_VIEW_OK);
    CHECK(test, kit_has("runsC_l009"));
    set("runs", 11, 10);
    CHECK_EQ_I64(test, kit_show("tabs(runs,cost)"), A2UI_VIEW_OK);
    CHECK_EQ_STR(test, kit_prop("runsC", "text"), own_limit);
    CHECK(test, !kit_has("runsC_l001"));
    CHECK(test, kit_has("costC_l001"));
    set("runs", 10, 11);
    CHECK_EQ_I64(test, kit_show("tabs(runs,cost)"), A2UI_VIEW_OK);
    CHECK_EQ_STR(test, kit_prop("runsC", "text"), own_limit);
}

static void t_the_list_around_a_content_counts_as_a_part(ctest_t *test) {
    panels_kit_begin();
    panels_kit_row("runs")->parts_max = 10;
    *kit_size_of("runs") = (kit_size){.components = 9, .drawn = 9};
    CHECK_EQ_I64(test, kit_show("tabs(runs)"), A2UI_VIEW_OK);
    CHECK(test, kit_has("runsC_Body"));
    *kit_size_of("runs") = (kit_size){.components = 10, .drawn = 9};
    CHECK_EQ_I64(test, kit_show("tabs(runs)"), A2UI_VIEW_OK);
    CHECK_EQ_STR(test, kit_prop("runsC", "text"), own_limit);
    *kit_size_of("runs") = (kit_size){.components = 9, .drawn = 10};
    CHECK_EQ_I64(test, kit_show("tabs(runs)"), A2UI_VIEW_OK);
    CHECK_EQ_STR(test, kit_prop("runsC", "text"), own_limit);
}

static void t_a_sum_over_440_components_becomes_a_sentence(ctest_t *test) {
    panels_kit_begin();
    set("runs", 240, 1);
    set("cost", 200, 1);
    CHECK_EQ_I64(test, kit_show("tabs(runs,cost)"), A2UI_VIEW_OK);
    CHECK(test, kit_has("runsC_l239") && kit_has("costC_l199"));
    set("cost", 201, 1);
    CHECK_EQ_I64(test, kit_show("tabs(runs,cost)"), A2UI_VIEW_OK);
    CHECK(test, kit_has("runsC_l239"));
    CHECK_EQ_STR(test, kit_prop("costC", "text"), no_room);
}

static void t_a_list_behind_another_tab_counts_its_rows(ctest_t *test) {
    panels_kit_begin();
    set("runs", 7, 7 + 48 * 5);
    set("cost", 193, 193);
    CHECK_EQ_I64(test, kit_show("row(500:tabs(cost*,runs),500:tabs(alarms))"), A2UI_VIEW_OK);
    CHECK_EQ_I64(test, kit_show("row(500:tabs(cost,runs),500:tabs(alarms))"), A2UI_VIEW_OK);
    CHECK_EQ_STR(test, kit_prop("alarmsC", "text"), no_room);
    panels_kit_begin();
    set("runs", 7, 7 + 48 * 5);
    set("cost", 194, 194);
    CHECK_EQ_I64(test, kit_show("tabs(cost,runs)"), A2UI_VIEW_OK);
    CHECK(test, kit_has("costC_l193"));
    CHECK_EQ_STR(test, kit_prop("runsC", "text"), no_room);
}

static void t_a_draw_past_the_storage_becomes_a_sentence(ctest_t *test) {
    panels_kit_begin();
    set("runs", 600, 600);
    panels_kit_row("runs")->parts_max = 1000;
    CHECK_EQ_I64(test, kit_show("tabs(runs,cost)"), A2UI_VIEW_OK);
    CHECK_EQ_STR(test, kit_prop("runsC", "text"), no_room);
    CHECK(test, kit_has("costC_l001"));
}

static void t_a_full_page_keeps_inside_the_limits_of_the_renderer(ctest_t *test) {
    panels_kit_begin();
    set("runs", 440, 440);
    CHECK_EQ_I64(test, kit_show("tabs(runs)"), A2UI_VIEW_OK);
    CHECK_EQ_I64(test, kit_show(sixteen), A2UI_VIEW_OK);
    CHECK(test, kit_has("runsC_l439"));
    CHECK_EQ_STR(test, kit_prop("p16C", "text"), no_room);
    CHECK_EQ_U64(test, kit_surface()->comp_count, 14 + 440 + 15);
}

static void t_a_text_too_long_to_send_becomes_a_sentence(ctest_t *test) {
    static const kit_size sizes[] = {
        {.components = 2, .drawn = 2, .signs = 70000},
        {.components = 2, .drawn = 2, .values = 1, .value_signs = 70000},
        {.components = 2, .drawn = 2, .values = 1, .value_signs = 65500},
        {.components = 430, .drawn = 430, .signs = 200},
    };
    for (size_t index = 0; index < sizeof sizes / sizeof sizes[0]; index++) {
        panels_kit_begin();
        *kit_size_of("runs") = sizes[index];
        CHECK_EQ_I64(test, kit_show("tabs(cost,runs)"), A2UI_VIEW_OK);
        CHECK_EQ_STR(test, kit_prop("runsC", "text"), own_limit);
        CHECK(test, kit_has("costC_l001"));
        CHECK_EQ_I64(test, kit_show("tabs(runs)"), A2UI_VIEW_OK);
        CHECK_EQ_U64(test, panels_kit_count("deleteSurface"), 0);
    }
    panels_kit_begin();
    *kit_size_of("runs") = (kit_size){.components = 2, .drawn = 2, .values = 1, .value_signs = 64000};
    CHECK_EQ_I64(test, kit_show("tabs(cost,runs)"), A2UI_VIEW_OK);
    CHECK(test, kit_has("runsC_l001"));
}

static void t_full_text_storage_leaves_the_page_standing(ctest_t *test) {
    uint32_t shown = 0;
    uint32_t rounds = 0;
    for (uint32_t signs = 1; signs < 4000; signs += 7) {
        panels_kit_begin();
        *kit_size_of("runs") = (kit_size){.components = 2, .drawn = 2, .values = 2, .value_signs = 63000};
        *kit_size_of("cost") = (kit_size){.components = 2, .drawn = 2, .signs = signs};
        CHECK_EQ_I64(test, kit_show("tabs(runs,cost,alarms,p04,p05)"), A2UI_VIEW_OK);
        CHECK(test, kit_has("runsC_l001"));
        shown += kit_has("costC_l001") ? 1u : 0u;
        rounds++;
    }
    CHECK(test, shown > 0 && shown < rounds);
}

static void t_full_data_rows_leave_the_page_standing(ctest_t *test) {
    panels_kit_begin();
    *kit_size_of("runs") = (kit_size){.components = 2, .drawn = 2, .values = 60};
    CHECK_EQ_I64(test, kit_show("tabs(runs,cost)"), A2UI_VIEW_OK);
    CHECK(test, kit_has("runsC_l001"));
    kit_size_of("runs")->values = 61;
    CHECK_EQ_I64(test, kit_show("tabs(runs,cost)"), A2UI_VIEW_OK);
    CHECK_EQ_STR(test, kit_prop("runsC", "text"), no_room);
    CHECK(test, kit_has("costC_l001"));
}

static uint32_t draw_props(panels_pen *pen, const void *context) {
    const kit_size *size = context;
    char key[] = "k0000";
    panels_part(pen, "", "Text");
    for (uint32_t prop = 0; prop < size->drawn; prop++) {
        for (uint32_t place = 4, rest = prop; place > 0; place--, rest /= 10) key[place] = (char)('0' + (int)(rest % 10));
        panels_prop(pen, key, "1");
    }
    return 1;
}

static void t_full_props_leave_the_page_standing(ctest_t *test) {
    for (uint32_t props = 1990; props < 2040; props++) {
        panels_kit_begin();
        panels_kit_row("runs")->draw = draw_props;
        kit_size_of("runs")->drawn = props;
        CHECK_EQ_I64(test, kit_show("tabs(runs,cost,alarms,p04,p05)"), A2UI_VIEW_OK);
        CHECK(test, kit_has("costC") && kit_has("p05C"));
    }
}

static void t_a_page_of_long_texts_can_always_be_sent(ctest_t *test) {
    uint32_t shown = 0;
    uint32_t longest = 0;
    for (uint32_t parts = 300; parts <= 420; parts += 2) {
        panels_kit_begin();
        *kit_size_of("runs") = (kit_size){.components = parts, .drawn = parts, .signs = 100};
        CHECK_EQ_I64(test, kit_show(sixteen), A2UI_VIEW_OK);
        CHECK(test, kit_has("costC") && kit_has("p16C"));
        if (!kit_has("runsC_l001")) continue;
        shown = parts;
        longest = kit_longest_line();
    }
    CHECK(test, shown > 300 && shown < 420);
    CHECK(test, longest > 64000 && longest <= A2UI_MAX_OUTBOUND_LINE);
}

static void t_a_page_that_grew_in_steps_can_be_sent_anew(ctest_t *test) {
    char layout[] = "tabs(runs,cost,p04)";
    panels_kit_begin();
    *kit_size_of("runs") = (kit_size){.components = 200, .drawn = 200, .signs = 140};
    *kit_size_of("cost") = (kit_size){.components = 200, .drawn = 200, .signs = 140};
    CHECK_EQ_I64(test, kit_show("tabs(runs)"), A2UI_VIEW_OK);
    CHECK_EQ_I64(test, kit_show("tabs(runs,cost)"), A2UI_VIEW_OK);
    for (uint32_t panel = 4; panel < 24; panel++) {
        layout[sizeof "tabs(runs,cost,p" - 1] = (char)('0' + (int)(panel / 10));
        layout[sizeof "tabs(runs,cost,p0" - 1] = (char)('0' + (int)(panel % 10));
        CHECK_EQ_I64(test, kit_show(layout), A2UI_VIEW_OK);
        CHECK(test, kit_has("runsC_l199"));
        CHECK_EQ_STR(test, kit_prop("costC", "text"), no_room);
    }
}

CTEST_SUITE("panels_limits",
            {"a_panel_with_one_part_too_many_becomes_a_sentence", t_a_panel_with_one_part_too_many_becomes_a_sentence},
            {"the_list_around_a_content_counts_as_a_part", t_the_list_around_a_content_counts_as_a_part},
            {"a_sum_over_440_components_becomes_a_sentence", t_a_sum_over_440_components_becomes_a_sentence},
            {"a_list_behind_another_tab_counts_its_rows", t_a_list_behind_another_tab_counts_its_rows},
            {"a_draw_past_the_storage_becomes_a_sentence", t_a_draw_past_the_storage_becomes_a_sentence},
            {"a_full_page_keeps_inside_the_limits_of_the_renderer", t_a_full_page_keeps_inside_the_limits_of_the_renderer},
            {"a_text_too_long_to_send_becomes_a_sentence", t_a_text_too_long_to_send_becomes_a_sentence},
            {"full_text_storage_leaves_the_page_standing", t_full_text_storage_leaves_the_page_standing},
            {"full_data_rows_leave_the_page_standing", t_full_data_rows_leave_the_page_standing},
            {"full_props_leave_the_page_standing", t_full_props_leave_the_page_standing},
            {"a_page_of_long_texts_can_always_be_sent", t_a_page_of_long_texts_can_always_be_sent},
            {"a_page_that_grew_in_steps_can_be_sent_anew", t_a_page_that_grew_in_steps_can_be_sent_anew})
