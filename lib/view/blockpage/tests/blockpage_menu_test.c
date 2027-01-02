#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/blockpage/tests/blockpage_kit.h"
#include "lib/view/screendoc/tests/screendoc_kit.h"

static core_str_t menu_str(const char *words) {
    return core_str_from_cstr(words);
}

static blockpage_kit *menu_page(uint32_t entries, uint32_t wide) {
    static const char *const addresses[] = {"/", "/nights", "/posts", "/bar", "/team", "/office", "/a", "/b", "/c", "/d", "/e", "/f", "/g", "/h", "/i", "/j"};
    blockpage_kit *kit = blockpage_kit_begin(1);
    for (uint32_t index = 0; index < BLOCKPAGE_KIT_ENTRIES; index++) {
        kit->entries[index] = (blockpage_entry){.address = menu_str(addresses[index]), .title = menu_str("Nights"), .icon = menu_str("home")};
    }
    kit->page.entry_count = entries;
    kit->page.wide = wide;
    return kit;
}

static const char *menu_label(const blockpage_kit *kit, const char *name) {
    static char words[64];
    core_str_t text = blockpage_kit_setting(kit, name, "label");
    size_t bytes = text.len < sizeof words ? text.len : 0;
    if (bytes > 0) memcpy(words, text.ptr, bytes);
    words[bytes] = '\0';
    return words;
}

static void t_the_bar_has_room_for_the_width(ctest_t *test) {
    static const struct {
        uint32_t wide;
        const char *names;
    } bars[] = {
        {320, "_go__0 _go__1 _go__2 _go__3"},         {359, "_go__0 _go__1 _go__2 _go__3"},         {360, "_go__0 _go__1 _go__2 _go__3 _go__4"},
        {390, "_go__0 _go__1 _go__2 _go__3 _go__4"}, {599, "_go__0 _go__1 _go__2 _go__3 _go__4"},
    };
    for (size_t index = 0; index < sizeof bars / sizeof *bars; index++) {
        blockpage_kit *kit = menu_page(6, bars[index].wide);
        CHECK(test, blockpage_kit_write(kit));
        CHECK_EQ_STR(test, blockpage_kit_children(kit, "_menu"), bars[index].names);
        CHECK_EQ_STR(test, blockpage_kit_children(kit, "root"), "_scroll _menu");
        CHECK(test, core_str_eq(blockpage_kit_setting(kit, "_menu", "component"), menu_str("NavBar")));
        CHECK_EQ_STR(test, menu_label(kit, bars[index].wide < 360 ? "_go__3" : "_go__4"), "More");
    }
}

static void t_a_wide_page_has_its_menu_at_the_side(ctest_t *test) {
    static const uint32_t widths[] = {600, 1280};
    for (size_t index = 0; index < sizeof widths / sizeof *widths; index++) {
        blockpage_kit *kit = menu_page(15, widths[index]);
        CHECK(test, blockpage_kit_write(kit));
        CHECK_EQ_STR(test, blockpage_kit_children(kit, "root"), "_side _middle");
        CHECK(test, core_str_eq(blockpage_kit_setting(kit, "_menu", "component"), menu_str("Drawer")));
        CHECK_EQ_STR(test, menu_label(kit, "_go__15"), "All pages");
        CHECK(test, blockpage_kit_shows(kit, "\"name\":\"_go./menu\"") && blockpage_kit_shows(kit, "\"name\":\"_go./i\""));
    }
}

static uint32_t menu_weight(const blockpage_kit *kit, const char *name) {
    int64_t weight = 0;
    (void)json_get_i64(json_obj_get(blockpage_kit_part(kit, name), menu_str("weight")), &weight);
    return (uint32_t)(weight & UINT16_MAX);
}

