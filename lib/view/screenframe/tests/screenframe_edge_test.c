#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/screendoc/tests/screendoc_kit.h"
#include "lib/view/screenframe/tests/screenframe_page_kit.h"

static const char edge_night[] = "\"one\":{\"read\":\"diary.upcoming\",\"rows\":40}";

static core_str_t edge_str(const char *words) {
    return core_str_from_cstr(words);
}

static page_kit *edge_kit(const char *sources, const char *parts, uint32_t count) {
    page_kit *kit = page_kit_begin(screendoc_kit_small(sources, parts));
    if (kit != NULL) kit->page.source_count = count;
    return kit;
}

static void edge_rows(page_kit *kit, uint32_t source, const char *unit, uint32_t count) {
    kit->sources[source].rows = page_kit_rows(unit, 0, count);
    kit->sources[source].state = SCREENFRAME_ROWS;
}

static page_kit *edge_posts(const char *unit, uint32_t count) {
    page_kit *kit = page_kit_begin(
        screendoc_kit_edited(page_kit_today(), (screendoc_kit_edit){"\"read\":\"desk.waiting\",\"rows\":8", "\"read\":\"desk.waiting\",\"rows\":40"}));
    edge_rows(kit, PAGE_KIT_WAITING, unit, count);
    return kit;
}

static void t_forty_rows_of_a_source_are_the_most(ctest_t *test) {
    page_kit *kit = page_kit_begin(page_kit_today());
    edge_rows(kit, PAGE_KIT_WAITING, page_kit_post, 40);
    CHECK(test, page_kit_write(kit) && page_kit_shown(kit, "waiting") > 0 && page_kit_part(kit, "_state__waiting") == NULL);
    edge_rows(kit, PAGE_KIT_WAITING, page_kit_post, 41);
    CHECK(test, page_kit_write(kit) && page_kit_shown(kit, "waiting") == 0 && page_kit_part(kit, "_state__waiting") != NULL);
}

static void t_rows_too_large_for_the_first_reading_are_shortened(ctest_t *test) {
    const char *words = screendoc_kit_repeated("w", 8000);
    const char *post = screendoc_kit_edited(page_kit_post, (screendoc_kit_edit){"\"beginning\":\"", screendoc_kit_joined("\"beginning\":\"", words, "")});
    page_kit *kit = edge_posts(post, 40);
    CHECK(test, page_kit_write(kit));
    CHECK_EQ_U64(test, page_kit_shown(kit, "waiting"), 2);
    CHECK_EQ_STR(test, page_kit_word(kit, "more__waiting"), "38 more posts wait.");
}

static const char *edge_drawn(uint32_t dividers) {
    const char *top = "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"list\",\"g\",\"h\"]},"
                      "{\"id\":\"list\",\"component\":\"Column\",\"children\":{\"path\":\"/one/rows\",\"componentId\":\"row\"}},"
                      "{\"id\":\"row\",\"component\":\"Column\",\"children\":[\"t0\",\"t1\",\"t2\",\"t3\",\"t4\",\"t5\",\"t6\"]}";
    const char *texts = screendoc_kit_repeated(",{\"id\":\"t#\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"title\"}}", 7);
    const char *first = screendoc_kit_repeated(",\"a#\"", 24);
    const char *second = screendoc_kit_repeated(",\"b#\"", dividers - 24);
    const char *groups = screendoc_kit_joined(screendoc_kit_joined(",{\"id\":\"g\",\"component\":\"Column\",\"children\":[", first + 1, "]}"),
                                              ",{\"id\":\"h\",\"component\":\"Column\",\"children\":[", screendoc_kit_joined(second + 1, "]}", ""));
    const char *lines = screendoc_kit_joined(screendoc_kit_repeated(",{\"id\":\"a#\",\"component\":\"Divider\"}", 24),
                                             screendoc_kit_repeated(",{\"id\":\"b#\",\"component\":\"Divider\"}", dividers - 24), "");
    return screendoc_kit_joined(screendoc_kit_joined(top, texts, ""), groups, lines);
}

static size_t edge_parts(const page_kit *kit) {
    return json_len(kit->parts) - 8 + page_kit_shown(kit, "one") * 8;
}

static void t_a_page_draws_at_most_380_parts(ctest_t *test) {
    page_kit *kit = edge_kit(edge_night, edge_drawn(44), 1);
    edge_rows(kit, 0, page_kit_night, 40);
    CHECK(test, page_kit_write(kit));
    CHECK_EQ_U64(test, page_kit_shown(kit, "one"), 40);
    CHECK_EQ_U64(test, edge_parts(kit), 380);
    kit = edge_kit(edge_night, edge_drawn(45), 1);
    edge_rows(kit, 0, page_kit_night, 40);
    CHECK(test, page_kit_write(kit));
    CHECK_EQ_U64(test, page_kit_shown(kit, "one"), 30);
}

