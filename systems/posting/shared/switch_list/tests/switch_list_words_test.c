#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/shared/switch_list/switch_list.h"

typedef struct switch_list_words_atlas {
    const switch_list_item *items;
    uint32_t count;
    uint8_t reserved[4];
} switch_list_words_atlas;

static const posting_zone_setting switch_list_words_utc = {0, 0, 0, 0, 0, 0, {0}};
static const posting_zone_setting switch_list_words_bad_zone = {64801, 64801, 0, 0, 0, 0, {0}};
static const char switch_list_words_plain_head[] =
    "Not switched on yet. This is what then goes out by itself on channel 1, 1 to 1 of 1:\n";
static const char switch_list_words_wrong_head[] =
    "Not switched on: the code is not the one of this list, because the list changed or the code is another one. "
    "This is what then goes out by itself on channel 1, 1 to 1 of 1:\n";
static const char switch_list_words_one_answer[] =
    "Not switched on yet. This is what then goes out by itself on channel 1, 1 to 1 of 1:\n"
    "1. post 30000000000000000000000000000000 revision 3, a new post, 2027-01-16 10:00: \"Winter Show, doors at ten\"\n"
    "Show this list to the person who asked and wait for their yes. Only then call switch_set again with leaves=\""
    "a8faca1c166248bb\".\n";
static const char switch_list_words_cut_expected[] =
    ": \"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa ...\"\n";
static const char switch_list_words_cut_two[] =
    "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\xC3\xA9";
static const char switch_list_words_cut_three[] =
    "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\xE2\x82\xAC";
static const char switch_list_words_cut_four[] =
    "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa\xF0\x9F\x98\x80";
static const char switch_list_words_messy[] = "a\nb\r\tc\"d\001e";
static const char switch_list_words_messy_line[] =
    "1. post 01000000000000000000000000000000 revision 1, a new post, at once: \"a b  c d e\"\n";

static const switch_list_item switch_list_words_one[1] = {{
    .post_id = {0x30},
    .pub_id = {0},
    .due_utc = 1800093600,
    .revision = 3,
    .kind = SWITCH_LIST_NEW_POST,
    .waits = SWITCH_LIST_WAITS_NOTHING,
    .is_under_way = 0,
    .text = {"Winter Show, doors at ten", 25}
}};

static switch_list_item switch_list_words_items[64];
static char switch_list_words_output[4096];
static char switch_list_words_other[4096];
static char switch_list_words_room[512];

static bool switch_list_words_read(const void *facts, uint32_t place, switch_list_item *out) {
    const switch_list_words_atlas *atlas = facts;
    if (atlas == NULL || place >= atlas->count) return false;
    *out = atlas->items[place];
    return true;
}

static switch_list_ask switch_list_words_make_ask(const switch_list_words_atlas *atlas, uint32_t places,
                                                   const posting_zone_setting *zone) {
    switch_list_ask ask = {0};
    ask.facts = atlas;
    ask.read = switch_list_words_read;
    ask.zone = zone;
    ask.tool = "switch_set";
    ask.now_utc = 0;
    ask.places = places;
    ask.from = 1;
    ask.channel = 1;
    return ask;
}

static void switch_list_words_render(char *data, size_t cap, const switch_list_ask *ask, switch_list_sum *sum) {
    switch_list_text text = {data, cap, 0, false, {0}};
    switch_list_sum_of(ask, sum);
    switch_list_write(&text, ask, sum);
    data[text.used] = '\0';
}

static uint8_t switch_list_words_low_byte(uint32_t value) {
    uint8_t out = 0;
    memcpy(&out, &value, 1u);
    return out;
}

static switch_list_item switch_list_words_basic(uint8_t mark) {
    switch_list_item item = {0};
    item.post_id[0] = mark;
    item.revision = 1;
    item.kind = SWITCH_LIST_NEW_POST;
    item.waits = SWITCH_LIST_WAITS_NOTHING;
    item.text = (core_str_t){NULL, 0};
    return item;
}

static void switch_list_words_has_lines(ctest_t *test, const char *output, const char *const *lines, size_t count) {
    for (size_t index = 0; index < count; index++) CHECK(test, strstr(output, lines[index]) != NULL);
}