static void t_a_wide_page_is_one_column_beside_the_menu(ctest_t *test) {
    static const struct {
        uint32_t entries;
        uint32_t wide;
        uint32_t column;
        uint32_t free;
        uint32_t edges;
    } pages[] = {{4, 390, 1, 0, 1},    {4, 768, 1, 0, 0},  {4, 1135, 1, 0, 0},  {4, 1136, 21, 1, 0},
                 {4, 1440, 18, 11, 0}, {1, 879, 1, 0, 1},  {1, 880, 21, 1, 0},  {1, 1280, 18, 14, 0}};
    for (size_t index = 0; index < sizeof pages / sizeof *pages; index++) {
        blockpage_kit *kit = menu_page(pages[index].entries, pages[index].wide);
        CHECK(test, blockpage_kit_write(kit));
        CHECK_EQ_U64(test, menu_weight(kit, "_scroll"), pages[index].column);
        CHECK_EQ_U64(test, menu_weight(kit, "_beside"), pages[index].free);
        CHECK_EQ_U64(test, blockpage_kit_part(kit, "_middle") == NULL, pages[index].edges);
    }
}

static void t_the_list_of_a_phone_stands_alone_in_the_page(ctest_t *test) {
    static const uint32_t widths[] = {320, 390, 599};
    for (size_t index = 0; index < sizeof widths / sizeof *widths; index++) {
        blockpage_kit *kit = menu_page(4, widths[index]);
        CHECK(test, blockpage_kit_write(kit));
        CHECK_EQ_STR(test, blockpage_kit_children(kit, "root"), "_scroll _menu");
        CHECK(test, blockpage_kit_part(kit, "_middle") == NULL && blockpage_kit_part(kit, "_beside") == NULL);
        CHECK_EQ_U64(test, menu_weight(kit, "_scroll"), 1);
    }
    blockpage_kit *kit = menu_page(4, 600);
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_STR(test, blockpage_kit_children(kit, "root"), "_side _middle");
    CHECK_EQ_STR(test, blockpage_kit_children(kit, "_middle"), "_scroll _beside");
}

static void t_a_sixteenth_entry_is_left_out_with_a_word(ctest_t *test) {
    blockpage_kit *kit = menu_page(15, 1280);
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_U64(test, json_len(blockpage_kit_at(kit, "_/quiet")), 0);
    kit = menu_page(16, 1280);
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_STR(test, menu_label(kit, "_go__14"), "Nights");
    CHECK_EQ_STR(test, menu_label(kit, "_go__15"), "All pages");
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "_/quiet/0/text"), "This page is too full to show everything. Left out: entries of the menu.");
}

static const char *menu_lit(const char *route, const char *back, uint32_t wide) {
    blockpage_kit *kit = menu_page(6, wide);
    kit->page.route = menu_str(route);
    if (back[0] != '\0') kit->page.back = (blockpage_way){.address = menu_str(back), .says = menu_str("Back")};
    return blockpage_kit_write(kit) ? blockpage_kit_words(kit, "nav/route") : "not written";
}

static const char *menu_lit_under(const char *under, uint32_t wide) {
    blockpage_kit *kit = menu_page(6, wide);
    kit->page.route = menu_str("/night/x/money");
    kit->page.back = (blockpage_way){.address = menu_str("/night/x"), .says = menu_str("Night")};
    kit->page.under = menu_str(under);
    return blockpage_kit_write(kit) ? blockpage_kit_words(kit, "nav/route") : "not written";
}

static void t_a_page_two_below_lights_what_it_is_under(ctest_t *test) {
    CHECK_EQ_STR(test, menu_lit_under("/nights", 390), "/nights");
    CHECK_EQ_STR(test, menu_lit_under("/nights", 1280), "/nights");
    CHECK_EQ_STR(test, menu_lit_under("/office", 390), "/menu");
    CHECK_EQ_STR(test, menu_lit_under("", 390), "/menu");
}

