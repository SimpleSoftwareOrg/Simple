#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/screendoc/tests/screendoc_kit.h"

static const char *limits_parts(uint32_t groups, uint32_t each) {
    const char *names = screendoc_kit_repeated("\"g#\",", groups);
    const char *root = screendoc_kit_joined("{\"id\":\"root\",\"component\":\"Column\",\"children\":[", names,
        "\"end\"]},{\"id\":\"end\",\"component\":\"Divider\"}");
    core_buf_t text;
    static char room[32768];
    (void)core_buf_init(&text, room, sizeof room);
    core_buf_put_str(&text, core_str_from_cstr(root));
    for (uint32_t group = 0; group < groups; group++) {
        const char letter[2] = {(char)('h' + group), '\0'};
        const char *ids = screendoc_kit_repeated(screendoc_kit_joined(",\"", letter, "#\""), each);
        const char *lines = screendoc_kit_repeated(screendoc_kit_joined(",{\"id\":\"", letter, "#\",\"component\":\"Divider\"}"), each);
        core_buf_put_str(&text, core_str_from_cstr(",{\"id\":\"g"));
        core_buf_put_u64(&text, group);
        core_buf_put_str(&text, core_str_from_cstr("\",\"component\":\"Column\",\"children\":["));
        core_buf_put_str(&text, core_str_from_cstr(ids + 1));
        core_buf_put_str(&text, core_str_from_cstr("]}"));
        core_buf_put_str(&text, core_str_from_cstr(lines));
    }
    return core_buf_cstr(&text);
}

static void t_a_hundred_and_sixty_parts_are_the_most(ctest_t *test) {
    CHECK_EQ_STR(test, screendoc_kit_reasons(screendoc_kit_small("", limits_parts(6, 24)), "today"), "");
    CHECK_EQ_U64(test, screendoc_kit_read()->part_count, 152);
    CHECK_EQ_STR(test, screendoc_kit_reasons(screendoc_kit_small("", limits_parts(7, 24)), "today"), "components: must be a list of at most 160 parts.\n");
    const char *said = screendoc_kit_reasons(screendoc_kit_small("", limits_parts(1, 25)), "today");
    CHECK(test, screendoc_kit_holds(said, "part g0, children: is a list of at most 24 ids"));
}

static const char *limits_nested(uint32_t depth) {
    static char room[8192];
    core_buf_t text;
    (void)core_buf_init(&text, room, sizeof room);
    core_buf_put_str(&text, core_str_from_cstr("{\"id\":\"root\",\"component\":\"Card\",\"child\":\"c2\"}"));
    for (uint32_t level = 2; level < depth; level++) {
        core_buf_put_str(&text, core_str_from_cstr(",{\"id\":\"c"));
        core_buf_put_u64(&text, level);
        core_buf_put_str(&text, core_str_from_cstr("\",\"component\":\"Card\",\"child\":\"c"));
        core_buf_put_u64(&text, level + 1);
        core_buf_put_str(&text, core_str_from_cstr("\"}"));
    }
    core_buf_put_str(&text, core_str_from_cstr(",{\"id\":\"c"));
    core_buf_put_u64(&text, depth);
    core_buf_put_str(&text, core_str_from_cstr("\",\"component\":\"Text\",\"text\":\"x\"}"));
    return core_buf_cstr(&text);
}

static void t_sixteen_parts_inside_each_other_are_the_most(ctest_t *test) {
    CHECK_EQ_STR(test, screendoc_kit_reasons(screendoc_kit_small("", limits_nested(16)), "today"), "");
    CHECK_EQ_U64(test, screendoc_drawn(screendoc_kit_read(), NULL), 16);
    CHECK_EQ_STR(test, screendoc_kit_reasons(screendoc_kit_small("", limits_nested(17)), "today"), "part c16, child: is nested deeper than 16 parts.\n");
}