static const char *edge_spoken(const char *line) {
    return screendoc_kit_joined(
        "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"list\",\"line\"]},"
        "{\"id\":\"list\",\"component\":\"Column\",\"children\":{\"path\":\"/one/rows\",\"componentId\":\"row\"}},"
        "{\"id\":\"row\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"day_words\"},"
        "\"@accessibility\":{\"description\":{\"@path\":\"title\"}}},{\"id\":\"line\",\"component\":\"Divider\"",
        line, "}");
}

static uint32_t edge_heard(const char *line) {
    const char *row = screendoc_kit_joined("{\"title\":\"", screendoc_kit_repeated("w", 140), "\",\"day_words\":\"Friday\"}");
    page_kit *kit = edge_kit(edge_night, edge_spoken(line), 1);
    if (kit == NULL) return 0;
    edge_rows(kit, 0, row, 40);
    return page_kit_write(kit) ? (uint32_t)page_kit_shown(kit, "one") : 0;
}

static void t_a_page_computes_at_most_5600_bytes_of_words(ctest_t *test) {
    CHECK_EQ_U64(test, edge_heard(""), 40);
    CHECK_EQ_U64(test, edge_heard(",\"@accessibility\":{\"description\":\"x\"}"), 30);
}

static void t_a_sentence_of_the_frame_has_at_most_4095_bytes(ctest_t *test) {
    page_kit *kit = page_kit_begin(page_kit_today());
    const char *words = screendoc_kit_repeated("w", 4090);
    edge_rows(kit, PAGE_KIT_WAITING, page_kit_post, 1);
    kit->sources[PAGE_KIT_WAITING].cut = true;
    kit->sources[PAGE_KIT_WAITING].many = (core_str_t){.ptr = words, .len = 4089};
    CHECK(test, page_kit_write(kit) && strstr(page_kit_lines(), "\"more__waiting\":\"More www") != NULL);
    kit->sources[PAGE_KIT_WAITING].many.len = 4090;
    CHECK(test, !page_kit_write(kit));
}

static void t_the_second_closed_source_speaks_when_the_first_is_asked_for(ctest_t *test) {
    page_kit *kit = edge_kit("\"one\":{\"read\":\"diary.upcoming\"},\"two\":{\"read\":\"diary.upcoming\"},\"three\":{\"read\":\"diary.upcoming\"}",
                             "{\"id\":\"root\",\"component\":\"Column\",\"children\":{\"path\":\"/one/may\",\"componentId\":\"line\"}},"
                             "{\"id\":\"line\",\"component\":\"Divider\"}", 3);
    kit->sources[0].state = SCREENFRAME_DENIED;
    kit->sources[1].state = SCREENFRAME_DENIED;
    CHECK(test, core_str_eq(kit->sources[0].area, kit->sources[1].area) && page_kit_write(kit));
    CHECK(test, page_kit_part(kit, "_state__one") == NULL && page_kit_part(kit, "_state__two") != NULL);
    CHECK_EQ_STR(test, page_kit_word(kit, "state__two"), "You do not have access to posting. An owner can give it to you: Linden.");
}

static void t_an_alert_drawn_twice_counts_once(ctest_t *test) {
    page_kit *kit = edge_kit("\"one\":{\"read\":\"desk.alerts\"},\"two\":{\"read\":\"desk.alerts\"}",
                             "{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"list\",\"again\"]},"
                             "{\"id\":\"list\",\"component\":\"Column\",\"children\":{\"path\":\"/one/rows\",\"componentId\":\"what\"}},"
                             "{\"id\":\"again\",\"component\":\"Column\",\"children\":{\"path\":\"/two/rows\",\"componentId\":\"same\"}},"
                             "{\"id\":\"what\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"what\"}},"
                             "{\"id\":\"same\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"what\"}}", 2);
    kit->page.alerts.state = SCREENFRAME_ROWS;
    kit->page.alerts.open = 2;
    edge_rows(kit, 0, page_kit_alert, 1);
    edge_rows(kit, 1, page_kit_alert, 1);
    CHECK(test, page_kit_write(kit));
    CHECK_EQ_STR(test, page_kit_word(kit, "alerts"), "1 alert needs you");
    edge_rows(kit, 1, page_kit_alert, 2);
    CHECK(test, page_kit_write(kit) && page_kit_part(kit, "_alerts") == NULL);
}

