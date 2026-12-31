#include <string.h>

#include "ctest/ctest.h"
#include "lib/view/screenframe/screenframe.h"

enum { ROOM_ARENA_BYTES = 4194304, ROOM_LINES_BYTES = SCREENFRAME_LINES_MAX + 1024, ROOM_POSTS = 40, ROOM_LETTERS = 300 };

static screenframe_room room_got;
static char room_bytes[ROOM_LINES_BYTES];

static const char room_page[] = "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"page\"}}\n";
static const char room_part[] = "{\"updateComponents\":{\"surfaceId\":\"page\",\"components\":[{\"id\":\"root\"}]}}\n";

static bool room_read(core_str_t lines) {
    static _Alignas(16) unsigned char bytes[ROOM_ARENA_BYTES];
    core_arena_t arena;
    return core_arena_init(&arena, bytes, sizeof bytes) && screenframe_room_of(&room_got, lines, &arena) && core_arena_used(&arena) == 0;
}

static void room_put(core_buf_t *lines, const char *words) {
    core_buf_put_str(lines, core_str_from_cstr(words));
}

static core_str_t room_with(const char *value) {
    core_buf_t lines;
    (void)core_buf_init(&lines, room_bytes, sizeof room_bytes);
    room_put(&lines, room_page);
    room_put(&lines, "{\"updateDataModel\":{\"surfaceId\":\"page\",\"value\":");
    room_put(&lines, value);
    room_put(&lines, "}}\n");
    room_put(&lines, room_part);
    return (core_str_t){.ptr = room_bytes, .len = core_buf_len(&lines)};
}

static core_str_t room_posts(uint32_t posts) {
    static char value[ROOM_LINES_BYTES];
    core_buf_t made;
    (void)core_buf_init(&made, value, sizeof value);
    room_put(&made, "{\"rows\":[");
    for (uint32_t post = 0; post < posts; post++) {
        room_put(&made, post == 0 ? "{\"text\":\"" : ",{\"text\":\"");
        for (uint32_t letter = 0; letter < ROOM_LETTERS; letter++) room_put(&made, "\u0434");
        room_put(&made, "\"}");
    }
    room_put(&made, "]}");
    return room_with(core_buf_cstr(&made));
}

static void t_each_value_counts_one(ctest_t *test) {
    CHECK(test, room_read(room_with("{}")));
    CHECK_EQ_U64(test, room_got.values, 1);
    CHECK_EQ_U64(test, room_got.bytes, 0);
    CHECK_EQ_U64(test, room_got.components, 1);
    CHECK(test, room_read(room_with("[1,true,null,[],{}]")));
    CHECK_EQ_U64(test, room_got.values, 6);
    CHECK_EQ_U64(test, room_got.bytes, 0);
}

static void t_keys_and_texts_count_in_steps_of_four(ctest_t *test) {
    CHECK(test, room_read(room_with("{\"a\":\"\"}")));
    CHECK_EQ_U64(test, room_got.values, 2);
    CHECK_EQ_U64(test, room_got.bytes, 12 + 8);
    CHECK(test, room_read(room_with("{\"abcd\":\"abcde\"}")));
    CHECK_EQ_U64(test, room_got.bytes, 12 + 16);
}

static void t_a_text_counts_as_it_is_and_not_as_it_is_written(ctest_t *test) {
    CHECK(test, room_read(room_with("[\"\\u0434\\u0434\"]")));
    CHECK_EQ_U64(test, room_got.bytes, 12);
    CHECK(test, room_read(room_with("[\"\\n\\n\\n\\n\"]")));
    CHECK_EQ_U64(test, room_got.bytes, 12);
}

static void t_forty_long_posts_do_not_fit(ctest_t *test) {
    CHECK(test, room_read(room_posts(ROOM_POSTS)));
    CHECK_EQ_U64(test, room_got.values, 2 + ROOM_POSTS * 2);
    CHECK_EQ_U64(test, room_got.bytes, 12 + ROOM_POSTS * (12 + 608));
    CHECK(test, !screenframe_room_enough(&room_got));
    CHECK(test, room_read(room_posts(ROOM_POSTS - 1)));
    CHECK(test, screenframe_room_enough(&room_got));
}