static void t_a_page_outside_the_menu_lights_where_it_belongs(ctest_t *test) {
    CHECK_EQ_STR(test, menu_lit("/nights", "", 390), "/nights");
    CHECK_EQ_STR(test, menu_lit("/nights?try=3", "", 390), "/nights");
    CHECK_EQ_STR(test, menu_lit("/nights?after=2027-01-16,try=3", "", 1280), "/nights");
    CHECK_EQ_STR(test, menu_lit("/team?try=3", "", 390), "/menu");
    CHECK_EQ_STR(test, menu_lit("/team?try=3", "", 1280), "/team");
    CHECK_EQ_STR(test, menu_lit("/night/2027-01-16", "/nights", 390), "/nights");
    CHECK_EQ_STR(test, menu_lit("/night/2027-01-16", "/nights?after=3", 390), "/nights");
    CHECK_EQ_STR(test, menu_lit("/team", "", 390), "/menu");
    CHECK_EQ_STR(test, menu_lit("/team", "", 1280), "/team");
    CHECK_EQ_STR(test, menu_lit("/team/3", "/team", 390), "/menu");
    CHECK_EQ_STR(test, menu_lit("/team/3", "/team", 1280), "/team");
    CHECK_EQ_STR(test, menu_lit("/bar", "/nights", 320), "/nights");
    CHECK_EQ_STR(test, menu_lit("/menu", "", 390), "/menu");
    CHECK_EQ_STR(test, menu_lit("/nowhere", "/nowhere/else", 1280), "/menu");
}

static void t_an_entry_that_is_not_sound_is_left_out(ctest_t *test) {
    blockpage_kit *kit = menu_page(4, 390);
    kit->entries[0].address = menu_str("nights");
    kit->entries[1].title = menu_str("\n");
    kit->entries[2].title = menu_str("Ni\u202eghts\nand days");
    kit->entries[3].counts = true;
    kit->entries[3].badge = 7;
    kit->page.back = (blockpage_way){.address = menu_str("/nights")};
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_STR(test, blockpage_kit_children(kit, "_menu"), "_go__0 _go__1 _go__2");
    CHECK_EQ_STR(test, menu_label(kit, "_go__0"), "Nights and days");
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "_/badge__1"), "7");
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "_/quiet/0/text"),
                 "This page is too full to show everything. Left out: entries of the menu, ways to other pages.");
}

static void t_one_entry_makes_no_menu(ctest_t *test) {
    static const uint32_t widths[] = {360, 1280};
    for (size_t index = 0; index < sizeof widths / sizeof *widths; index++) {
        blockpage_kit *kit = menu_page(1, widths[index]);
        CHECK(test, blockpage_kit_write(kit) && blockpage_kit_part(kit, "_menu") == NULL);
        CHECK_EQ_STR(test, blockpage_kit_children(kit, "root"), widths[index] == 360 ? "_scroll" : "_middle");
        kit = menu_page(2, widths[index]);
        CHECK(test, blockpage_kit_write(kit));
        CHECK_EQ_STR(test, blockpage_kit_children(kit, "_menu"), "_go__0 _go__1 _go__2");
    }
}

static void t_a_number_stands_on_its_entry(ctest_t *test) {
    blockpage_kit *kit = menu_page(4, 390);
    kit->entries[1].counts = true;
    kit->entries[2].counts = true;
    kit->entries[2].badge = 99;
    kit->entries[3].counts = true;
    kit->entries[3].badge = 100;
    CHECK(test, blockpage_kit_write(kit));
    CHECK(test, json_type(blockpage_kit_at(kit, "_/badge__1")) == JSON_STRING && blockpage_kit_at(kit, "_/badge__0") == NULL);
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "_/badge__1"), "");
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "_/badge__2"), "99");
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "_/badge__3"), "99+");
    CHECK(test, blockpage_kit_shows(kit, "\"badge\":{\"@path\":\"/_/badge__1\"}"));
}

