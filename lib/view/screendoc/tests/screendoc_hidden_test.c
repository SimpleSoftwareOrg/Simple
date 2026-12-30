#include "ctest/ctest.h"
#include "lib/view/screendoc/tests/screendoc_kit.h"

typedef struct hidden_case {
    const char *way;
    uint64_t found;
} hidden_case;

static const char hidden_two[] = "{\"alerts\":{\"rows\":[{\"what\":\"The post waits\"},{\"what\":\"No picture\"}],\"none\":[],\"may\":[{}]}}";
static const char hidden_list[] =
    ",{\"id\":\"list\",\"component\":\"Column\",\"weight\":1,\"children\":{\"path\":\"/alerts/rows\",\"componentId\":\"row\"}},"
    "{\"id\":\"row\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"what\"}}";

static uint64_t hidden_found(ctest_t *test, const char *parts) {
    uint64_t found[SCREENDOC_SOURCES_MAX];
    CHECK_EQ_STR(test, screendoc_kit_reasons(screendoc_kit_small("\"alerts\":{\"read\":\"desk.alerts\"}", parts), "today"), "");
    static screendoc_feed feed;
    feed = screendoc_kit_feed(hidden_two);
    screendoc_found(screendoc_kit_read(), &feed, core_str_from_cstr("desk.alerts"), found);
    return found[0];
}

static void hidden_each(ctest_t *test, const hidden_case *cases, size_t count) {
    for (size_t index = 0; index < count; index++) {
        uint64_t found = hidden_found(test, screendoc_kit_joined(cases[index].way, hidden_list, ""));
        CHECK_EQ_U64(test, found, cases[index].found);
    }
}

static void t_alerts_squeezed_by_weights_do_not_count(ctest_t *test) {
    static const hidden_case cases[] = {
        {"{\"id\":\"root\",\"component\":\"Row\",\"children\":[\"calm\",\"in\"]},"
         "{\"id\":\"calm\",\"component\":\"Text\",\"text\":\"Nothing is stuck.\",\"weight\":9},"
         "{\"id\":\"in\",\"component\":\"Row\",\"weight\":1,\"children\":[\"gap\",\"list\"]},"
         "{\"id\":\"gap\",\"component\":\"Text\",\"text\":\" \",\"weight\":9}", 0},
        {"{\"id\":\"root\",\"component\":\"Row\",\"children\":[\"calm\",\"list\"]},{\"id\":\"calm\",\"component\":\"Text\",\"text\":\" \",\"weight\":9}", 0},
        {"{\"id\":\"root\",\"component\":\"Row\",\"children\":[\"in\"]},{\"id\":\"in\",\"component\":\"Row\",\"children\":[\"list\"]}", 0},
        {"{\"id\":\"root\",\"component\":\"Row\",\"children\":[\"list\"]}", 3},
    };
    hidden_each(test, cases, sizeof cases / sizeof *cases);
}

static void t_alerts_pushed_aside_do_not_count(ctest_t *test) {
    static const hidden_case cases[] = {
        {"{\"id\":\"root\",\"component\":\"Row\",\"children\":[\"long\",\"list\"]},"
         "{\"id\":\"long\",\"component\":\"Text\",\"text\":\"Nothing is stuck. All posts of "
         "this week have gone out as planned, and nobody has to do anything.\"}", 0},
        {"{\"id\":\"root\",\"component\":\"Row\",\"children\":[\"list\",\"long\"]},{\"id\":\"long\",\"component\":\"Text\",\"text\":\"x\"}", 0},
        {"{\"id\":\"root\",\"component\":\"Row\",\"children\":[\"line\",\"list\"]},{\"id\":\"line\",\"component\":\"Divider\"}", 0},
        {"{\"id\":\"root\",\"component\":\"Row\",\"children\":[\"mark\",\"list\"]},{\"id\":\"mark\",\"component\":\"Icon\",\"name\":\"warning\"}", 3},
        {"{\"id\":\"root\",\"component\":\"Row\",\"children\":[\"list\",\"mark\"]},{\"id\":\"mark\",\"component\":\"Icon\",\"name\":\"warning\"}", 3},
        {"{\"id\":\"root\",\"component\":\"Row\",\"children\":[\"mark\",\"list\"]},"
         "{\"id\":\"mark\",\"component\":\"Icon\",\"name\":\"warning\",\"weight\":9}", 0},
        {"{\"id\":\"root\",\"component\":\"Row\",\"children\":[\"mark\",\"more\",\"list\"]},{\"id\":\"mark\",\"component\":\"Icon\",\"name\":\"warning\"},"
         "{\"id\":\"more\",\"component\":\"Icon\",\"name\":\"warning\"}", 0},
        {"{\"id\":\"root\",\"component\":\"Row\",\"children\":[\"mark\",\"list\",\"long\"]},{\"id\":\"mark\",\"component\":\"Icon\",\"name\":\"warning\"},"
         "{\"id\":\"long\",\"component\":\"Text\",\"text\":\"x\"}", 0},
    };
    hidden_each(test, cases, sizeof cases / sizeof *cases);
    const char *names = screendoc_kit_joined("{\"id\":\"root\",\"component\":\"Row\",\"children\":[", screendoc_kit_repeated("\"e#\",", 14), "\"list\"]}");
    const char *icons = screendoc_kit_repeated(",{\"id\":\"e#\",\"component\":\"Icon\",\"name\":\"check\"}", 14);
    CHECK_EQ_U64(test, hidden_found(test, screendoc_kit_joined(names, icons, hidden_list)), 0);
}