static void t_each_limit_holds_to_the_last_one(ctest_t *test) {
    screenframe_room full = {
        .values = SCREENFRAME_ROOM_VALUES, .bytes = SCREENFRAME_ROOM_BYTES, .components = SCREENFRAME_ROOM_COMPONENTS, .data_lines = 1};
    CHECK(test, screenframe_room_enough(&full));
    screenframe_room more = full;
    more.values++;
    CHECK(test, !screenframe_room_enough(&more));
    more = full;
    more.bytes++;
    CHECK(test, !screenframe_room_enough(&more));
    more = full;
    more.components++;
    CHECK(test, !screenframe_room_enough(&more));
    CHECK(test, !screenframe_room_enough(&(screenframe_room){0}));
}

static bool room_page_with(const char *part) {
    core_buf_t lines;
    (void)core_buf_init(&lines, room_bytes, sizeof room_bytes);
    room_put(&lines, "{\"updateDataModel\":{\"value\":{\"text\":\"# Garden\"}}}\n{\"updateComponents\":{\"components\":[");
    room_put(&lines, part);
    room_put(&lines, "]}}\n");
    return room_read((core_str_t){.ptr = room_bytes, .len = core_buf_len(&lines)});
}

static void t_a_page_with_a_text_that_may_be_a_heading_is_refused(ctest_t *test) {
    CHECK(test, room_page_with("{\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"/text\"}}"));
    CHECK(test, room_page_with("{\"component\":\"Text\",\"text\":\"Yes\"},{\"component\":\"Divider\"}"));
    CHECK(test, !room_page_with("{\"component\":\"Text\",\"text\":{\"@path\":\"/text\"}}"));
    CHECK(test, !room_page_with("{\"component\":\"Divider\"},{\"component\":\"Text\",\"juiVerbatim\":false,\"text\":{\"@path\":\"/text\"}}"));
}

static void t_text_and_hash_come_in_one_message(ctest_t *test) {
    static const char once[] = "{\"updateDataModel\":{\"value\":{\"text\":1,\"hash\":1}}}\n{\"updateComponents\":{\"components\":[1]}}\n";
    static const char twice[] = "{\"updateDataModel\":{\"value\":{\"text\":1}}}\n{\"updateDataModel\":{\"value\":{\"hash\":1}}}\n"
                                "{\"updateComponents\":{\"components\":[1]}}\n";
    static const char at_a_path[] = "{\"updateDataModel\":{\"path\":\"/text\",\"value\":1}}\n{\"updateComponents\":{\"components\":[1]}}\n";
    CHECK(test, room_read(core_str_from_cstr(once)));
    CHECK(test, !room_read(core_str_from_cstr(twice)));
    CHECK(test, !room_read(core_str_from_cstr(at_a_path)));
}

static void t_what_is_no_whole_page_is_refused(ctest_t *test) {
    static const char *const pages[] = {
        "",
        "\n",
        "[]\n",
        "{}\n",
        "{\"updateDataModel\":{\"value\":1}}\n",
        "{\"updateComponents\":{\"components\":[1]}}\n",
        "{\"updateDataModel\":{\"value\":1}}\n{\"updateComponents\":{\"components\":[1]}}",
        "{\"updateDataModel\":{}}\n{\"updateComponents\":{\"components\":[1]}}\n",
        "{\"updateDataModel\":{\"value\":1}}\n{\"updateComponents\":{}}\n",
        "{\"updateDataModel\":{\"value\":1},\"updateComponents\":{\"components\":[1]}}\n",
        "{\"updateDataModel\":{\"value\":1}}\n{\"updateComponents\":{\"components\":[1]}}\n{\"other\":1}\n",
    };
    for (size_t index = 0; index < sizeof pages / sizeof *pages; index++) CHECK(test, !room_read(core_str_from_cstr(pages[index])));
}