static void t_eight_sources_and_eight_reasons_are_the_most(ctest_t *test) {
    const char *part = "{\"id\":\"root\",\"component\":\"Divider\"}";
    const char *eight = screendoc_kit_repeated(",\"s#\":{\"read\":\"rota.mine\"}", 8);
    const char *nine = screendoc_kit_repeated(",\"s#\":{\"read\":\"rota.mine\"}", 9);
    CHECK_EQ_STR(test, screendoc_kit_reasons(screendoc_kit_small(eight + 1, part), "today"), "");
    CHECK_EQ_U64(test, screendoc_kit_read()->source_count, 8);
    CHECK_EQ_STR(test, screendoc_kit_reasons(screendoc_kit_small(nine + 1, part), "today"), "sources: holds more than 8 sources.\n");
    const char *wrong = screendoc_kit_repeated(",{\"id\":\"_#\",\"component\":\"Divider\"}", 12);
    const char *said = screendoc_kit_reasons(screendoc_kit_small("", screendoc_kit_joined(part, wrong, "")), "today");
    uint32_t lines = 0;
    for (const char *letter = said; *letter != '\0'; letter++) lines += *letter == '\n' ? 1 : 0;
    CHECK_EQ_U64(test, lines, SCREENDOC_REASONS_MAX);
}

static void t_a_document_of_sixteen_thousand_bytes_is_the_longest(ctest_t *test) {
    static char room[SCREENDOC_BYTES_MAX + 2];
    const char *small = screendoc_kit_small("", "{\"id\":\"root\",\"component\":\"Divider\"}");
    size_t length = strlen(small);
    memset(room, ' ', sizeof room);
    memcpy(room, small, length);
    room[SCREENDOC_BYTES_MAX] = '\0';
    CHECK_EQ_STR(test, screendoc_kit_reasons(room, "today"), "");
    room[SCREENDOC_BYTES_MAX] = ' ';
    room[SCREENDOC_BYTES_MAX + 1] = '\0';
    CHECK(test, screendoc_kit_holds(screendoc_kit_reasons(room, "today"), "screen: is longer than 32768 bytes."));
}

static void t_the_arena_holds_every_document_within_the_limits(ctest_t *test) {
    const char *full = screendoc_kit_joined("{\"components\":[{\"a\":0", screendoc_kit_repeated(",\"b#\":0", 1000), "}]}");
    const char *values = screendoc_kit_joined("[0", screendoc_kit_repeated(",0", 2998), "]");
    const char *over = screendoc_kit_joined("[0", screendoc_kit_repeated(",0", 2999), "]");
    CHECK(test, screendoc_kit_holds(screendoc_kit_reasons(full, "today"), "metadata: must be an object"));
    CHECK(test, screendoc_kit_holds(screendoc_kit_reasons(values, "today"), "screen: must be an object"));
    CHECK(test, screendoc_kit_holds(screendoc_kit_reasons(over, "today"), "screen: holds too many values"));
    const char *members = screendoc_kit_joined("{\"a\":0", screendoc_kit_repeated(",\"#\":0", 1900), "}");
    CHECK(test, screendoc_kit_holds(screendoc_kit_reasons(members, "today"), "screen: \"a\" is not known."));
    CHECK(test, !screendoc_kit_holds(screendoc_kit_reasons(members, "today"), "too many values"));
}

static void t_written_words_that_alone_fill_the_page_are_refused(ctest_t *test) {
    const char *names = screendoc_kit_joined("{\"id\":\"root\",\"component\":\"Column\",\"children\":[", screendoc_kit_repeated("\"b#\",", 10), "\"end\"]}");
    const char *button = ",{\"id\":\"b#\",\"component\":\"Button\",\"child\":\"w#\",\"action\":{\"event\":{\"name\":\"screens.open\","
                         "\"context\":{\"screen\":\"week\"}}}},{\"id\":\"w#\",\"component\":\"Text\",\"text\":\"";
    const char *words = screendoc_kit_repeated("w", 190);
    const char *buttons = screendoc_kit_repeated(screendoc_kit_joined(button, words, "\"}"), 10);
    const char *parts = screendoc_kit_joined(names, buttons, ",{\"id\":\"end\",\"component\":\"Divider\"}");
    const char *said = screendoc_kit_reasons(screendoc_kit_small("", parts), "today");
    CHECK(test, screendoc_kit_holds(said, "text: the written words alone fill the page: 5600 bytes"));
}

