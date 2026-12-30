#include "ctest/ctest.h"
#include "lib/view/blockpage/tests/blockpage_kit.h"

enum { STRIP_LINES = 7 };

static blockpage_strip strip_told;
static core_str_t strip_lines[STRIP_LINES];

static core_str_t strip_str(const char *words) {
    return core_str_from_cstr(words);
}

static blockpage_kit *strip_page(uint32_t wide) {
    blockpage_kit *kit = blockpage_kit_begin(1);
    for (uint32_t index = 0; index < STRIP_LINES; index++) strip_lines[index] = strip_str("\"Loans\" stands higher.");
    strip_lines[0] = strip_str("Title: \"All ${loans}\", before \"Loans\"");
    strip_told = (blockpage_strip){.lines = strip_lines, .line_count = 2, .changes = 2, .number = strip_str("16"), .may_drop = true, .may_keep = true,
                                   .before = strip_str("/loans?try=16.before"), .after = strip_str("/loans?try=16")};
    kit->entries[0] = (blockpage_entry){.address = strip_str("/loans"), .title = strip_str("Loans"), .icon = strip_str("home")};
    kit->entries[1] = (blockpage_entry){.address = strip_str("/keys"), .title = strip_str("Keys"), .icon = strip_str("home"), .badge = 3, .counts = true};
    kit->page.entry_count = 2;
    kit->page.wide = wide;
    kit->page.strip = &strip_told;
    return kit;
}

static bool strip_has(const blockpage_kit *kit, const char *part) {
    return blockpage_kit_part(kit, part) != NULL;
}

static bool strip_plain(const blockpage_kit *kit, const char *part) {
    bool plain = false;
    return json_get_bool(json_obj_get(blockpage_kit_part(kit, part), strip_str("juiVerbatim")), &plain) && plain;
}

static void t_it_stands_above_the_bar_and_at_the_top_of_a_wide_page(ctest_t *test) {
    blockpage_kit *kit = strip_page(390);
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_STR(test, blockpage_kit_children(kit, "root"), "_scroll _try__list _try _menu");
    kit = strip_page(1280);
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_STR(test, blockpage_kit_children(kit, "root"), "_try _try__list _wide");
    CHECK_EQ_STR(test, blockpage_kit_children(kit, "_wide"), "_side _middle");
}

static void t_a_page_without_a_try_says_nothing_of_it(ctest_t *test) {
    blockpage_kit *kit = strip_page(390);
    kit->page.strip = NULL;
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_STR(test, blockpage_kit_children(kit, "root"), "_scroll _menu");
    CHECK(test, !blockpage_kit_shows(kit, "_try") && !blockpage_kit_shows(kit, "\"try\""));
}

static void t_the_width_gives_one_row_or_two_or_more(ctest_t *test) {
    static const struct {
        uint32_t wide;
        uint32_t changes;
        const char *rows;
        const char *first;
    } forms[] = {{1280, 3, "_try__one _try__more", "_try__left _try__ends"},
                 {600, 12, "_try__one _try__more", "_try__left _try__ends"},
                 {599, 12, "_try__one _try__more _try__two", "_try__says _try__ends"},
                 {380, 9, "_try__one _try__more _try__two", "_try__says _try__ends"},
                 {419, 10, "_try__one _try__more _try__pick _try__two", "_try__says _try__what"},
                 {360, 3, "_try__one _try__more _try__pick _try__two", "_try__says _try__what"}};
    for (size_t index = 0; index < sizeof forms / sizeof *forms; index++) {
        blockpage_kit *kit = strip_page(forms[index].wide);
        strip_told.changes = forms[index].changes;
        CHECK(test, blockpage_kit_write(kit));
        CHECK_EQ_STR(test, blockpage_kit_children(kit, "_try__in"), forms[index].rows);
        CHECK_EQ_STR(test, blockpage_kit_children(kit, "_try__one"), forms[index].first);
        CHECK_EQ_STR(test, blockpage_kit_children(kit, "_try__pick"), "_try__before _try__after");
        CHECK_EQ_STR(test, blockpage_kit_children(kit, "_try__deeds"), "_try__drop _try__keep");
    }
}