static void t_nothing_goes_past_the_count_in_another_message(ctest_t *test) {
    static const char *const pages[] = {
        "{\"createSurface\":{\"surfaceId\":\"page\",\"components\":[{\"component\":\"Text\",\"text\":{\"@path\":\"/text\"}}]}}\n"
        "{\"updateDataModel\":{\"value\":1}}\n{\"updateComponents\":{\"components\":[1]}}\n",
        "{\"createSurface\":{\"surfaceId\":\"page\",\"dataModel\":{\"text\":\"x\"}}}\n"
        "{\"updateDataModel\":{\"value\":1}}\n{\"updateComponents\":{\"components\":[1]}}\n",
        "{\"createSurface\":{\"surfaceId\":\"page\",\"components\":[{\"component\":\"Text\",\"text\":{\"@path\":\"/text\"}}]}"
        ",\"updateDataModel\":{\"value\":1}}\n"
        "{\"updateComponents\":{\"components\":[1]}}\n",
        "{\"createSurface\":{\"surfaceId\":\"page\"},\"updateComponents\":{\"components\":[1]}}\n{\"updateDataModel\":{\"value\":1}}\n",
        "{\"createSurface\":{\"surfaceId\":\"page\",\"theme\":{}}}\n{\"updateDataModel\":{\"value\":1}}\n{\"updateComponents\":{\"components\":[1]}}\n",
        "{\"deleteSurface\":{\"surfaceId\":\"page\",\"components\":[]}}\n{\"updateDataModel\":{\"value\":1}}\n{\"updateComponents\":{\"components\":[1]}}\n",
        "{\"updateDataModel\":{\"value\":1,\"more\":1}}\n{\"updateComponents\":{\"components\":[1]}}\n",
        "{\"updateDataModel\":{\"value\":1}}\n{\"updateComponents\":{\"components\":[1],\"more\":1}}\n",
        "{\"more\":1,\"updateDataModel\":{\"value\":1}}\n{\"updateComponents\":{\"components\":[1]}}\n",
    };
    for (size_t index = 0; index < sizeof pages / sizeof *pages; index++) CHECK(test, !room_read(core_str_from_cstr(pages[index])));
    CHECK(test, room_read(room_with("1")));
}

static core_str_t room_letters(size_t count, bool key) {
    static char value[ROOM_LINES_BYTES];
    core_buf_t made;
    (void)core_buf_init(&made, value, sizeof value);
    room_put(&made, key ? "{\"" : "[\"");
    for (size_t letter = 0; letter < count; letter++) core_buf_put_char(&made, 'a');
    room_put(&made, key ? "\":1}" : "\"]");
    return room_with(core_buf_cstr(&made));
}

static void t_a_text_and_a_key_have_a_longest_length(ctest_t *test) {
    CHECK(test, room_read(room_letters(SCREENFRAME_ROOM_TEXT, false)));
    CHECK(test, !room_read(room_letters(SCREENFRAME_ROOM_TEXT + 1, false)));
    CHECK(test, room_read(room_letters(SCREENFRAME_ROOM_KEY, true)));
    CHECK(test, !room_read(room_letters(SCREENFRAME_ROOM_KEY + 1, true)));
}

typedef struct room_shape {
    const char *part;
    uint32_t count;
    uint32_t kept;
} room_shape;

static core_str_t room_shaped(const room_shape *shape, uint32_t count) {
    core_buf_t lines;
    (void)core_buf_init(&lines, room_bytes, sizeof room_bytes);
    room_put(&lines, "{\"updateDataModel\":{\"value\":1}}\n{\"updateComponents\":{\"components\":[{\"id\":\"root\"}");
    for (uint32_t index = 0; index < count; index++) {
        core_buf_put_char(&lines, ',');
        for (const char *letter = shape->part; *letter != '\0'; letter++) {
            if (*letter == '#') {
                core_buf_put_u64(&lines, index);
            } else {
                core_buf_put_char(&lines, *letter);
            }
        }
    }
    room_put(&lines, "]}}\n");
    return (core_str_t){.ptr = room_bytes, .len = core_buf_len(&lines)};
}