static const char *hidden_cards(uint32_t count) {
    static const char *const last[] = {"", "", "{\"id\":\"c2\",\"component\":\"Column\",\"children\":[\"list\"]}",
        "{\"id\":\"c3\",\"component\":\"Column\",\"children\":[\"list\"]}", "{\"id\":\"c4\",\"component\":\"Column\",\"children\":[\"list\"]}"};
    static const char *const cards[] = {"{\"id\":\"root\",\"component\":\"Card\",\"child\":\"c1\"},",
    "{\"id\":\"c1\",\"component\":\"Card\",\"child\":\"c2\"},",
        "{\"id\":\"c2\",\"component\":\"Card\",\"child\":\"c3\"},", "{\"id\":\"c3\",\"component\":\"Card\",\"child\":\"c4\"},"};
    const char *all = "";
    for (uint32_t index = 0; index < count; index++) all = screendoc_kit_joined(all, cards[index], "");
    return screendoc_kit_joined(all, last[count], hidden_list);
}

static void t_alerts_in_more_than_two_cards_do_not_count(ctest_t *test) {
    CHECK_EQ_U64(test, hidden_found(test, hidden_cards(2)), 3);
    CHECK_EQ_U64(test, hidden_found(test, hidden_cards(3)), 0);
    CHECK_EQ_U64(test, hidden_found(test, hidden_cards(4)), 0);
}

static void t_alerts_inside_any_other_part_do_not_count(ctest_t *test) {
    static const hidden_case cases[] = {
        {"{\"id\":\"root\",\"component\":\"Row\",\"children\":{\"path\":\"/alerts/may\",\"componentId\":\"list\"}}", 0},
        {"{\"id\":\"root\",\"component\":\"Column\",\"children\":{\"path\":\"/alerts/may\",\"componentId\":\"list\"}}", 3},
        {"{\"id\":\"root\",\"component\":\"Button\",\"child\":\"in\",\"action\":{\"event\":{\"name\":\"screens.open\",\"context\":{\"screen\":\"week\"}}}},"
         "{\"id\":\"in\",\"component\":\"Column\",\"children\":[\"list\"]}", 0},
        {"{\"id\":\"root\",\"component\":\"Descriptions\",\"@catalogId\":\"io.github.simplesoftwareorg.jui.table.v1\",\"title\":\"All\",\"children\":[\"in\"]},"
         "{\"id\":\"in\",\"component\":\"DescriptionItem\",\"@catalogId\":\"io.github.simplesoftwareorg.jui.table.v1\",\"label\":\"x\",\"child\":\"list\"}", 0},
    };
    hidden_each(test, cases, sizeof cases / sizeof *cases);
    const char *across = "{\"id\":\"root\",\"component\":\"Row\",\"children\":{\"path\":\"/alerts/rows\",\"componentId\":\"row\"}},"
                         "{\"id\":\"row\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"what\"}}";
    CHECK_EQ_U64(test, hidden_found(test, across), 0);
    CHECK_EQ_U64(test, hidden_found(test, screendoc_kit_joined("{\"id\":\"root\",\"component\":\"Card\",\"child\":\"in\"},", "{\"id\":\"in\",\"component\":"
        "\"Column\",\"children\":{\"path\":\"/alerts/rows\",\"componentId\":\"one\"}},{\"id\":\"one\",\"component\":\"Card\",\"child\":\"top\"},"
        "{\"id\":\"top\",\"component\":\"Row\",\"children\":[\"mark\",\"row\"]},{\"id\":\"mark\",\"component\":\"Icon\",\"name\":\"warning\"},",
        "{\"id\":\"row\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"what\"},\"weight\":1}")), 3);
}