static void t_it_says_which_side_is_shown(ctest_t *test) {
    blockpage_kit *kit = strip_page(390);
    CHECK(test, blockpage_kit_write(kit));
    CHECK(test, core_str_eq(blockpage_kit_setting(kit, "_try__says", "text"), strip_str("Trying: you see the new version")));
    CHECK(test, blockpage_kit_shows(kit, "\"label\":\"After, shown now\"") && blockpage_kit_shows(kit, "\"label\":\"Show Before\""));
    CHECK(test, blockpage_kit_shows(kit, "{\"to\":\"/loans?try=16.before\",\"turn\":true}"));
    kit = strip_page(390);
    strip_told.shows_before = true;
    CHECK(test, blockpage_kit_write(kit));
    CHECK(test, core_str_eq(blockpage_kit_setting(kit, "_try__says", "text"), strip_str("Trying: you see what everybody has now")));
    CHECK(test, blockpage_kit_shows(kit, "\"label\":\"Before, shown now\"") && blockpage_kit_shows(kit, "\"label\":\"Show After\""));
}

static void t_only_what_may_be_pressed_is_drawn(ctest_t *test) {
    blockpage_kit *kit = strip_page(390);
    strip_told.may_keep = false;
    strip_told.warns = strip_str("Somebody has changed this page since.");
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_STR(test, blockpage_kit_children(kit, "_try__deeds"), "_try__drop");
    CHECK(test, !blockpage_kit_shows(kit, "screens.keep") && blockpage_kit_shows(kit, "\"name\":\"screens.drop\",\"context\":{\"number\":\"16\"}"));
    CHECK_EQ_STR(test, blockpage_kit_children(kit, "_try__more"), "_try__where _try__warns");
    kit = strip_page(390);
    strip_told.may_drop = strip_told.may_keep = false;
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_STR(test, blockpage_kit_children(kit, "_try__deeds"), "");
    CHECK(test, !blockpage_kit_shows(kit, "screens."));
}

static void t_the_list_is_plain_text(ctest_t *test) {
    blockpage_kit *kit = strip_page(390);
    strip_told.reason = strip_str("Why: ${loans} [here](/keys)");
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "_/try/0/text"), "Title: \"All ${loans}\", before \"Loans\"");
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "_/try/1/text"), "\"Loans\" stands higher.");
    CHECK(test, blockpage_kit_at(kit, "_/try/2") == NULL);
    CHECK_EQ_STR(test, blockpage_kit_children(kit, "_try__list"), "_try__rule _try__lines _try__why");
    CHECK(test, core_str_eq(blockpage_kit_setting(kit, "_try__why", "text"), strip_told.reason));
    CHECK(test, strip_plain(kit, "_try__why"));
    CHECK(test, strip_plain(kit, "_try__row"));
    CHECK(test, json_obj_get(blockpage_kit_part(kit, "_try__lines"), strip_str("weight")) == NULL);
}

static void t_a_long_list_scrolls(ctest_t *test) {
    blockpage_kit *kit = strip_page(390);
    strip_told.line_count = STRIP_LINES;
    CHECK(test, blockpage_kit_write(kit));
    CHECK(test, json_obj_get(blockpage_kit_part(kit, "_try__lines"), strip_str("weight")) != NULL);
    CHECK(test, json_obj_get(blockpage_kit_part(kit, "_try__list"), strip_str("weight")) != NULL);
}

static void t_the_count_is_said_and_none_is_no_zero(ctest_t *test) {
    static const struct {
        uint32_t changes;
        const char *says;
    } counts[] = {{0, "\"then\":\"What changes \u25be\""}, {1, "\"then\":\"1 change \u25be\""}, {12, "\"then\":\"12 changes \u25be\""}};
    for (size_t index = 0; index < sizeof counts / sizeof *counts; index++) {
        blockpage_kit *kit = strip_page(390);
        strip_told.changes = counts[index].changes;
        CHECK(test, blockpage_kit_write(kit));
        CHECK(test, blockpage_kit_shows(kit, counts[index].says));
    }
}