static void t_a_sign_the_menu_does_not_know_is_left_out(ctest_t *test) {
    blockpage_kit *kit = menu_page(3, 390);
    kit->entries[1].icon = menu_str("cocktail");
    kit->entries[2].icon = menu_str("warning");
    CHECK(test, blockpage_kit_write(kit));
    CHECK(test, core_str_eq(blockpage_kit_setting(kit, "_go__0", "icon"), menu_str("home")));
    CHECK(test, blockpage_kit_setting(kit, "_go__1", "icon").len == 0);
    CHECK(test, core_str_eq(blockpage_kit_setting(kit, "_go__2", "icon"), menu_str("warning")));
    CHECK(test, core_str_eq(blockpage_kit_setting(kit, "_go__3", "icon"), menu_str("moreHoriz")));
}

static void t_an_address_has_two_hundred_letters_at_most(ctest_t *test) {
    static char address[201];
    memset(address, 'a', sizeof address);
    address[0] = '/';
    blockpage_kit *kit = menu_page(3, 390);
    kit->entries[2].address = (core_str_t){.ptr = address, .len = 200};
    CHECK(test, blockpage_kit_write(kit) && blockpage_kit_part(kit, "_go__3") != NULL);
    kit->entries[2].address.len = 201;
    CHECK(test, blockpage_kit_write(kit) && blockpage_kit_part(kit, "_go__3") == NULL);
    kit->entries[2].address = menu_str("/a b");
    CHECK(test, blockpage_kit_write(kit) && blockpage_kit_part(kit, "_go__3") == NULL);
}

static void t_a_page_without_ways_has_one_line_at_its_head(ctest_t *test) {
    blockpage_kit *kit = blockpage_kit_begin(1);
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_STR(test, blockpage_kit_children(kit, "_head"), "_title");
    CHECK(test, strcmp(blockpage_kit_words(kit, "_/title"), "# Tonight") == 0);
    kit->page.small_title = true;
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "_/title"), "### Tonight");
    kit->page.as_of = menu_str("23:40");
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_STR(test, blockpage_kit_children(kit, "_head"), "_title _again_row");
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "_/as_of"), "As of 23:40");
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "_/again"), "As of 23:40. Load the page again");
    CHECK(test, blockpage_kit_shows(kit, "\"event\":{\"name\":\"_again\""));
    CHECK(test, core_str_eq(blockpage_kit_setting(kit, "_again__t", "variant"), menu_str("caption")));
    CHECK(test, core_str_eq(blockpage_kit_setting(kit, "_again__t", "juiTone"), menu_str("quiet")));
}

static void t_a_page_below_leads_back_and_from_day_to_day(ctest_t *test) {
    blockpage_kit *kit = blockpage_kit_begin(1);
    kit->page.as_of = menu_str("23:40");
    kit->page.back = (blockpage_way){.address = menu_str("/nights"), .says = menu_str("Nights")};
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_STR(test, blockpage_kit_children(kit, "_head"), "_head__top _head__day");
    CHECK_EQ_STR(test, blockpage_kit_children(kit, "_head__top"), "_back_row _again_row");
    CHECK_EQ_STR(test, blockpage_kit_children(kit, "_head__day"), "_title");
    CHECK(test, blockpage_kit_shows(kit, "{\"label\":\"Back to Nights\"}") && blockpage_kit_shows(kit, "\"name\":\"_back./nights\""));
    CHECK(test, blockpage_kit_part(kit, "_ways") == NULL);
    kit->page.earlier = (blockpage_way){.address = menu_str("/nights/25"), .says = menu_str("Fri 25 Dec"),
                                        .spoken = menu_str("The night before, Friday 25 December")};
    kit->page.later = (blockpage_way){.address = menu_str("/nights/27"), .says = menu_str("Sun 27 Dec"),
                                      .spoken = menu_str("The night after, Sunday 27 December")};
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_STR(test, blockpage_kit_children(kit, "_head__day"), "_title");
    CHECK_EQ_STR(test, blockpage_kit_children(kit, "_ways"), "_earlier_row _later_row");
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "_/earlier_said"), "The night before, Friday 25 December");
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "_/later_said"), "The night after, Sunday 27 December");
    CHECK(test, core_str_eq(blockpage_kit_setting(kit, "_earlier__sign", "name"), menu_str("arrowBack")));
    CHECK(test, core_str_eq(blockpage_kit_setting(kit, "_later__sign", "name"), menu_str("arrowForward")));
    CHECK(test, core_str_eq(blockpage_kit_setting(kit, "_back__sign", "name"), menu_str("arrowBack")));
}