static void t_an_open_alert_is_never_beside_there_is_nothing(ctest_t *test) {
    page_kit *kit = page_kit_begin(page_kit_today());
    kit->page.alerts.state = SCREENFRAME_ROWS;
    kit->page.alerts.open = 3;
    CHECK(test, page_kit_write(kit) && page_kit_part(kit, "_nothing") == NULL);
    CHECK_EQ_STR(test, page_kit_word(kit, "alerts"), "3 alerts need you");
    kit->page.alerts.open = 0;
    CHECK(test, page_kit_write(kit) && page_kit_part(kit, "_nothing") != NULL);
}

static void t_the_advice_on_an_empty_page_is_the_callers(ctest_t *test) {
    page_kit *kit = page_kit_begin(page_kit_today());
    CHECK(test, page_kit_write(kit) && strstr(page_kit_lines(), "\"text\":\"There is nothing more here for you now.\"}") != NULL);
    kit->page.advice = edge_str("Ask the \"harbour\".");
    CHECK(test, page_kit_write(kit));
    CHECK(test, strstr(page_kit_lines(), "\"text\":\"There is nothing more here for you now. Ask the \\\"harbour\\\".\"}") != NULL);
}

static void t_a_name_loses_signs_nobody_sees(ctest_t *test) {
    page_kit *kit = page_kit_begin(page_kit_today());
    kit->page.person = edge_str("A\xE2\x80\xAEsh \xE2\x9D\xA4\xEF\xB8\x8F");
    kit->page.owners = edge_str("Lin\xE2\x80\xAE" "den");
    kit->page.maker = edge_str("\xE2\x80\xAE" "Birch");
    kit->page.made = edge_str("today");
    kit->sources[PAGE_KIT_SHIFTS].state = SCREENFRAME_DENIED;
    CHECK(test, page_kit_write(kit));
    CHECK_EQ_STR(test, page_kit_word(kit, "who"), "Signed in as Ash \xE2\x9D\xA4\xEF\xB8\x8F");
    CHECK_EQ_STR(test, page_kit_word(kit, "state__shifts"), "You do not have access to the rota. An owner can give it to you: Linden.");
    CHECK_EQ_STR(test, page_kit_word(kit, "made"), "This version was made by Birch, today.");
}

static bool edge_cut(uint32_t place) {
    static const char cut[] = "Ash \xD0";
    page_kit *kit = page_kit_begin(page_kit_today());
    screenframe_tab tabs[] = {{.screen = edge_str("today"), .title = edge_str("Today"), .icon = edge_str("home")},
                              {.screen = edge_str("week"), .title = edge_str(place == 1 ? cut : "Week"), .icon = edge_str("info")}};
    screenframe_note note = {.name = edge_str("late"), .words = edge_str(place == 2 ? cut : "Late")};
    kit->page.tabs = tabs;
    kit->page.tab_count = 2;
    kit->page.notes = &note;
    kit->page.note_count = 1;
    kit->page.person = edge_str(place == 0 ? cut : "Ash");
    kit->page.shown = edge_str(place == 3 ? cut : "ask");
    return page_kit_write(kit);
}

static void t_one_cut_letter_makes_the_whole_page_false(ctest_t *test) {
    for (uint32_t place = 0; place < 4; place++) CHECK(test, !edge_cut(place));
    CHECK(test, edge_cut(4));
}

CTEST_SUITE("screenframe_edge", {"forty_rows_of_a_source_are_the_most", t_forty_rows_of_a_source_are_the_most},
            {"rows_too_large_for_the_first_reading_are_shortened", t_rows_too_large_for_the_first_reading_are_shortened},
            {"a_page_draws_at_most_380_parts", t_a_page_draws_at_most_380_parts},
            {"a_page_computes_at_most_5600_bytes_of_words", t_a_page_computes_at_most_5600_bytes_of_words},
            {"a_sentence_of_the_frame_has_at_most_4095_bytes", t_a_sentence_of_the_frame_has_at_most_4095_bytes},
            {"the_second_closed_source_speaks_when_the_first_is_asked_for",
             t_the_second_closed_source_speaks_when_the_first_is_asked_for},
            {"an_alert_drawn_twice_counts_once", t_an_alert_drawn_twice_counts_once},
            {"an_open_alert_is_never_beside_there_is_nothing", t_an_open_alert_is_never_beside_there_is_nothing},
            {"the_advice_on_an_empty_page_is_the_callers", t_the_advice_on_an_empty_page_is_the_callers},
            {"a_name_loses_signs_nobody_sees", t_a_name_loses_signs_nobody_sees},
            {"one_cut_letter_makes_the_whole_page_false", t_one_cut_letter_makes_the_whole_page_false})