static void t_a_page_of_one_kind_of_part_has_its_weight(ctest_t *test) {
    static const room_shape shapes[] = {
        {.count = 233,
         .kept = 27972,
         .part = "{\"id\":\"waiting_#_card\",\"component\":\"Text\",\"text\":\"xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx"
                              "xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx\"}"},
        {.count = 176,
         .kept = 19724,
         .part = "{\"id\":\"waiting_#_card\",\"component\":\"Text\",\"juiVerbatim\":true,\"variant\":\"caption\",\"weight\":1,"
                              "\"text\":{\"@path\":\"/waiting/waiting_#\"}}"},
        {.count = 80,
         .kept = 15692,
         .part = "{\"id\":\"waiting_#_card\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@call\":\"formatString\","
                              "\"args\":{\"value\":\"${formatDate(value:${/waiting/waiting_#},format:'EEE d MMM')}, ${/waiting/waiting_#}\""
                              "}}}"},
        {.count = 72,
         .kept = 17868,
         .part = "{\"id\":\"waiting_#_card\",\"component\":\"Button\",\"child\":\"waiting_#_label\",\"action\":{\"event\":{\"n"
                              "ame\":\"posts.look\",\"context\":{\"post\":{\"@path\":\"/waiting/waiting_#\"},\"state\":{\"@path\":\"/waitin"
                              "g/waiting_#\"},\"source\":\"waiting\",\"from\":\"today\"}}}},{\"id\":\"waiting_#_label\",\"component\":\"Tex"
                              "t\",\"text\":\"Look\"}"},
    };
    for (size_t index = 0; index < sizeof shapes / sizeof *shapes; index++) {
        CHECK(test, room_read(room_shaped(&shapes[index], shapes[index].count)));
        CHECK_EQ_U64(test, room_got.weight.kept, shapes[index].kept);
        CHECK(test, room_read(room_shaped(&shapes[index], shapes[index].count / 2)));
        CHECK(test, screenframe_room_enough(&room_got));
    }
}

static void t_both_weights_have_their_limit(ctest_t *test) {
    CHECK(test, room_read(room_with("1")));
    room_got.weight = (screenweight){.kept = SCREENFRAME_ROOM_KEPT, .sent = SCREENFRAME_ROOM_SENT};
    CHECK(test, screenframe_room_enough(&room_got));
    room_got.weight.kept++;
    CHECK(test, !screenframe_room_enough(&room_got));
    room_got.weight = (screenweight){.kept = SCREENFRAME_ROOM_KEPT, .sent = SCREENFRAME_ROOM_SENT + 1};
    CHECK(test, !screenframe_room_enough(&room_got));
}

static void t_deep_and_long_pages_are_refused(ctest_t *test) {
    CHECK(test, room_read(room_with("[[[[[[[[1]]]]]]]]")));
    CHECK(test, !room_read(room_with("[[[[[[[[[[[[[[[[[[1]]]]]]]]]]]]]]]]]]")));
    memset(room_bytes, ' ', sizeof room_bytes);
    CHECK(test, !room_read((core_str_t){.ptr = room_bytes, .len = SCREENFRAME_LINES_MAX + 1}));
}

static core_str_t room_of_lines(size_t least) {
    core_buf_t lines;
    (void)core_buf_init(&lines, room_bytes, sizeof room_bytes);
    room_put(&lines, "{\"updateDataModel\":{\"value\":1}}\n");
    room_put(&lines, room_part);
    while (core_buf_len(&lines) < least) room_put(&lines, room_page);
    return (core_str_t){.ptr = room_bytes, .len = core_buf_len(&lines)};
}

static void t_many_short_lines_are_refused_too(ctest_t *test) {
    CHECK(test, room_read(room_of_lines(SCREENFRAME_LINES_MAX - sizeof room_page)));
    CHECK(test, !room_read(room_of_lines(SCREENFRAME_LINES_MAX + 1)));
}

static bool room_refreshed(const char *lines) {
    static _Alignas(16) unsigned char bytes[ROOM_ARENA_BYTES];
    core_arena_t arena;
    return core_arena_init(&arena, bytes, sizeof bytes) && screenframe_room_refresh(&room_got, core_str_from_cstr(lines), &arena);
}