static bool switch_list_words_all_sentinel(const char *buffer, size_t count) {
    for (size_t index = 0; index < count; index++) {
        if (buffer[index] != 'x') return false;
    }
    return true;
}

static void switch_list_words_check_long(ctest_t *test, const char *text, size_t length) {
    switch_list_words_atlas atlas = {switch_list_words_items, 1, {0}};
    switch_list_sum sum;
    switch_list_words_items[0] = switch_list_words_basic(1u);
    switch_list_words_items[0].text = (core_str_t){text, length};
    switch_list_ask ask = switch_list_words_make_ask(&atlas, 1u, &switch_list_words_utc);
    switch_list_words_render(switch_list_words_output, sizeof switch_list_words_output - 1u, &ask, &sum);
    CHECK(test, strstr(switch_list_words_output, switch_list_words_cut_expected) != NULL);
}

static void switch_list_words_test_every_kind(ctest_t *test) {
    static const char *const lines[3] = {
        "1. post 11000000000000000000000000000000 revision 5, a new post, at once: \"Hello\"\n",
        "2. post 22000000000000000000000000000000 revision 5, a new text for the post that is online, at once: \"Hello\"\n",
        "3. post 33000000000000000000000000000000 revision 5, the deletion of the post that is online, at once\n"
    };
    switch_list_words_atlas atlas = {switch_list_words_items, 3, {0}};
    switch_list_sum sum;
    switch_list_words_items[0] = switch_list_words_basic(0x11u);
    switch_list_words_items[0].revision = 5;
    switch_list_words_items[0].text = (core_str_t){"Hello", 5};
    switch_list_words_items[1] = switch_list_words_basic(0x22u);
    switch_list_words_items[1].revision = 5;
    switch_list_words_items[1].kind = SWITCH_LIST_NEW_TEXT;
    switch_list_words_items[1].text = (core_str_t){"Hello", 5};
    switch_list_words_items[2] = switch_list_words_basic(0x33u);
    switch_list_words_items[2].revision = 5;
    switch_list_words_items[2].kind = SWITCH_LIST_DELETION;
    switch_list_words_items[2].text = (core_str_t){"Ignored", 7};
    switch_list_ask ask = switch_list_words_make_ask(&atlas, 3u, &switch_list_words_utc);
    switch_list_words_render(switch_list_words_output, sizeof switch_list_words_output - 1u, &ask, &sum);
    CHECK(test, strstr(switch_list_words_output, "1 to 3 of 3:") != NULL);
    switch_list_words_has_lines(test, switch_list_words_output, lines, 3u);
    CHECK(test, strstr(switch_list_words_output, "Ignored") == NULL);
}

static const char switch_list_words_no_time[] =
    "9. post 09000000000000000000000000000000 revision 1, a new post, as soon as it can; "
    "has no time yet: it goes out when its week or a person gives it one\n";

static void switch_list_words_test_every_wait(ctest_t *test) {
    static const char *const lines[9] = {
        "1. post 01000000000000000000000000000000 revision 1, a new post, at once\n",
        "2. post 02000000000000000000000000000000 revision 1, a new post, as soon as it can; waits until the channel is enabled\n",
        "3. post 03000000000000000000000000000000 revision 1, a new post, as soon as it can; waits for the switch\n",
        "4. post 04000000000000000000000000000000 revision 1, a new post, as soon as it can; waits for its place\n",
        "5. post 05000000000000000000000000000000 revision 1, a new post, as soon as it can; waits, because its day is a quiet day\n",
        "6. post 06000000000000000000000000000000 revision 1, a new post, as soon as it can; waits, because the text is too long\n",
        "7. post 07000000000000000000000000000000 revision 1, a new post, as soon as it can; waits, because a word or a price in it is not allowed\n",
        "8. post 08000000000000000000000000000000 revision 1, a new post, as soon as it can; waits for the key of the channel's bot\n",
        switch_list_words_no_time
    };
    switch_list_words_atlas atlas = {switch_list_words_items, 9, {0}};
    switch_list_sum sum;
    for (uint32_t index = 0; index < 9u; index++) {
        uint8_t mark = switch_list_words_low_byte(index + 1u);
        switch_list_words_items[index] = switch_list_words_basic(mark);
        switch_list_words_items[index].waits = switch_list_words_low_byte(index);
    }
    switch_list_ask ask = switch_list_words_make_ask(&atlas, 9u, &switch_list_words_utc);
    switch_list_words_render(switch_list_words_output, sizeof switch_list_words_output - 1u, &ask, &sum);
    CHECK(test, strstr(switch_list_words_output, "1 to 9 of 9:") != NULL);
    switch_list_words_has_lines(test, switch_list_words_output, lines, 9u);
}