static void t_a_way_needs_an_address_and_a_word(ctest_t *test) {
    blockpage_kit *kit = blockpage_kit_begin(1);
    kit->page.wide = 390;
    kit->page.later = (blockpage_way){.address = menu_str("/nights/27"), .says = menu_str("Sun 27 Dec")};
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_STR(test, blockpage_kit_children(kit, "_head"), "_title");
    CHECK_EQ_STR(test, blockpage_kit_children(kit, "_ways"), "_later_row");
    kit->page.later.says = (core_str_t){0};
    CHECK(test, blockpage_kit_write(kit) && blockpage_kit_part(kit, "_later") == NULL && blockpage_kit_part(kit, "_ways") == NULL);
    kit->page.later = (blockpage_way){.says = menu_str("Sun 27 Dec")};
    CHECK(test, blockpage_kit_write(kit) && blockpage_kit_part(kit, "_later") == NULL && blockpage_kit_part(kit, "_ways") == NULL);
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "_/quiet/0/text"), "This page is too full to show everything. Left out: ways to other pages.");
}

static void menu_check_way_tones(ctest_t *test, const blockpage_kit *kit) {
    CHECK(test, core_str_eq(blockpage_kit_setting(kit, "_earlier", "variant"), menu_str("borderless")));
    CHECK(test, core_str_eq(blockpage_kit_setting(kit, "_later", "variant"), menu_str("borderless")));
    CHECK(test, core_str_eq(blockpage_kit_setting(kit, "_earlier__sign", "juiTone"), menu_str("accent")));
    CHECK(test, core_str_eq(blockpage_kit_setting(kit, "_earlier__t", "juiTone"), menu_str("accent")));
    CHECK(test, core_str_eq(blockpage_kit_setting(kit, "_later__sign", "juiTone"), menu_str("accent")));
    CHECK(test, core_str_eq(blockpage_kit_setting(kit, "_later__t", "juiTone"), menu_str("accent")));
}

static void t_the_ways_stand_at_the_foot_in_one_row(ctest_t *test) {
    blockpage_kit *kit = menu_page(4, 390);
    kit->page.earlier = (blockpage_way){.address = menu_str("/night/2027-01-15"), .says = menu_str("Fri 15 Jan"),
                                        .spoken = menu_str("The night before, Friday 15 January")};
    kit->page.later = (blockpage_way){.address = menu_str("/night/2027-01-17"), .says = menu_str("Sun 17 Jan"),
                                      .spoken = menu_str("The night after, Sunday 17 January")};
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_STR(test, blockpage_kit_children(kit, "_scroll"), "_head _notes _b1 _ways _quiet _answers");
    CHECK(test, core_str_eq(blockpage_kit_setting(kit, "_ways", "component"), menu_str("Row")));
    CHECK(test, core_str_eq(blockpage_kit_setting(kit, "_ways", "justify"), menu_str("spaceBetween")));
    CHECK_EQ_STR(test, blockpage_kit_children(kit, "_ways"), "_earlier_row _later_row");
    CHECK(test, blockpage_kit_shows(kit, "\"juiRows\":true"));
    menu_check_way_tones(test, kit);
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "_/earlier"), "Fri 15 Jan");
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "_/later"), "Sun 17 Jan");
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "_/earlier_said"), "The night before, Friday 15 January");
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "_/later_said"), "The night after, Sunday 17 January");
}