static const char *hidden_below(const char *text, const char *weights) {
    const char *first = screendoc_kit_joined("{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"top\",\"list\"]},{\"id\":\"top\",\"component\":\"Row\","
        "\"children\":[\"long\",\"gap\"]},{\"id\":\"long\",\"component\":\"Text\",\"text\":\"", text, "\"");
    return screendoc_kit_joined(first, weights, hidden_list);
}

static void t_alerts_under_a_long_text_in_a_narrow_place_do_not_count(ctest_t *test) {
    const char *narrow = ",\"weight\":1},{\"id\":\"gap\",\"component\":\"Text\",\"text\":\" \",\"weight\":9}";
    const char *wide = ",\"weight\":9},{\"id\":\"gap\",\"component\":\"Text\",\"text\":\" \",\"weight\":1}";
    const char *iconed = ",\"weight\":1},{\"id\":\"gap\",\"component\":\"Icon\",\"name\":\"check\"}";
    const char *even = "},{\"id\":\"gap\",\"component\":\"Text\",\"text\":\" \"}";
    CHECK_EQ_U64(test, hidden_found(test, hidden_below(screendoc_kit_repeated("word ", 23), narrow)), 0);
    CHECK_EQ_U64(test, hidden_found(test, hidden_below(screendoc_kit_repeated("word ", 23), wide)), 3);
    CHECK_EQ_U64(test, hidden_found(test, hidden_below(screendoc_kit_repeated("word ", 160), iconed)), 3);
    CHECK_EQ_U64(test, hidden_found(test, hidden_below(screendoc_kit_repeated("word ", 161), iconed)), 0);
    CHECK_EQ_U64(test, hidden_found(test, hidden_below(screendoc_kit_repeated("word ", 80), even)), 3);
    CHECK_EQ_U64(test, hidden_found(test, hidden_below(screendoc_kit_repeated("word ", 81), even)), 0);
}

static void t_no_setting_paints_or_covers_an_alert(ctest_t *test) {
    static const char *const settings[] = {"color", "background", "opacity", "height", "width", "margin", "zIndex", "position", "style", "hidden", "maxLines"};
    static const char *const covers[] = {"Modal", "Dialog", "Drawer", "Stack", "Overlay", "Popover", "Tabs", "Carousel", "Html", "Video"};
    const char *source = "\"alerts\":{\"read\":\"desk.alerts\"}";
    for (size_t index = 0; index < sizeof settings / sizeof *settings; index++) {
        const char *row = screendoc_kit_joined("{\"id\":\"root\",\"component\":\"Text\",\"text\":\"x\",\"", settings[index], "\":1}");
        CHECK(test, screendoc_kit_holds(screendoc_kit_reasons(screendoc_kit_small(source, row), "today"), ": is not known here."));
    }
    for (size_t index = 0; index < sizeof covers / sizeof *covers; index++) {
        const char *part = screendoc_kit_joined("{\"id\":\"root\",\"component\":\"", covers[index], "\",\"child\":\"list\"}");
        CHECK(test, screendoc_kit_holds(screendoc_kit_reasons(screendoc_kit_small(source, part), "today"), "\" cannot be used. Possible parts: "));
    }
}

CTEST_SUITE("screendoc_hidden", {"alerts_squeezed_by_weights_do_not_count", t_alerts_squeezed_by_weights_do_not_count},
            {"alerts_pushed_aside_do_not_count", t_alerts_pushed_aside_do_not_count},
            {"alerts_in_more_than_two_cards_do_not_count", t_alerts_in_more_than_two_cards_do_not_count},
            {"alerts_inside_any_other_part_do_not_count", t_alerts_inside_any_other_part_do_not_count},
            {"alerts_under_a_long_text_in_a_narrow_place_do_not_count", t_alerts_under_a_long_text_in_a_narrow_place_do_not_count},
            {"no_setting_paints_or_covers_an_alert", t_no_setting_paints_or_covers_an_alert})
