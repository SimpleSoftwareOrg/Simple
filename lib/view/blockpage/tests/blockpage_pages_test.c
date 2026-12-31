#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256.h"
#include "lib/view/blockpage/tests/blockpage_kit.h"
#include "lib/view/screendoc/tests/screendoc_kit.h"

enum { PAGES_FORTY = 40, PAGES_PATH_BYTES = 16, PAGES_LONG_BYTES = 200, PAGES_HEAVY = 18 };

static blockpage_entry pages_forty[PAGES_FORTY];
static char pages_paths[PAGES_FORTY][PAGES_PATH_BYTES];
static char pages_long_says[PAGES_LONG_BYTES];
static char pages_saved_lines[BLOCKPAGE_BUFFER_BYTES];

static core_str_t pages_str(const char *words) {
    return core_str_from_cstr(words);
}

static core_str_t pages_key_str(const json_value_t *obj, const char *key) {
    core_str_t text = {0};
    (void)json_get_str(json_obj_get(obj, pages_str(key)), &text);
    return text;
}

static bool pages_is(const blockpage_kit *kit, const char *name, const char *key, const char *word) {
    return core_str_eq(blockpage_kit_setting(kit, name, key), pages_str(word));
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
        CHECK(test, pages_is(kit, "_pages", "component", "Card") && pages_is(kit, "_pages", "child", "_pages__in"));
        CHECK_EQ_STR(test, blockpage_kit_children(kit, "_pages__in"), cases[index].pages);
        CHECK(test, pages_is(kit, "_page__0__t", "text", cases[index].wide < 360 ? "Bar" : "Know-how"));
    }
}

static const char *pages_not_asked(uint32_t kind, uint32_t wide) {
    blockpage_kit *kit = pages_kit(kind, wide);
    kit->page.lists_pages = false;
    kit->page.empty = pages_str("No other pages are set here yet.");
    if (!blockpage_kit_write(kit) || blockpage_kit_part(kit, "_pages") != NULL) return "not written";
    return pages_sum(kit);
}

static void t_a_phone_page_that_does_not_ask(ctest_t *test) { CHECK_EQ_STR(test, pages_not_asked(0, 390), "a370687ef301803c"); }

static void t_a_wide_page_that_does_not_ask(ctest_t *test) { CHECK_EQ_STR(test, pages_not_asked(0, 1280), "92ab3ba03d52ccb3"); }

static void t_a_second_phone_page_that_does_not_ask(ctest_t *test) { CHECK_EQ_STR(test, pages_not_asked(1, 390), "f10d51fb0e432845"); }

static void t_a_second_wide_page_that_does_not_ask(ctest_t *test) { CHECK_EQ_STR(test, pages_not_asked(1, 1280), "a4b1a75a32b51502"); }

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
    CHECK(test, pages_is(kit, "_pages", "component", "Card") && pages_is(kit, "_pages", "child", "_pages__in"));
    CHECK_EQ_STR(test, blockpage_kit_children(kit, "_pages__in"), "_page__0");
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
    CHECK(test, pages_is(kit, "_go__0", "label", "My shifts [here](/bar)"));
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

static void t_an_entry_without_a_line_has_no_empty_line(ctest_t *test) {
    blockpage_kit *kit = pages_kit(0, 320);
    kit->entries[3].says = (core_str_t){0};
    kit->entries[4].says = pages_str("\n\u200b");
    CHECK(test, blockpage_kit_write(kit));
    CHECK(test, blockpage_kit_part(kit, "_page__0__s") == NULL && blockpage_kit_part(kit, "_page__1__s") == NULL);
    CHECK_EQ_STR(test, blockpage_kit_children(kit, "_page__0__in"), "_page__0__t _page__0__go");
    CHECK_EQ_STR(test, blockpage_kit_children(kit, "_page__1__in"), "_page__1__t _page__1__go");
    CHECK(test, json_obj_get(blockpage_kit_part(kit, "_page__0"), pages_str("@accessibility")) == NULL);
}

static uint32_t pages_list_cards(const blockpage_kit *kit) {
    uint32_t cards = 0;
    for (size_t index = 0; index < json_len(kit->parts); index++) {
        const json_value_t *part = json_at(kit->parts, index);
        core_str_t name = pages_key_str(part, "id");
        if (!core_str_eq(pages_key_str(part, "component"), pages_str("Card"))) continue;
        if (core_str_eq(name, pages_str("_note")) || core_str_eq(name, pages_str("_answer"))) continue;
        cards++;
    }
    return cards;
}