static void t_the_pages_where_it_differs_are_links(ctest_t *test) {
    blockpage_kit *kit = strip_page(390);
    strip_told.says = strip_str("Nothing differs on this page. It differs on:");
    strip_told.ways[0] = (blockpage_strip_way){.address = strip_str("/keys?try=16"), .title = strip_str("Keys")};
    strip_told.ways[1] = (blockpage_strip_way){.title = strip_str("and 3 more pages")};
    strip_told.way_count = 2;
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_STR(test, blockpage_kit_children(kit, "_try__where"), "_try__here _try__way0 _try__way1");
    CHECK(test, core_str_eq(blockpage_kit_setting(kit, "_try__way0", "component"), strip_str("Button")));
    CHECK(test, core_str_eq(blockpage_kit_setting(kit, "_try__way1", "component"), strip_str("Text")));
    CHECK(test, blockpage_kit_shows(kit, "\"name\":\"_go\",\"context\":{\"to\":\"/keys?try=16\"}"));
    kit = strip_page(390);
    strip_told.ways[0] = (blockpage_strip_way){.address = strip_str("/keys?try=16"), .title = strip_str("Keys")};
    strip_told.way_count = 1;
    CHECK(test, blockpage_kit_write(kit) && strip_has(kit, "_try__way0"));
    CHECK_EQ_STR(test, blockpage_kit_children(kit, "_try__where"), "_try__way0");
}

static void t_a_changed_entry_keeps_its_name_and_its_count(ctest_t *test) {
    static const uint32_t widths[] = {360, 390, 1280};
    for (size_t index = 0; index < sizeof widths / sizeof *widths; index++) {
        blockpage_kit *kit = strip_page(widths[index]);
        kit->entries[0].mark = BLOCKPAGE_CHANGED;
        kit->entries[1].mark = BLOCKPAGE_NEW;
        CHECK(test, blockpage_kit_write(kit));
        CHECK(test, core_str_eq(blockpage_kit_setting(kit, "_go__0", "label"), strip_str("Loans")));
        CHECK(test, core_str_eq(blockpage_kit_setting(kit, "_go__0", "badge"), strip_str("\u2022")));
        CHECK(test, blockpage_kit_shows(kit, "\"label\":\"Loans, changed\"") && blockpage_kit_shows(kit, "\"label\":\"Keys, changed\""));
        CHECK(test, blockpage_kit_shows(kit, "\"3 \u2022\""));
    }
}

static void t_the_mark_of_a_block_is_a_word(ctest_t *test) {
    static const struct {
        uint8_t mark;
        const char *title;
        const char *alone;
    } marks[] = {{BLOCKPAGE_NEW, "### Coming nights \u00b7 New", "New"},
                 {BLOCKPAGE_MOVED, "### Coming nights \u00b7 Moved", "Moved"},
                 {BLOCKPAGE_CHANGED, "### Coming nights \u00b7 Changed", "Changed"}};
    for (size_t index = 0; index < sizeof marks / sizeof *marks; index++) {
        blockpage_kit *kit = strip_page(390);
        kit->blocks[0].mark = marks[index].mark;
        CHECK(test, blockpage_kit_write(kit));
        CHECK_EQ_STR(test, blockpage_kit_words(kit, "b1/_title"), marks[index].title);
        CHECK(test, !strip_has(kit, "_b1__mark"));
        kit = strip_page(390);
        kit->blocks[0].mark = marks[index].mark;
        kit->blocks[0].self_titled = true;
        CHECK(test, blockpage_kit_write(kit));
        CHECK(test, core_str_eq(blockpage_kit_setting(kit, "_b1__mark", "text"), strip_str(marks[index].alone)));
    }
}

CTEST_SUITE("blockpage_strip", {"it_stands_above_the_bar_and_at_the_top_of_a_wide_page", t_it_stands_above_the_bar_and_at_the_top_of_a_wide_page},
            {"a_page_without_a_try_says_nothing_of_it", t_a_page_without_a_try_says_nothing_of_it},
            {"the_width_gives_one_row_or_two_or_more", t_the_width_gives_one_row_or_two_or_more},
            {"it_says_which_side_is_shown", t_it_says_which_side_is_shown},
            {"only_what_may_be_pressed_is_drawn", t_only_what_may_be_pressed_is_drawn},
            {"the_list_is_plain_text", t_the_list_is_plain_text},
            {"a_long_list_scrolls", t_a_long_list_scrolls},
            {"the_count_is_said_and_none_is_no_zero", t_the_count_is_said_and_none_is_no_zero},
            {"the_pages_where_it_differs_are_links", t_the_pages_where_it_differs_are_links},
            {"a_changed_entry_keeps_its_name_and_its_count", t_a_changed_entry_keeps_its_name_and_its_count},
            {"the_mark_of_a_block_is_a_word", t_the_mark_of_a_block_is_a_word})
