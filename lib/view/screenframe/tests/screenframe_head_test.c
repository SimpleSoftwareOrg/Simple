#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/screenframe/tests/screenframe_page_kit.h"
#include "rt/require.h"

enum { HEAD_LINKS = 5, HEAD_LONGEST = 200 };

static const char head_hostile[] = "a\"}},{\"id\":\"root\"}]\\ '~ \n b";

static const json_value_t *head_get(const json_value_t *value, const char *name) {
    return json_obj_get(value, core_str_from_cstr(name));
}

static bool head_text_is(const json_value_t *value, const char *words) {
    core_str_t text = {0};
    return json_get_str(value, &text) && core_str_eq(text, core_str_from_cstr(words));
}

static page_kit *head_of(const char *title, const char *read_at) {
    page_kit *kit = page_kit_begin(page_kit_today());
    kit->page.title = core_str_from_cstr(title);
    kit->page.read_at = core_str_from_cstr(read_at);
    return kit;
}

static page_kit *head_links(const screenframe_link *links, uint32_t count) {
    static screenframe_link saved[HEAD_LINKS];
    page_kit *kit = page_kit_begin(page_kit_today());
    rigor_require(count <= HEAD_LINKS);
    if (links != NULL) {
        memcpy(saved, links, count * sizeof *saved);
        kit->page.links = saved;
    }
    kit->page.link_count = count;
    return kit;
}

static bool head_refused(page_kit *kit) {
    return !page_kit_write(kit) && page_kit_lines()[0] == '\0';
}

static screenframe_link head_link_to(const char *address) {
    return (screenframe_link){.words = core_str_from_cstr("Staff app"), .address = core_str_from_cstr(address)};
}

static void t_the_time_of_reading_is_the_button_that_reads_again(ctest_t *test) {
    page_kit *kit = head_of("Friday 26 December", "23:40");
    CHECK(test, page_kit_write(kit));
    CHECK_EQ_STR(test, page_kit_word(kit, "title"), "Friday 26 December");
    CHECK_EQ_STR(test, page_kit_word(kit, "read_at"), "As of 23:40");
    CHECK_EQ_STR(test, page_kit_word(kit, "again"), "As of 23:40. Load the page again");
    const json_value_t *button = page_kit_part(kit, "_again");
    CHECK(test, head_text_is(head_get(button, "component"), "Button"));
    CHECK(test, head_text_is(head_get(head_get(head_get(button, "action"), "event"), "name"), "_again"));
    CHECK(test, head_text_is(head_get(head_get(page_kit_part(kit, "_again__text"), "text"), "@path"), "/_/read_at"));
}

static void t_the_title_line_stands_above_everything_else(ctest_t *test) {
    page_kit *kit = head_of("Friday", "23:40");
    kit->page.trying = true;
    CHECK(test, page_kit_write(kit));
    const json_value_t *children = head_get(page_kit_part(kit, "_scroll"), "children");
    CHECK(test, head_text_is(json_at(children, 0), "_head"));
    CHECK(test, head_text_is(json_at(children, 1), "_try"));
}

static void t_without_a_title_there_is_no_title_line(ctest_t *test) {
    page_kit *kit = page_kit_begin(page_kit_today());
    CHECK(test, page_kit_write(kit));
    CHECK(test, page_kit_part(kit, "_head") == NULL && page_kit_part(kit, "_again") == NULL && page_kit_part(kit, "_links") == NULL);
    CHECK(test, page_kit_write(head_of("Friday", "")));
    CHECK(test, strstr(page_kit_lines(), "_again") == NULL && strstr(page_kit_lines(), "_head__title") != NULL);
    CHECK(test, head_refused(head_of("", "23:40")));
}

static void t_a_title_is_written_as_one_value(ctest_t *test) {
    page_kit *kit = head_of(head_hostile, "23:40");
    CHECK(test, page_kit_write(kit));
    CHECK_EQ_STR(test, page_kit_word(kit, "title"), head_hostile);
}

static void t_links_stand_below_the_screen_and_open_their_address(ctest_t *test) {
    const screenframe_link links[] = {head_link_to("https://staff.example/"), head_link_to("https://keys.example/a?b=\"c\"")};
    page_kit *kit = head_links(links, 2);
    CHECK(test, page_kit_write(kit));
    const json_value_t *children = head_get(page_kit_part(kit, "_scroll"), "children");
    CHECK(test, head_text_is(json_at(children, json_len(children) - 3), "_links"));
    const json_value_t *call = head_get(head_get(page_kit_part(kit, "_link__1"), "action"), "functionCall");
    CHECK(test, head_text_is(head_get(call, "@call"), "openUrl"));
    CHECK(test, head_text_is(head_get(head_get(call, "args"), "url"), "https://keys.example/a?b=\"c\""));
    CHECK(test, head_text_is(head_get(page_kit_part(kit, "_link__0__text"), "text"), "Staff app"));
    CHECK(test, head_get(page_kit_part(kit, "_link__0"), "variant") == NULL);
}