static bool limits_read_sound(uint32_t place, screendoc_read read) {
    screendoc_read reads[2] = {screendoc_kit_rules.reads[0], screendoc_kit_rules.reads[5]};
    screendoc_rules rules = screendoc_kit_rules;
    reads[place] = read;
    rules.reads = reads;
    rules.read_count = 2;
    return screendoc_rules_sound(&rules);
}

static bool limits_press_sound(const char *word, const char *says) {
    screendoc_press press = screendoc_kit_rules.presses[0];
    screendoc_rules rules = screendoc_kit_rules;
    press.word = word;
    press.says = says;
    rules.presses = &press;
    rules.press_count = 1;
    return screendoc_rules_sound(&rules);
}

static bool limits_shown_sound(const char *word, const char *shown) {
    screendoc_press press = screendoc_kit_rules.presses[0];
    screendoc_rules rules = screendoc_kit_rules;
    press.word = word;
    press.says = NULL;
    press.shown = shown;
    rules.presses = &press;
    rules.press_count = 1;
    return screendoc_rules_sound(&rules);
}

static void t_an_action_with_a_word_takes_the_state_that_was_shown(ctest_t *test) {
    CHECK(test, limits_shown_sound("Approve", "content_hash"));
    CHECK(test, !limits_shown_sound("Approve", NULL));
    CHECK(test, !limits_shown_sound("Approve", ""));
    CHECK(test, !limits_shown_sound("Approve", "channel"));
    CHECK(test, limits_shown_sound(NULL, NULL));
    CHECK(test, limits_shown_sound(NULL, "content_hash"));
    CHECK(test, !limits_shown_sound(NULL, "channel"));
}

static void t_an_action_that_names_a_screen_has_no_word_and_no_state(ctest_t *test) {
    screendoc_press press = {.name = "screens.open", .takes = (const char *const[]){"screen"}, .take_count = 1, .names_screen = true};
    screendoc_rules rules = screendoc_kit_rules;
    rules.presses = &press;
    rules.press_count = 1;
    CHECK(test, screendoc_rules_sound(&rules));
    press.shown = "screen";
    CHECK(test, !screendoc_rules_sound(&rules));
    press.word = "Approve";
    CHECK(test, !screendoc_rules_sound(&rules));
}

static void t_unsound_reads_are_noticed(ctest_t *test) {
    screendoc_read read = screendoc_kit_rules.reads[0];
    CHECK(test, screendoc_rules_sound(&screendoc_kit_rules));
    CHECK(test, limits_read_sound(0, read));
    read.says = "alert";
    CHECK(test, limits_read_sound(0, read));
    read.says = NULL;
    CHECK(test, !limits_read_sound(0, read));
    read.says = "nobody";
    CHECK(test, !limits_read_sound(0, read));
    read = screendoc_kit_rules.reads[0];
    read.name = "cases.list";
    CHECK(test, !limits_read_sound(0, read));
    read = screendoc_kit_rules.reads[0];
    read.choose = (const char *const[]){"channel", "nobody"};
    CHECK(test, !limits_read_sound(0, read));
    read = screendoc_kit_rules.reads[5];
    read.arguments = &(screendoc_argument){.name = "days", .least = 9, .most = 3};
    CHECK(test, !limits_read_sound(1, read));
}

static void t_unsound_presses_are_noticed(ctest_t *test) {
    screendoc_press nameless = {.name = "desk.approve"};
    screendoc_rules rules = screendoc_kit_rules;
    rules.presses = &nameless;
    rules.press_count = 1;
    CHECK(test, !screendoc_rules_sound(&rules));
    CHECK(test, limits_press_sound("Approve", "words"));
    CHECK(test, limits_press_sound("Approve", NULL));
    CHECK(test, !limits_press_sound("", NULL));
    CHECK(test, !limits_press_sound(NULL, "words"));
    CHECK(test, !limits_press_sound("Approve", ""));
}

