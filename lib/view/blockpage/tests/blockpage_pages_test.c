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
    static const uint32_t widths[] = {320, 390, 600, 1280};
    for (size_t index = 0; index < sizeof widths / sizeof *widths; index++) {
        blockpage_kit *kit = pages_kit(1, widths[index]);
        CHECK(test, blockpage_kit_write(kit));
        CHECK_EQ_STR(test, blockpage_kit_children(kit, "_scroll"), "_head _notes _pages _b1 _quiet _who _answers");
        CHECK_EQ_STR(test, blockpage_kit_children(kit, "_pages"), "_page__0 _page__1 _page__2 _page__3 _page__4");
        CHECK(test, blockpage_kit_shows(kit, "{\"id\":\"_pages\",\"component\":\"Column\",\"children\":["));
        CHECK(test, core_str_eq(blockpage_kit_setting(kit, "_page__4__t", "text"), pages_str("Know-how")));
        CHECK(test, core_str_eq(blockpage_kit_setting(kit, "_page__0__t", "text"), pages_str("Tonight")));
        CHECK(test, blockpage_kit_shows(kit, "{\"id\":\"_page__4\",\"component\":\"Button\",\"variant\":\"borderless\",\"child\":\"_page__4__in\","
                                             "\"action\":{\"event\":{\"name\":\"_go./knowhow\",\"context\":{}}}}"));
    }
}

static void t_a_page_that_does_not_ask_is_as_it_was(ctest_t *test) {
    static const uint32_t widths[] = {390, 1280, 390, 1280};
    char sums[80] = "";
    for (uint32_t index = 0; index < sizeof widths / sizeof *widths; index++) {
        blockpage_kit *kit = pages_kit(index / 2, widths[index]);
        kit->page.lists_pages = false;
        kit->page.empty = pages_str("No other pages are set here yet.");
        CHECK(test, blockpage_kit_write(kit) && blockpage_kit_part(kit, "_pages") == NULL);
        strncat(sums, pages_sum(kit), 17);
        strncat(sums, " ", 2);
    }
    CHECK_EQ_STR(test, sums, "f49960fa08a0e8e7 aca493ae19161359 5e1f88a8f5b0c4d0 b6241e13b8b65f57 ");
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

static void t_only_sound_entries_are_listed_and_their_words_are_clean(ctest_t *test) {
    blockpage_kit *kit = pages_kit(0, 390);
    kit->entries[0].address = pages_str("nights");
    kit->entries[1].title = pages_str("\n");
    kit->entries[2].title = pages_str("My\nshi\u202efts [here](/bar)");
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_STR(test, blockpage_kit_children(kit, "_pages"), "_page__0 _page__1 _page__2");
    CHECK(test, core_str_eq(blockpage_kit_setting(kit, "_page__0__t", "text"), pages_str("My shifts [here](/bar)")));
    CHECK(test, blockpage_kit_shows(kit, "{\"id\":\"_page__0__t\",\"component\":\"Text\",\"weight\":1,\"juiVerbatim\":true,"));
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "_/quiet/0/text"), "Left out here: 2 entries of the menu.");
}

static void t_fifteen_pages_are_listed_and_the_sixteenth_is_told(ctest_t *test) {
    blockpage_kit *kit = pages_kit(0, 390);
    for (uint32_t index = 0; index < BLOCKPAGE_KIT_ENTRIES; index++) kit->entries[index] = kit->entries[3];
    kit->page.entry_count = 16;
    CHECK(test, blockpage_kit_write(kit));
    CHECK(test, blockpage_kit_part(kit, "_page__14") != NULL && blockpage_kit_part(kit, "_page__15") == NULL);
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "_/quiet/0/text"), "Left out here: 1 entry of the menu.");
}

CTEST_SUITE("blockpage_pages",
            {"every_page_of_the_menu_has_a_button_at_every_width", t_every_page_of_the_menu_has_a_button_at_every_width},
            {"a_page_that_does_not_ask_is_as_it_was", t_a_page_that_does_not_ask_is_as_it_was},
            {"a_page_with_pages_does_not_say_there_are_none", t_a_page_with_pages_does_not_say_there_are_none},
            {"one_page_is_listed_though_it_makes_no_menu", t_one_page_is_listed_though_it_makes_no_menu},
            {"only_sound_entries_are_listed_and_their_words_are_clean", t_only_sound_entries_are_listed_and_their_words_are_clean},
            {"fifteen_pages_are_listed_and_the_sixteenth_is_told", t_fifteen_pages_are_listed_and_the_sixteenth_is_told})