static void t_the_list_stands_in_one_card(ctest_t *test) {
    blockpage_kit *kit = pages_kit(0, 320);
    kit->entries[3].says = pages_str("The menu, and what waits for the till");
    kit->entries[4].says = pages_str("How we run the bar and the door");
    CHECK(test, blockpage_kit_write(kit));
    CHECK(test, pages_is(kit, "_pages", "component", "Card") && pages_is(kit, "_pages", "child", "_pages__in"));
    CHECK(test, pages_is(kit, "_pages__in", "component", "Column"));
    CHECK(test, json_obj_get(blockpage_kit_part(kit, "_pages__in"), pages_str("juiRows")) != NULL);
    CHECK(test, pages_is(kit, "_page__0__go", "component", "Icon") && pages_is(kit, "_page__0__go", "name", "arrowForward"));
    CHECK(test, pages_is(kit, "_page__0__go", "juiTone", "quiet"));
    CHECK_EQ_U64(test, pages_list_cards(kit), 1);
}

static void t_no_page_left_no_card(ctest_t *test) {
    blockpage_kit *kit = pages_kit(0, 600);
    CHECK(test, blockpage_kit_write(kit) && blockpage_kit_part(kit, "_pages") == NULL && blockpage_kit_part(kit, "_pages__in") == NULL);
    CHECK_EQ_U64(test, pages_list_cards(kit), 0);
    kit = pages_kit(0, 390);
    kit->page.entry_count = 4;
    CHECK(test, blockpage_kit_write(kit) && blockpage_kit_part(kit, "_pages") == NULL);
    CHECK_EQ_U64(test, pages_list_cards(kit), 0);
    kit->page.entry_count = 0;
    CHECK(test, blockpage_kit_write(kit) && blockpage_kit_part(kit, "_pages") == NULL);
    CHECK_EQ_U64(test, pages_list_cards(kit), 0);
}

static void pages_forty_notes(blockpage_kit *kit) {
    static blockpage_note notes[BLOCKPAGE_NOTES];
    static char note_names[BLOCKPAGE_NOTES][BLOCKPAGE_NAME_BYTES];
    static char note_words[BLOCKPAGE_WORDS_BYTES];
    memset(note_words, 'n', sizeof note_words);
    for (uint32_t index = 0; index < BLOCKPAGE_NOTES; index++) {
        memset(note_names[index], 'a' + (int)index, BLOCKPAGE_NAME_BYTES);
        notes[index] = (blockpage_note){.name = {.ptr = note_names[index], .len = BLOCKPAGE_NAME_BYTES},
                                        .words = {.ptr = note_words, .len = BLOCKPAGE_WORDS_BYTES}};
    }
    kit->page.owners = (core_str_t){.ptr = note_words, .len = BLOCKPAGE_WORDS_BYTES};
    kit->page.notes = notes;
    kit->page.note_count = BLOCKPAGE_NOTES;
}

static void pages_forty_heavy(blockpage_kit *kit) {
    static char heavy_doc[SCREENDOC_BYTES_MAX];
    const char *made = screendoc_kit_heavy(PAGES_HEAVY);
    memcpy(heavy_doc, made, strlen(made) + 1);
    kit->documents[0] = kit->documents[1] = heavy_doc;
    pages_forty_notes(kit);
}

static blockpage_kit *pages_forty_kit(size_t says_len, bool heavy) {
    static char long_path[BLOCKPAGE_ADDRESS_BYTES + 1];
    static char long_title[BLOCKPAGE_TITLE_BYTES + 1];
    blockpage_kit *kit = blockpage_kit_begin(heavy ? 2 : 0);
    memset(pages_long_says, 'a', sizeof pages_long_says);
    memset(long_path, 'p', sizeof long_path);
    long_path[0] = '/';
    memset(long_title, 'T', sizeof long_title);
    for (uint32_t index = 0; index < PAGES_FORTY; index++) {
        (void)snprintf(pages_paths[index], sizeof pages_paths[index], "/p%u", index);
        core_str_t address = heavy ? (core_str_t){.ptr = long_path, .len = 120} : pages_str(pages_paths[index]);
        core_str_t title = heavy ? (core_str_t){.ptr = long_title, .len = 140} : pages_str("Page title");
        pages_forty[index] = (blockpage_entry){.address = address, .title = title, .says = {.ptr = pages_long_says, .len = says_len}};
    }
    kit->page.entries = pages_forty;
    kit->page.entry_count = PAGES_FORTY;
    kit->page.wide = 320;
    kit->page.lists_pages = true;
    if (heavy) pages_forty_heavy(kit);
    return kit;
}