static void t_a_refresh_writes_each_path_once(ctest_t *test) {
    static const char *const wrong[] = {
        "",
        "{\"updateDataModel\":{\"path\":\"/b1\",\"value\":1}}\n{\"updateDataModel\":{\"path\":\"/b1\",\"value\":1}}\n",
        "{\"updateDataModel\":{\"path\":\"/form\",\"value\":1}}\n",
        "{\"updateDataModel\":{\"path\":\"/\",\"value\":1}}\n",
        "{\"updateDataModel\":{\"path\":\"\",\"value\":1}}\n",
        "{\"updateDataModel\":{\"path\":\"/b1/rows\",\"value\":1}}\n",
        "{\"updateDataModel\":{\"value\":1}}\n",
        "{\"updateDataModel\":{\"path\":\"/b1\"}}\n",
        "{\"updateDataModel\":{\"path\":\"/b1\",\"value\":1}}\n{\"updateComponents\":{\"components\":[1]}}\n",
        "{\"updateDataModel\":{\"path\":\"/b1\",\"value\":1}}\n{\"createSurface\":{\"surfaceId\":\"p1\"}}\n",
    };
    CHECK(test, room_refreshed("{\"updateDataModel\":{\"path\":\"/_\",\"value\":{\"text\":\"a\"}}}\n"
                               "{\"updateDataModel\":{\"path\":\"/b12\",\"value\":[1]}}\n"));
    CHECK_EQ_U64(test, room_got.values, 1 + 2 + 2);
    CHECK_EQ_U64(test, room_got.bytes, 12 + 12 + 12 + 12);
    for (size_t index = 0; index < sizeof wrong / sizeof *wrong; index++) CHECK(test, !room_refreshed(wrong[index]));
}

static void t_a_surface_that_brings_its_page_is_counted(ctest_t *test) {
    static const char whole[] = "{\"createSurface\":{\"surfaceId\":\"p1\",\"components\":[{\"id\":\"root\"},{\"id\":\"b\"}],\"dataModel\":{\"text\":\"a\"}}}\n";
    static const char *const wrong[] = {
        "{\"createSurface\":{\"surfaceId\":\"p1\",\"components\":[{\"id\":\"root\"}]}}\n",
        "{\"createSurface\":{\"surfaceId\":\"p1\",\"dataModel\":{}}}\n",
        "{\"createSurface\":{\"surfaceId\":\"p1\",\"components\":{\"id\":\"root\"},\"dataModel\":{}}}\n",
        "{\"createSurface\":{\"surfaceId\":\"p1\",\"components\":[{\"component\":\"Text\",\"text\":{\"@path\":\"/a\"}}],\"dataModel\":{}}}\n",
        "{\"createSurface\":{\"surfaceId\":\"p1\",\"sendDataModel\":true,\"components\":[{\"id\":\"root\"}],\"dataModel\":{}}}\n",
        "{\"createSurface\":{\"surfaceId\":\"p1\",\"components\":[{\"id\":\"root\"}],\"dataModel\":{}}}\n{\"updateDataModel\":{\"value\":1}}\n",
    };
    CHECK(test, room_read(core_str_from_cstr(whole)));
    CHECK_EQ_U64(test, room_got.components, 2);
    CHECK_EQ_U64(test, room_got.values, 2);
    CHECK_EQ_U64(test, room_got.bytes, 12 + 12);
    CHECK_EQ_U64(test, room_got.message, 512 + 56 + 72 + 2 * (56 + 8));
    CHECK(test, screenframe_room_enough(&room_got));
    for (size_t index = 0; index < sizeof wrong / sizeof *wrong; index++) CHECK(test, !room_read(core_str_from_cstr(wrong[index])));
}

static bool room_text_stands(const char *part) {
    static char line[512];
    core_buf_t out;
    (void)core_buf_init(&out, line, sizeof line);
    core_buf_put_str(&out, core_str_from_cstr("{\"createSurface\":{\"surfaceId\":\"p1\",\"components\":["));
    core_buf_put_str(&out, core_str_from_cstr(part));
    core_buf_put_str(&out, core_str_from_cstr("],\"dataModel\":{}}}\n"));
    return room_read(core_str_from_cstr(core_buf_cstr(&out)));
}

