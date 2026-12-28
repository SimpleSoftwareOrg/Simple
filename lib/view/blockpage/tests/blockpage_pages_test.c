#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256.h"
#include "lib/view/blockpage/tests/blockpage_kit.h"

static core_str_t pages_str(const char *words) {
    return core_str_from_cstr(words);
}

static blockpage_kit *pages_kit(uint32_t blocks, uint32_t wide) {
    static const char *const addresses[] = {"/", "/nights", "/shifts", "/bar", "/knowhow"};
    static const char *const titles[] = {"Tonight", "Nights", "My shifts", "Bar", "Know-how"};
    blockpage_kit *kit = blockpage_kit_begin(blocks);
    for (uint32_t index = 0; index < sizeof titles / sizeof *titles; index++) {
        kit->entries[index] = (blockpage_entry){.address = pages_str(addresses[index]), .title = pages_str(titles[index]), .icon = pages_str("home")};
    }
    kit->page.entry_count = sizeof titles / sizeof *titles;
    kit->page.wide = wide;
    kit->page.lists_pages = true;
    return kit;
}

static const char *pages_sum(const blockpage_kit *kit) {
    static char words[17];
    uint8_t sum[SHA256_BYTES];
    if (!sha256_of(kit->lines, strlen(kit->lines), sum)) return "";
    for (size_t index = 0; index < 8; index++) (void)snprintf(words + index * 2, 3, "%02x", sum[index]);
    return words;
}

static void t_every_page_of_the_menu_has_a_button_at_every_width(ctest_t *test) {
    static const struct {
        uint32_t wide;
        const char *scroll;
        const char *pages;
    } cases[] = {
        {320, "_head _notes _pages _b1 _quiet _who _answers", "_page__0 _page__1"},
        {359, "_head _notes _pages _b1 _quiet _who _answers", "_page__0 _page__1"},
        {360, "_head _notes _pages _b1 _quiet _who _answers", "_page__0"},
        {599, "_head _notes _pages _b1 _quiet _who _answers", "_page__0"},
        {600, "_head _notes _b1 _quiet _answers", NULL},
        {1280, "_head _notes _b1 _quiet _answers", NULL},
    };
    for (size_t index = 0; index < sizeof cases / sizeof *cases; index++) {
        blockpage_kit *kit = pages_kit(1, cases[index].wide);
        CHECK(test, blockpage_kit_write(kit));
        CHECK_EQ_STR(test, blockpage_kit_children(kit, "_scroll"), cases[index].scroll);
        if (cases[index].pages == NULL) {
            CHECK(test, blockpage_kit_part(kit, "_pages") == NULL && blockpage_kit_part(kit, "_who") != NULL);
            continue;
        }
        CHECK_EQ_STR(test, blockpage_kit_children(kit, "_pages"), cases[index].pages);
        CHECK(test, core_str_eq(blockpage_kit_setting(kit, "_page__0__t", "text"),
                                pages_str(cases[index].wide < 360 ? "Bar" : "Know-how")));
    }
}

static void t_a_page_that_does_not_ask_is_as_it_was(ctest_t *test) {
    static const uint32_t widths[] = {390, 1280, 390, 1280};
    static const char *const wanted[] = {"36108d2d57e15444", "24aa68c393459821", "fb5a4fb3e37e0621", "4551d5ff83cc8528"};
    for (uint32_t index = 0; index < sizeof widths / sizeof *widths; index++) {
        blockpage_kit *kit = pages_kit(index / 2, widths[index]);
        kit->page.lists_pages = false;
        kit->page.empty = pages_str("No other pages are set here yet.");
        CHECK(test, blockpage_kit_write(kit) && blockpage_kit_part(kit, "_pages") == NULL);
        CHECK_EQ_STR(test, pages_sum(kit), wanted[index]);
    }
}

static void t_a_page_with_pages_does_not_say_there_are_none(ctest_t *test) {
    blockpage_kit *kit = pages_kit(0, 390);
    kit->page.empty = pages_str("No other pages are set here yet.");
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_U64(test, json_len(blockpage_kit_at(kit, "_/quiet")), 0);
    kit->page.entry_count = 0;
    CHECK(test, blockpage_kit_write(kit) && blockpage_kit_part(kit, "_pages") == NULL);
    CHECK_EQ_STR(test, blockpage_kit_children(kit, "_scroll"), "_head _notes _quiet _who _answers");
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "_/quiet/0/text"), "No other pages are set here yet.");
}