static void switch_list_words_test_no_time_is_said_beside_another_wait(ctest_t *test) {
    static const char *const lines[3] = {
        "as soon as it can; waits for its place; has no time yet: it goes out when its week or a person gives it one\n",
        "as soon as it can; waits for the key of the channel's bot; has no time yet: it goes out when its week or a person "
        "gives it one\n",
        "revision 1, a new post, as soon as it can; has no time yet: it goes out when its week or a person gives it one\n"
    };
    static const uint8_t waits[3] = {SWITCH_LIST_WAITS_PLACE, SWITCH_LIST_WAITS_KEY, SWITCH_LIST_WAITS_TIME};
    switch_list_words_atlas atlas = {switch_list_words_items, 3, {0}};
    switch_list_sum sum;
    for (uint32_t index = 0; index < 3u; index++) {
        switch_list_words_items[index] = switch_list_words_basic(switch_list_words_low_byte(index + 1u));
        switch_list_words_items[index].waits = waits[index];
        switch_list_words_items[index].has_no_time = 1u;
    }
    switch_list_ask ask = switch_list_words_make_ask(&atlas, 3u, &switch_list_words_utc);
    switch_list_words_render(switch_list_words_output, sizeof switch_list_words_output - 1u, &ask, &sum);
    switch_list_words_has_lines(test, switch_list_words_output, lines, 3u);
}

static void switch_list_words_test_a_long_text_is_cut_between_letters(ctest_t *test) {
    switch_list_words_check_long(test, switch_list_words_cut_two, sizeof switch_list_words_cut_two - 1u);
    switch_list_words_check_long(test, switch_list_words_cut_three, sizeof switch_list_words_cut_three - 1u);
    switch_list_words_check_long(test, switch_list_words_cut_four, sizeof switch_list_words_cut_four - 1u);
}

static void switch_list_words_test_line_breaks_and_quotes_become_spaces(ctest_t *test) {
    switch_list_words_atlas atlas = {switch_list_words_items, 1, {0}};
    switch_list_sum sum;
    switch_list_words_items[0] = switch_list_words_basic(1u);
    switch_list_words_items[0].text = (core_str_t){switch_list_words_messy, sizeof switch_list_words_messy - 1u};
    switch_list_ask ask = switch_list_words_make_ask(&atlas, 1u, &switch_list_words_utc);
    switch_list_words_render(switch_list_words_output, sizeof switch_list_words_output - 1u, &ask, &sum);
    CHECK(test, strstr(switch_list_words_output, switch_list_words_messy_line) != NULL);
}

static void switch_list_words_test_without_a_zone_the_seconds_stand(ctest_t *test) {
    switch_list_words_atlas atlas = {switch_list_words_items, 1, {0}};
    switch_list_sum sum;
    switch_list_words_items[0] = switch_list_words_basic(1u);
    switch_list_words_items[0].due_utc = 1234567890;
    switch_list_ask ask = switch_list_words_make_ask(&atlas, 1u, NULL);
    switch_list_words_render(switch_list_words_output, sizeof switch_list_words_output - 1u, &ask, &sum);
    CHECK(test, strstr(switch_list_words_output,
                       "1. post 01000000000000000000000000000000 revision 1, a new post, at 1234567890 seconds UTC\n") != NULL);
    ask.zone = &switch_list_words_bad_zone;
    switch_list_words_render(switch_list_words_output, sizeof switch_list_words_output - 1u, &ask, &sum);
    CHECK(test, strstr(switch_list_words_output,
                       "1. post 01000000000000000000000000000000 revision 1, a new post, at 1234567890 seconds UTC\n") != NULL);
}