static void t_only_a_title_of_the_frame_is_a_heading_from_the_data(ctest_t *test) {
    static const char *const wrong[] = {
        "{\"id\":\"title\",\"component\":\"Text\",\"text\":{\"@path\":\"/_/title\"}}",
        "{\"id\":\"c_title\",\"component\":\"Text\",\"text\":{\"@path\":\"/_/title\"}}",
        "{\"id\":\"b1__title\",\"component\":\"Text\",\"text\":{\"@path\":\"/_/title\"}}",
        "{\"id\":\"_words\",\"component\":\"Text\",\"text\":{\"@path\":\"/_/title\"}}",
        "{\"id\":\"_title\",\"component\":\"Text\",\"juiVerbatim\":false,\"text\":{\"@path\":\"/_/title\"}}",
        "{\"id\":\"_title\",\"component\":\"Text\",\"text\":{\"@call\":\"formatString\",\"args\":{\"value\":\"${/a}\"}}}",
    };
    CHECK(test, room_text_stands("{\"id\":\"_title\",\"component\":\"Text\",\"text\":{\"@path\":\"/_/title\"}}"));
    CHECK(test, room_text_stands("{\"id\":\"_b1__title\",\"component\":\"Text\",\"text\":{\"@path\":\"/b1/_title\"}}"));
    for (size_t index = 0; index < sizeof wrong / sizeof *wrong; index++) CHECK(test, !room_text_stands(wrong[index]));
}

static void t_one_message_has_its_limit(ctest_t *test) {
    CHECK(test, room_read(room_with("1")));
    room_got.message = SCREENFRAME_ROOM_MESSAGE;
    CHECK(test, screenframe_room_enough(&room_got) && screenframe_room_at_once(&room_got));
    room_got.message = SCREENFRAME_ROOM_MESSAGE + 1;
    CHECK(test, screenframe_room_enough(&room_got) && !screenframe_room_at_once(&room_got));
}

static void t_two_pages_share_the_room_of_the_renderer(ctest_t *test) {
    const screenframe_room page = {.components = 200, .values = 900, .bytes = 20000, .weight = {.kept = SCREENFRAME_ROOM_KEPT}};
    const screenframe_held full = {.components = 312, .values = 1147, .bytes = 12768, .kept = SCREENFRAME_ALL_KEPT - SCREENFRAME_ROOM_KEPT};
    screenframe_held over[4] = {full, full, full, full};
    over[0].components = 313;
    over[1].values = 1148;
    over[2].bytes = 12769;
    over[3].kept = SCREENFRAME_ALL_KEPT - SCREENFRAME_ROOM_KEPT + 1;
    CHECK(test, screenframe_room_beside(&page, &full));
    for (size_t index = 0; index < 4; index++) CHECK(test, !screenframe_room_beside(&page, &over[index]));
    CHECK(test, !screenframe_room_beside(&page, &(screenframe_held){.values = UINT64_MAX}));
}

CTEST_SUITE("screenframe_room", {"a_refresh_writes_each_path_once", t_a_refresh_writes_each_path_once},
            {"a_surface_that_brings_its_page_is_counted", t_a_surface_that_brings_its_page_is_counted},
            {"only_a_title_of_the_frame_is_a_heading_from_the_data", t_only_a_title_of_the_frame_is_a_heading_from_the_data},
            {"one_message_has_its_limit", t_one_message_has_its_limit},
            {"two_pages_share_the_room_of_the_renderer", t_two_pages_share_the_room_of_the_renderer},
            {"each_value_counts_one", t_each_value_counts_one},
            {"keys_and_texts_count_in_steps_of_four", t_keys_and_texts_count_in_steps_of_four},
            {"a_text_counts_as_it_is_and_not_as_it_is_written", t_a_text_counts_as_it_is_and_not_as_it_is_written},
            {"forty_long_posts_do_not_fit", t_forty_long_posts_do_not_fit},
            {"each_limit_holds_to_the_last_one", t_each_limit_holds_to_the_last_one},
            {"a_page_with_a_text_that_may_be_a_heading_is_refused", t_a_page_with_a_text_that_may_be_a_heading_is_refused},
            {"text_and_hash_come_in_one_message", t_text_and_hash_come_in_one_message},
            {"what_is_no_whole_page_is_refused", t_what_is_no_whole_page_is_refused},
            {"nothing_goes_past_the_count_in_another_message", t_nothing_goes_past_the_count_in_another_message},
            {"a_text_and_a_key_have_a_longest_length", t_a_text_and_a_key_have_a_longest_length},
            {"a_page_of_one_kind_of_part_has_its_weight", t_a_page_of_one_kind_of_part_has_its_weight},
            {"both_weights_have_their_limit", t_both_weights_have_their_limit},
            {"deep_and_long_pages_are_refused", t_deep_and_long_pages_are_refused},
            {"many_short_lines_are_refused_too", t_many_short_lines_are_refused_too})