static const char *limits_heavy_document(uint32_t groups) {
    static char room[SCREENDOC_BYTES_MAX * 2];
    core_buf_t text;
    (void)core_buf_init(&text, room, sizeof room);
    core_buf_put_str(&text, core_str_from_cstr("{\"id\":\"root\",\"component\":\"Column\",\"children\":["));
    core_buf_put_str(&text, core_str_from_cstr(screendoc_kit_repeated(",\"g#\"", groups) + 1));
    core_buf_put_str(&text, core_str_from_cstr("]}"));
    for (uint32_t group = 0; group < groups; group++) {
        const char letter[2] = {(char)('h' + group), '\0'};
        const char *ids = screendoc_kit_repeated(screendoc_kit_joined(",\"", letter, "#\""), 24);
        const char *part = "#\",\"component\":\"Text\",\"text\":\"x\",\"variant\":\"caption\",\"weight\":1,\"juiTone\":\"quiet\"}";
        const char *texts = screendoc_kit_repeated(screendoc_kit_joined(",{\"id\":\"", letter, part), 24);
        core_buf_put_str(&text, core_str_from_cstr(",{\"id\":\"g"));
        core_buf_put_u64(&text, group);
        core_buf_put_str(&text, core_str_from_cstr("\",\"component\":\"Row\",\"children\":["));
        core_buf_put_str(&text, core_str_from_cstr(ids + 1));
        core_buf_put_str(&text, core_str_from_cstr("]}"));
        core_buf_put_str(&text, core_str_from_cstr(texts));
    }
    return core_buf_cstr(&text);
}

static bool limits_too_heavy(uint32_t groups) {
    const char *said = screendoc_kit_reasons(screendoc_kit_small("", limits_heavy_document(groups)), "today");
    return screendoc_kit_holds(said, "components: together hold more than a page can take.");
}

static void t_a_document_that_no_page_can_take_is_refused(ctest_t *test) {
    CHECK(test, !limits_too_heavy(4));
    CHECK(test, limits_too_heavy(6));
}

static bool limits_name(const char *name) {
    return screendoc_name_sound(core_str_from_cstr(name), 32);
}

static void t_a_name_falls_apart_at_two_underscores_in_one_way_only(ctest_t *test) {
    static const char *const good[] = {"a", "a_b", "a1_2_c", "a_name_of_32_letters_is_the_most"};
    static const char *const wrong[] = {"", "_", "_a", "1a", "a_", "a__", "a__b", "a___b",
                                        "a-b", "a.b", "A", "aB", "a\u00e9", "a_name_of_33_letters_is_too_muchh"};
    for (size_t index = 0; index < sizeof good / sizeof *good; index++) CHECK(test, limits_name(good[index]));
    for (size_t index = 0; index < sizeof wrong / sizeof *wrong; index++) CHECK(test, !limits_name(wrong[index]));
}

CTEST_SUITE("screendoc_limits", {"a_hundred_and_sixty_parts_are_the_most", t_a_hundred_and_sixty_parts_are_the_most},
            {"sixteen_parts_inside_each_other_are_the_most", t_sixteen_parts_inside_each_other_are_the_most},
            {"eight_sources_and_eight_reasons_are_the_most", t_eight_sources_and_eight_reasons_are_the_most},
            {"a_document_of_sixteen_thousand_bytes_is_the_longest", t_a_document_of_sixteen_thousand_bytes_is_the_longest},
            {"the_arena_holds_every_document_within_the_limits", t_the_arena_holds_every_document_within_the_limits},
            {"written_words_that_alone_fill_the_page_are_refused", t_written_words_that_alone_fill_the_page_are_refused},
            {"a_name_falls_apart_at_two_underscores_in_one_way_only", t_a_name_falls_apart_at_two_underscores_in_one_way_only},
            {"a_document_that_no_page_can_take_is_refused", t_a_document_that_no_page_can_take_is_refused},
            {"unsound_reads_are_noticed", t_unsound_reads_are_noticed},
            {"an_action_with_a_word_takes_the_state_that_was_shown", t_an_action_with_a_word_takes_the_state_that_was_shown},
            {"an_action_that_names_a_screen_has_no_word_and_no_state", t_an_action_that_names_a_screen_has_no_word_and_no_state},
            {"unsound_presses_are_noticed", t_unsound_presses_are_noticed})