static void t_the_ways_stand_below_each_other_when_narrow(ctest_t *test) {
    blockpage_kit *kit = menu_page(4, 359);
    kit->page.earlier = (blockpage_way){.address = menu_str("/night/2027-01-15"), .says = menu_str("Fri 15 Jan")};
    kit->page.later = (blockpage_way){.address = menu_str("/night/2027-01-17"), .says = menu_str("Sun 17 Jan")};
    CHECK(test, blockpage_kit_write(kit));
    CHECK(test, core_str_eq(blockpage_kit_setting(kit, "_ways", "component"), menu_str("Column")));
    CHECK_EQ_STR(test, blockpage_kit_children(kit, "_ways"), "_earlier_row _later_row");
    kit->page.wide = 360;
    CHECK(test, blockpage_kit_write(kit));
    CHECK(test, core_str_eq(blockpage_kit_setting(kit, "_ways", "component"), menu_str("Row")));
    CHECK_EQ_STR(test, blockpage_kit_words(kit, "_/later"), "Sun 17 Jan");
    CHECK(test, blockpage_kit_shows(kit, "\"label\":{\"@path\":\"/_/later\"}"));
}

static void t_one_way_keeps_its_side(ctest_t *test) {
    blockpage_kit *kit = menu_page(4, 390);
    kit->page.earlier = (blockpage_way){.address = menu_str("/night/2027-01-15"), .says = menu_str("Fri 15 Jan")};
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_STR(test, blockpage_kit_children(kit, "_ways"), "_earlier_row");
    kit->page.earlier = (blockpage_way){0};
    kit->page.later = (blockpage_way){.address = menu_str("/night/2027-01-17"), .says = menu_str("Sun 17 Jan")};
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_STR(test, blockpage_kit_children(kit, "_ways"), "_later_row");
}

static void t_no_neighbour_no_row(ctest_t *test) {
    blockpage_kit *kit = menu_page(4, 390);
    CHECK(test, blockpage_kit_write(kit));
    CHECK(test, blockpage_kit_part(kit, "_ways") == NULL);
    CHECK(test, blockpage_kit_part(kit, "_earlier") == NULL);
    CHECK(test, blockpage_kit_part(kit, "_later") == NULL);
}

static const char menu_pressed[] =
    "{\"id\":\"root\",\"component\":\"Column\",\"children\":{\"path\":\"/waiting/rows\",\"componentId\":\"post\"}},"
    "{\"id\":\"post\",\"component\":\"Column\",\"children\":{\"path\":\"look\",\"componentId\":\"look\"}},"
    "{\"id\":\"look\",\"component\":\"Button\",\"variant\":\"primary\",\"child\":\"look_t\",\"action\":{\"event\":{\"name\":\"desk.approve\","
    "\"context\":{\"post\":{\"@path\":\"post\"},\"content_hash\":{\"@path\":\"content_hash\"}}}},"
    "\"@accessibility\":{\"label\":{\"@path\":\"words_long\"}}},"
    "{\"id\":\"look_t\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"words\"}}";

static void t_only_the_first_filled_button_stays_filled(ctest_t *test) {
    blockpage_kit *kit = blockpage_kit_begin(2);
    kit->documents[0] = screendoc_kit_small("\"waiting\":{\"read\":\"desk.waiting\"}", menu_pressed);
    kit->documents[1] = kit->documents[0];
    CHECK(test, blockpage_kit_write(kit));
    CHECK(test, core_str_eq(blockpage_kit_setting(kit, "b1__look", "variant"), menu_str("primary")));
    CHECK(test, blockpage_kit_part(kit, "b2__look") != NULL && blockpage_kit_setting(kit, "b2__look", "variant").len == 0);
}