static bool pages_forty_keeps_lines(size_t says_len) {
    blockpage_kit *kit = pages_forty_kit(says_len, true);
    return blockpage_kit_write(kit) && !blockpage_kit_build()->pages_plain;
}

static void pages_forty_check_kept(ctest_t *test, size_t says_len) {
    blockpage_kit *kit = pages_forty_kit(says_len, true);
    CHECK(test, blockpage_kit_write(kit));
    CHECK(test, !blockpage_kit_build()->pages_plain);
    CHECK(test, blockpage_kit_part(kit, "_page__11__s") != NULL);
}

static void pages_forty_check_dropped(ctest_t *test, size_t says_len) {
    blockpage_kit *kit = pages_forty_kit(says_len, true);
    CHECK(test, blockpage_kit_write(kit));
    CHECK(test, blockpage_kit_build()->pages_plain);
    CHECK(test, blockpage_kit_part(kit, "_page__0__s") == NULL);
    CHECK(test, blockpage_kit_part(kit, "_page__11__s") == NULL);
    CHECK(test, blockpage_kit_build()->room.kept <= SCREENFRAME_ROOM_KEPT);
}

static void pages_forty_check_edge(ctest_t *test) {
    size_t edge = 1;
    while (edge < 160 && pages_forty_keeps_lines(edge + 1)) edge++;
    CHECK(test, edge > 1);
    CHECK(test, edge < 160);
    pages_forty_check_kept(test, edge);
    pages_forty_check_dropped(test, edge + 1);
}

static void pages_forty_check_short(ctest_t *test) {
    blockpage_kit *kit = pages_forty_kit(20, false);
    CHECK(test, blockpage_kit_write(kit));
    CHECK(test, !blockpage_kit_build()->pages_plain);
    CHECK(test, blockpage_kit_part(kit, "_page__0__s") != NULL);
    CHECK(test, blockpage_kit_part(kit, "_page__11__s") != NULL);
    CHECK(test, blockpage_kit_part(kit, "_page__12") == NULL);
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "_/quiet/0/text"), "This page is too full to show everything. Left out: entries of the menu.");
}

static void pages_forty_check_full(ctest_t *test) {
    blockpage_kit *kit = pages_forty_kit(160, true);
    CHECK(test, blockpage_kit_write(kit));
    CHECK(test, blockpage_kit_build()->pages_plain);
    CHECK(test, pages_is(kit, "_pages", "component", "Card"));
    CHECK(test, blockpage_kit_part(kit, "_page__11__go") != NULL);
    CHECK(test, kit->lines != NULL);
    CHECK(test, strlen(kit->lines) <= BLOCKPAGE_TEXT_BYTES);
}

static void t_forty_entries_fit_and_the_lines_go_first(ctest_t *test) {
    pages_forty_check_short(test);
    pages_forty_check_full(test);
    pages_forty_check_edge(test);
}

static void t_a_hostile_line_stays_words(ctest_t *test) {
    static char too_long[162];
    bool verbatim = false;
    memset(too_long, 'b', 161);
    blockpage_kit *kit = pages_kit(0, 320);
    kit->entries[3].says = pages_str("One\ntwo\u202e [link](/evil) \"quote\"\x80");
    kit->entries[4].says = (core_str_t){.ptr = too_long, .len = 161};
    CHECK(test, blockpage_kit_write(kit));
    CHECK(test, json_get_bool(json_obj_get(blockpage_kit_part(kit, "_page__0__s"), pages_str("juiVerbatim")), &verbatim) && verbatim);
    CHECK(test, pages_is(kit, "_page__0__s", "text", "One two [link](/evil) \"quote\"?"));
    core_str_t cut = blockpage_kit_setting(kit, "_page__1__s", "text");
    CHECK(test, cut.len == 160 && cut.ptr != NULL && memcmp(cut.ptr + cut.len - 3, "\xe2\x80\xa6", 3) == 0);
}

static void t_the_button_of_a_page_says_name_and_line(ctest_t *test) {
    blockpage_kit *kit = pages_kit(0, 360);
    kit->entries[4].says = pages_str("How we run the bar and the door");
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_STR(test, blockpage_kit_children(kit, "_pages__in"), "_page__0");
    CHECK(test, pages_is(kit, "_page__0", "component", "Button") && pages_is(kit, "_page__0", "variant", "borderless"));
    CHECK(test, pages_is(kit, "_page__0", "child", "_page__0__in"));
    CHECK_EQ_STR(test, blockpage_kit_children(kit, "_page__0__in"), "_page__0__text _page__0__go");
    CHECK_EQ_STR(test, blockpage_kit_children(kit, "_page__0__text"), "_page__0__t _page__0__s");
    CHECK(test, pages_is(kit, "_page__0__s", "variant", "caption") && pages_is(kit, "_page__0__s", "juiTone", "quiet"));
    const json_value_t *access = json_obj_get(blockpage_kit_part(kit, "_page__0"), pages_str("@accessibility"));
    CHECK(test, core_str_eq(pages_key_str(access, "label"), pages_str("Know-how, How we run the bar and the door")));
}