static void switch_list_words_test_due_now_is_at_once_and_a_second_later_is_not(ctest_t *test) {
    switch_list_words_atlas atlas = {switch_list_words_items, 1, {0}};
    switch_list_sum sum;
    switch_list_words_items[0] = switch_list_words_basic(1u);
    switch_list_words_items[0].due_utc = 2000;
    switch_list_ask ask = switch_list_words_make_ask(&atlas, 1u, NULL);
    ask.now_utc = 2000;
    switch_list_words_render(switch_list_words_output, sizeof switch_list_words_output - 1u, &ask, &sum);
    CHECK(test, strstr(switch_list_words_output,
                       "1. post 01000000000000000000000000000000 revision 1, a new post, at once\n") != NULL);
    ask.now_utc = 1999;
    switch_list_words_render(switch_list_words_output, sizeof switch_list_words_output - 1u, &ask, &sum);
    CHECK(test, strstr(switch_list_words_output,
                       "1. post 01000000000000000000000000000000 revision 1, a new post, at 2000 seconds UTC\n") != NULL);
}

static void switch_list_words_test_a_wrong_code_says_so(ctest_t *test) {
    switch_list_words_atlas atlas = {switch_list_words_items, 1, {0}};
    switch_list_sum sum;
    switch_list_words_items[0] = switch_list_words_basic(1u);
    switch_list_ask ask = switch_list_words_make_ask(&atlas, 1u, &switch_list_words_utc);
    switch_list_words_render(switch_list_words_output, sizeof switch_list_words_output - 1u, &ask, &sum);
    CHECK(test, strstr(switch_list_words_output, switch_list_words_plain_head) != NULL);
    CHECK(test, strstr(switch_list_words_output, "the code is not the one") == NULL);
    ask.is_code_wrong = 1u;
    switch_list_words_render(switch_list_words_other, sizeof switch_list_words_other - 1u, &ask, &sum);
    CHECK(test, strstr(switch_list_words_other, switch_list_words_wrong_head) != NULL);
    CHECK(test, strstr(switch_list_words_other, "Not switched on yet.") == NULL);
}

static void switch_list_words_test_no_room_leaves_nothing_behind(ctest_t *test) {
    switch_list_words_atlas atlas = {switch_list_words_one, 1, {0}};
    switch_list_ask ask = switch_list_words_make_ask(&atlas, 1u, &switch_list_words_utc);
    switch_list_sum sum;
    size_t needed = sizeof switch_list_words_one_answer - 1u;
    switch_list_sum_of(&ask, &sum);
    for (size_t room = 0; room <= needed; room++) {
        switch_list_text text = {switch_list_words_room, room, 0, false, {0}};
        memset(switch_list_words_room, 'x', needed + 16u);
        switch_list_write(&text, &ask, &sum);
        if (room < needed) {
            CHECK(test, text.is_full);
            CHECK_EQ_U64(test, text.used, 0);
            CHECK(test, switch_list_words_all_sentinel(switch_list_words_room, needed));
        } else {
            CHECK(test, !text.is_full);
            CHECK_EQ_U64(test, text.used, needed);
            CHECK(test, memcmp(switch_list_words_room, switch_list_words_one_answer, needed) == 0);
        }
    }
}

CTEST_SUITE("switch_list_words",
    {"every_kind", switch_list_words_test_every_kind},
    {"every_wait", switch_list_words_test_every_wait},
    {"no_time_beside_another_wait", switch_list_words_test_no_time_is_said_beside_another_wait},
    {"a_long_text_is_cut_between_letters", switch_list_words_test_a_long_text_is_cut_between_letters},
    {"line_breaks_and_quotes_become_spaces", switch_list_words_test_line_breaks_and_quotes_become_spaces},
    {"without_a_zone_the_seconds_stand", switch_list_words_test_without_a_zone_the_seconds_stand},
    {"due_now_is_at_once_and_a_second_later_is_not", switch_list_words_test_due_now_is_at_once_and_a_second_later_is_not},
    {"a_wrong_code_says_so", switch_list_words_test_a_wrong_code_says_so},
    {"no_room_leaves_nothing_behind", switch_list_words_test_no_room_leaves_nothing_behind})