static void t_a_button_can_be_only_its_words(ctest_t *test) {
    blockpage_kit *kit = blockpage_kit_begin(1);
    kit->documents[0] = screendoc_kit_small("\"waiting\":{\"read\":\"desk.waiting\"}", menu_pressed);
    kit->blocks[0].plain[0] = 1u << 1;
    CHECK(test, blockpage_kit_write(kit));
    CHECK(test, core_str_eq(blockpage_kit_setting(kit, "b1__look", "component"), menu_str("Button")));
    kit->blocks[0].plain[0] = 1u << 2;
    CHECK(test, blockpage_kit_write(kit));
    CHECK(test, core_str_eq(blockpage_kit_setting(kit, "b1__look", "component"), menu_str("Column")));
    CHECK_EQ_STR(test, blockpage_kit_children(kit, "b1__look"), "b1__look_t");
    CHECK(test, !blockpage_kit_shows(kit, "desk.approve"));
}

static void t_a_button_that_is_only_words_has_no_arrow(ctest_t *test) {
    static const char row[] = "\"look_r\",\"action\"";
    static const char parts[] =
        ",{\"id\":\"look_r\",\"component\":\"Row\",\"children\":[\"look_h\",\"look_t\",\"look_a\"]},"
        "{\"id\":\"look_h\",\"component\":\"Icon\",\"name\":\"home\"},{\"id\":\"look_a\",\"component\":\"Icon\",\"name\":\"arrowForward\"}";
    blockpage_kit *kit = blockpage_kit_begin(1);
    const char *pressed = screendoc_kit_edited(menu_pressed, (screendoc_kit_edit){"\"look_t\",\"action\"", row});
    kit->documents[0] = screendoc_kit_small("\"waiting\":{\"read\":\"desk.waiting\"}", screendoc_kit_joined(pressed, parts, ""));
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_STR(test, blockpage_kit_children(kit, "b1__look_r"), "b1__look_h b1__look_t b1__look_a");
    kit->blocks[0].plain[0] = 1u << 2;
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_STR(test, blockpage_kit_children(kit, "b1__look_r"), "b1__look_h b1__look_t");
    CHECK(test, blockpage_kit_part(kit, "b1__look_a") == NULL && !blockpage_kit_shows(kit, "arrowForward"));
}

static void t_one_column_is_at_most_720_from_1200(ctest_t *test) {
    blockpage_kit *kit = menu_page(4, 1280);
    CHECK(test, blockpage_kit_write(kit));
    CHECK_EQ_U64(test, menu_weight(kit, "_scroll"), 18);
    CHECK_EQ_U64(test, blockpage_room(&kit->page), 720);
    kit = menu_page(1, 9999);
    CHECK_EQ_U64(test, blockpage_room(&kit->page), 720);
    kit = menu_page(4, 720);
    CHECK_EQ_U64(test, blockpage_room(&kit->page), 440);
}

static void t_each_column_is_told_its_room(ctest_t *test) {
    blockpage_kit *kit = menu_page(4, 1200);
    kit->page.pair = true;
    kit->page.thirds = true;
    CHECK_EQ_U64(test, blockpage_room(&kit->page), 720);
    CHECK_EQ_U64(test, blockpage_room_column(&kit->page, false), 600);
    CHECK_EQ_U64(test, blockpage_room_column(&kit->page, true), 280);
    kit = menu_page(4, 1600);
    kit->page.pair = true;
    CHECK_EQ_U64(test, blockpage_room_column(&kit->page, false), 520);
    CHECK_EQ_U64(test, blockpage_room_column(&kit->page, true), 520);
}

static void t_a_block_has_the_room_beside_the_menu(ctest_t *test) {
    static const struct {
        uint32_t entries;
        uint32_t wide;
        uint32_t room;
    } rooms[] = {{4, 390, 360}, {4, 599, 560}, {4, 600, 320}, {4, 856, 600}, {4, 855, 560},
                 {4, 975, 680}, {4, 976, 720}, {4, 1096, 840}, {4, 1199, 840}, {4, 1200, 720},
                 {4, 9999, 720}, {1, 600, 600}, {1, 841, 840}, {0, 639, 600}, {4, 200, 200}, {4, 0, 200}};
    for (uint32_t index = 0; index < sizeof rooms / sizeof rooms[0]; index++) {
        const blockpage_kit *kit = menu_page(rooms[index].entries, rooms[index].wide);
        CHECK_EQ_U64(test, blockpage_room(&kit->page), rooms[index].room);
    }
}