static void t_four_links_are_the_most(ctest_t *test) {
    screenframe_link links[HEAD_LINKS];
    for (uint32_t index = 0; index < HEAD_LINKS; index++) links[index] = head_link_to("https://staff.example/");
    CHECK_EQ_U64(test, SCREENFRAME_LINKS_MAX, 4);
    CHECK(test, page_kit_write(head_links(links, 4)));
    CHECK(test, head_refused(head_links(links, 5)));
    CHECK(test, head_refused(head_links(NULL, 1)));
}

static void t_a_link_needs_words_and_an_address_of_ours(ctest_t *test) {
    static const char *const wrong[] = {"", "https://", "http://staff.example/", "javascript:alert(1)", "/ui/"};
    screenframe_link silent = head_link_to("https://staff.example/");
    silent.words = (core_str_t){0};
    CHECK(test, head_refused(head_links(&silent, 1)));
    for (size_t index = 0; index < sizeof wrong / sizeof *wrong; index++) {
        screenframe_link link = head_link_to(wrong[index]);
        CHECK(test, head_refused(head_links(&link, 1)));
    }
}

static void t_a_link_with_a_name_before_its_host_makes_no_page(ctest_t *test) {
    static const char *const wrong[] = {"https://name@staff.example/", "https://user:password@staff.example/", "https://staff.example@other.example/",
                                        "https://name%40staff.example/", "https://name%2540staff.example/", "https://staff.example\\@other.example/",
                                        "https://staff\t.example/", "HTTPS://name@staff.example/", "hTtPs://name@staff.example/",
                                        "HTTPS://staff.example/"};
    static const char *const good[] = {"https://staff.example/@name", "https://staff.example?to=a@b.example", "https://staff.example#@name"};
    for (size_t index = 0; index < sizeof wrong / sizeof *wrong; index++) {
        screenframe_link link = head_link_to(wrong[index]);
        CHECK(test, head_refused(head_links(&link, 1)));
    }
    for (size_t index = 0; index < sizeof good / sizeof *good; index++) {
        screenframe_link link = head_link_to(good[index]);
        CHECK(test, page_kit_write(head_links(&link, 1)));
    }
}

static void t_an_address_has_at_most_200_bytes(ctest_t *test) {
    char address[HEAD_LONGEST + 2] = "https://staff.example/";
    size_t start = strlen(address);
    memset(address + start, 'a', HEAD_LONGEST + 1 - start);
    screenframe_link link = head_link_to(address);
    CHECK_EQ_U64(test, link.address.len, 201);
    CHECK(test, head_refused(head_links(&link, 1)));
    link.address.len = 200;
    CHECK(test, page_kit_write(head_links(&link, 1)));
}

static void t_the_time_of_a_page_is_spoken_with_its_way(ctest_t *test) {
    page_kit *kit = head_of("Friday 26 December", "19:20");
    CHECK(test, page_kit_write(kit));
    CHECK_EQ_STR(test, page_kit_word(kit, "read_at"), "As of 19:20");
    CHECK_EQ_STR(test, page_kit_word(kit, "again"), "As of 19:20. Load the page again");
}

CTEST_SUITE("screenframe_head", {"the_time_of_reading_is_the_button_that_reads_again", t_the_time_of_reading_is_the_button_that_reads_again},
            {"the_time_of_a_page_is_spoken_with_its_way", t_the_time_of_a_page_is_spoken_with_its_way},
            {"the_title_line_stands_above_everything_else", t_the_title_line_stands_above_everything_else},
            {"without_a_title_there_is_no_title_line", t_without_a_title_there_is_no_title_line},
            {"a_title_is_written_as_one_value", t_a_title_is_written_as_one_value},
            {"links_stand_below_the_screen_and_open_their_address", t_links_stand_below_the_screen_and_open_their_address},
            {"four_links_are_the_most", t_four_links_are_the_most},
            {"a_link_needs_words_and_an_address_of_ours", t_a_link_needs_words_and_an_address_of_ours},
            {"a_link_with_a_name_before_its_host_makes_no_page", t_a_link_with_a_name_before_its_host_makes_no_page},
            {"an_address_has_at_most_200_bytes", t_an_address_has_at_most_200_bytes})