static void t_one_page_is_listed_though_it_makes_no_menu(ctest_t *test) {
    blockpage_kit *kit = pages_kit(0, 390);
    kit->page.entry_count = 1;
    CHECK(test, blockpage_kit_write(kit) && blockpage_kit_part(kit, "_menu") == NULL);
    CHECK_EQ_STR(test, blockpage_kit_children(kit, "_pages"), "_page__0");
}

static void t_three_and_twelve_pages_leave_every_page_reachable(ctest_t *test) {
    static const char *const names[] = {"/p0", "/p1", "/p2", "/p3", "/p4", "/p5", "/p6", "/p7", "/p8", "/p9", "/p10", "/p11"};
    static const uint32_t widths[] = {320, 359, 360, 599, 600};
    for (size_t wide_idx = 0; wide_idx < sizeof widths / sizeof *widths; wide_idx++) {
        uint32_t wide = widths[wide_idx];
        blockpage_kit *kit = blockpage_kit_begin(0);
        for (uint32_t index = 0; index < 3; index++) {
            kit->entries[index] = (blockpage_entry){.address = pages_str(names[index]), .title = pages_str("Page")};
        }
        kit->page.entry_count = 3;
        kit->page.wide = wide;
        kit->page.lists_pages = true;
        CHECK(test, blockpage_kit_write(kit) && blockpage_kit_part(kit, "_pages") == NULL);
        for (uint32_t index = 0; index < 12; index++) {
            kit->entries[index] = (blockpage_entry){.address = pages_str(names[index]), .title = pages_str("Page")};
        }
        kit->page.entry_count = 12;
        CHECK(test, blockpage_kit_write(kit));
        for (uint32_t index = 0; index < 12; index++) {
            char action[32];
            (void)snprintf(action, sizeof action, "\"_go.%s\"", names[index]);
            CHECK(test, blockpage_kit_shows(kit, action));
        }
        CHECK(test, (wide >= 600) == (blockpage_kit_part(kit, "_pages") == NULL));
    }
}

static void t_only_sound_entries_are_listed_and_their_words_are_clean(ctest_t *test) {
    blockpage_kit *kit = pages_kit(0, 390);
    kit->entries[0].address = pages_str("nights");
    kit->entries[1].title = pages_str("\n");
    kit->entries[2].title = pages_str("My\nshi\u202efts [here](/bar)");
    CHECK(test, blockpage_kit_write(kit));
    CHECK(test, blockpage_kit_part(kit, "_pages") == NULL);
    CHECK(test, core_str_eq(blockpage_kit_setting(kit, "_go__0", "label"), pages_str("My shifts [here](/bar)")));
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "_/quiet/0/text"), "There is nothing on this page yet.");
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "_/quiet/1/text"), "This page is too full to show everything. Left out: entries of the menu.");
}

static void t_fifteen_pages_are_listed_and_the_sixteenth_is_told(ctest_t *test) {
    blockpage_kit *kit = pages_kit(0, 390);
    for (uint32_t index = 0; index < BLOCKPAGE_KIT_ENTRIES; index++) kit->entries[index] = kit->entries[3];
    kit->page.entry_count = 16;
    CHECK(test, blockpage_kit_write(kit));
    CHECK(test, blockpage_kit_part(kit, "_page__10") != NULL && blockpage_kit_part(kit, "_page__11") == NULL);
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "_/quiet/0/text"), "This page is too full to show everything. Left out: entries of the menu.");
}

CTEST_SUITE("blockpage_pages",
            {"every_page_of_the_menu_has_a_button_at_every_width", t_every_page_of_the_menu_has_a_button_at_every_width},
            {"a_page_that_does_not_ask_is_as_it_was", t_a_page_that_does_not_ask_is_as_it_was},
            {"a_page_with_pages_does_not_say_there_are_none", t_a_page_with_pages_does_not_say_there_are_none},
            {"one_page_is_listed_though_it_makes_no_menu", t_one_page_is_listed_though_it_makes_no_menu},
            {"three_and_twelve_pages_leave_every_page_reachable", t_three_and_twelve_pages_leave_every_page_reachable},
            {"only_sound_entries_are_listed_and_their_words_are_clean", t_only_sound_entries_are_listed_and_their_words_are_clean},
            {"fifteen_pages_are_listed_and_the_sixteenth_is_told", t_fifteen_pages_are_listed_and_the_sixteenth_is_told})