static void t_a_broad_page_keeps_840_where_the_menu_leaves_room(ctest_t *test) {
    static const struct {
        uint32_t entries;
        uint32_t wide;
        uint32_t room;
    } rooms[] = {{4, 1095, 800}, {4, 1096, 840}, {4, 1199, 840}, {4, 1200, 840}, {4, 1600, 840}, {4, 9999, 840}, {1, 839, 800}, {1, 840, 840}};
    for (uint32_t index = 0; index < sizeof rooms / sizeof rooms[0]; index++) {
        blockpage_kit *kit = menu_page(rooms[index].entries, rooms[index].wide);
        kit->page.broad = true;
        CHECK_EQ_U64(test, blockpage_room(&kit->page), rooms[index].room);
    }
}

CTEST_SUITE("blockpage_menu", {"the_bar_has_room_for_the_width", t_the_bar_has_room_for_the_width},
            {"a_wide_page_has_its_menu_at_the_side", t_a_wide_page_has_its_menu_at_the_side},
            {"a_wide_page_is_one_column_beside_the_menu", t_a_wide_page_is_one_column_beside_the_menu},
            {"one_column_is_at_most_720_from_1200", t_one_column_is_at_most_720_from_1200},
            {"the_list_of_a_phone_stands_alone_in_the_page", t_the_list_of_a_phone_stands_alone_in_the_page},
            {"a_sixteenth_entry_is_left_out_with_a_word", t_a_sixteenth_entry_is_left_out_with_a_word},
            {"a_page_outside_the_menu_lights_where_it_belongs", t_a_page_outside_the_menu_lights_where_it_belongs},
            {"an_entry_that_is_not_sound_is_left_out", t_an_entry_that_is_not_sound_is_left_out},
            {"one_entry_makes_no_menu", t_one_entry_makes_no_menu}, {"a_number_stands_on_its_entry", t_a_number_stands_on_its_entry},
            {"a_sign_the_menu_does_not_know_is_left_out", t_a_sign_the_menu_does_not_know_is_left_out},
            {"an_address_has_two_hundred_letters_at_most", t_an_address_has_two_hundred_letters_at_most},
            {"a_page_without_ways_has_one_line_at_its_head", t_a_page_without_ways_has_one_line_at_its_head},
            {"a_page_below_leads_back_and_from_day_to_day", t_a_page_below_leads_back_and_from_day_to_day},
            {"a_way_needs_an_address_and_a_word", t_a_way_needs_an_address_and_a_word},
            {"only_the_first_filled_button_stays_filled", t_only_the_first_filled_button_stays_filled},
            {"each_column_is_told_its_room", t_each_column_is_told_its_room},
            {"a_block_has_the_room_beside_the_menu", t_a_block_has_the_room_beside_the_menu},
            {"a_broad_page_keeps_840_where_the_menu_leaves_room", t_a_broad_page_keeps_840_where_the_menu_leaves_room},
            {"a_button_that_is_only_words_has_no_arrow", t_a_button_that_is_only_words_has_no_arrow},
            {"a_button_can_be_only_its_words", t_a_button_can_be_only_its_words},
            {"two_below_lights_what_it_is_under", t_a_page_two_below_lights_what_it_is_under},
            {"the_ways_stand_at_the_foot_in_one_row", t_the_ways_stand_at_the_foot_in_one_row},
            {"the_ways_stand_below_each_other_when_narrow", t_the_ways_stand_below_each_other_when_narrow},
            {"one_way_keeps_its_side", t_one_way_keeps_its_side},
            {"no_neighbour_no_row", t_no_neighbour_no_row})