static void pages_copy_bar(const blockpage_kit *kit, core_buf_t *out) {
    static const char *const ids[] = {"_menu", "_go__0", "_go__1", "_go__2", "_go__3", "_go__4"};
    core_buf_truncate(out, 0);
    for (size_t index = 0; index < sizeof ids / sizeof *ids; index++) {
        const json_value_t *part = blockpage_kit_part(kit, ids[index]);
        core_buf_put_str(out, pages_key_str(part, "id"));
        core_buf_put_char(out, ':');
        core_buf_put_str(out, pages_key_str(part, "component"));
        core_buf_put_char(out, ':');
        core_buf_put_str(out, pages_key_str(part, "label"));
        core_buf_put_char(out, ':');
        core_buf_put_str(out, pages_key_str(part, "icon"));
        core_buf_put_char(out, '\n');
    }
}

static void t_the_lower_bar_keeps_every_byte(ctest_t *test) {
    static char without_bytes[2048];
    static char with_bytes[2048];
    core_buf_t without_buf;
    core_buf_t with_buf;
    (void)core_buf_init(&without_buf, without_bytes, sizeof without_bytes);
    (void)core_buf_init(&with_buf, with_bytes, sizeof with_bytes);
    blockpage_kit *kit = pages_kit(0, 390);
    kit->page.lists_pages = false;
    CHECK(test, blockpage_kit_write(kit));
    pages_copy_bar(kit, &without_buf);
    memcpy(pages_saved_lines, kit->lines, strlen(kit->lines) + 1);
    kit = pages_kit(0, 390);
    kit->page.lists_pages = false;
    kit->entries[1].says = pages_str("The month and every night");
    kit->entries[4].says = pages_str("How we run the bar and the door");
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_STR(test, kit->lines, pages_saved_lines);
    kit->page.lists_pages = true;
    CHECK(test, blockpage_kit_write(kit));
    pages_copy_bar(kit, &with_buf);
    CHECK_EQ_MEM(test, core_buf_str(&with_buf).ptr, core_buf_str(&with_buf).len, core_buf_str(&without_buf).ptr, core_buf_str(&without_buf).len);
}

CTEST_SUITE("blockpage_pages",
            {"every_page_of_the_menu_has_a_button_at_every_width", t_every_page_of_the_menu_has_a_button_at_every_width},
            {"a_phone_page_that_does_not_ask", t_a_phone_page_that_does_not_ask},
            {"a_wide_page_that_does_not_ask", t_a_wide_page_that_does_not_ask},
            {"a_second_phone_page_that_does_not_ask", t_a_second_phone_page_that_does_not_ask},
            {"a_second_wide_page_that_does_not_ask", t_a_second_wide_page_that_does_not_ask},
            {"a_page_with_pages_does_not_say_there_are_none", t_a_page_with_pages_does_not_say_there_are_none},
            {"one_page_is_listed_though_it_makes_no_menu", t_one_page_is_listed_though_it_makes_no_menu},
            {"three_and_twelve_pages_leave_every_page_reachable", t_three_and_twelve_pages_leave_every_page_reachable},
            {"only_sound_entries_are_listed_and_their_words_are_clean", t_only_sound_entries_are_listed_and_their_words_are_clean},
            {"fifteen_pages_are_listed_and_the_sixteenth_is_told", t_fifteen_pages_are_listed_and_the_sixteenth_is_told},
            {"an_entry_without_a_line_has_no_empty_line", t_an_entry_without_a_line_has_no_empty_line},
            {"the_list_stands_in_one_card", t_the_list_stands_in_one_card},
            {"no_page_left_no_card", t_no_page_left_no_card},
            {"forty_entries_fit_and_the_lines_go_first", t_forty_entries_fit_and_the_lines_go_first},
            {"a_hostile_line_stays_words", t_a_hostile_line_stays_words},
            {"the_button_of_a_page_says_name_and_line", t_the_button_of_a_page_says_name_and_line},
            {"the_lower_bar_keeps_every_byte", t_the_lower_bar_keeps_every_byte})
