#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/shared/switch_list/switch_list.h"

typedef struct switch_list_order_atlas {
    const switch_list_item *items;
    const uint32_t *places;
    uint32_t count;
    uint8_t reserved[4];
} switch_list_order_atlas;

static const posting_zone_setting switch_list_order_utc = {0, 0, 0, 0, 0, 0, {0}};
static const char switch_list_order_code_one[] = "a8faca1c166248bb";
static const char switch_list_order_code_empty[] = "61c3a516478dd4cd";
static const char switch_list_order_code_seventeen[] = "1763ca89f4678fa4";
static const char switch_list_order_one_answer[] =
    "Not switched on yet. This is what then goes out by itself on channel 1, 1 to 1 of 1:\n"
    "1. post 30000000000000000000000000000000 revision 3, a new post, 2027-01-16 10:00: \"Winter Show, doors at ten\"\n"
    "Show this list to the person who asked and wait for their yes. Only then call switch_set again with leaves=\""
    "a8faca1c166248bb\".\n";

static switch_list_item switch_list_order_items[64];
static uint32_t switch_list_order_places[64];
static char switch_list_order_output[8192];
static char switch_list_order_other[8192];
static char switch_list_order_combined[16384];

static bool switch_list_order_read(const void *facts, uint32_t place, switch_list_item *out) {
    const switch_list_order_atlas *atlas = facts;
    uint32_t index = place;
    if (atlas == NULL || place >= atlas->count) return false;
    if (atlas->places != NULL) index = atlas->places[place];
    if (index >= atlas->count) return false;
    *out = atlas->items[index];
    return true;
}

static switch_list_ask switch_list_order_make_ask(const switch_list_order_atlas *atlas, uint32_t places,
                                                   uint32_t from) {
    switch_list_ask ask = {0};
    ask.facts = atlas;
    ask.read = switch_list_order_read;
    ask.zone = &switch_list_order_utc;
    ask.tool = "switch_set";
    ask.now_utc = 0;
    ask.places = places;
    ask.from = from;
    ask.channel = 1;
    return ask;
}

static void switch_list_order_render(char *data, size_t cap, const switch_list_ask *ask, switch_list_sum *sum) {
    switch_list_text text = {data, cap, 0, false, {0}};
    switch_list_sum_of(ask, sum);
    switch_list_write(&text, ask, sum);
    data[text.used] = '\0';
}

static switch_list_item switch_list_order_basic(uint8_t mark) {
    switch_list_item item = {0};
    item.post_id[0] = mark;
    item.revision = 1;
    item.kind = SWITCH_LIST_NEW_POST;
    item.waits = SWITCH_LIST_WAITS_NOTHING;
    item.text = (core_str_t){NULL, 0};
    return item;
}

static bool switch_list_order_before(const char *text, const char *first, const char *second) {
    const char *left = strstr(text, first);
    const char *right = strstr(text, second);
    if (left == NULL || right == NULL) return false;
    return left < right;
}

static size_t switch_list_order_newlines(const char *text) {
    size_t count = 0;
    for (size_t index = 0; text[index] != '\0'; index++) {
        if (text[index] == '\n') count++;
    }
    return count;
}

static uint32_t switch_list_order_next(uint32_t *state) {
    uint32_t value = *state * 1664525u + 1013904223u;
    *state = value;
    return value;
}

static uint8_t switch_list_order_low_byte(uint32_t value) {
    uint8_t out = 0;
    memcpy(&out, &value, 1u);
    return out;
}

static void switch_list_order_build_forty(void) {
    uint32_t state = 20261228u;
    for (uint32_t index = 0; index < 64u; index++) switch_list_order_places[index] = index;
    for (uint32_t index = 0; index < 40u; index++) {
        switch_list_item item = {0};
        uint32_t value = switch_list_order_next(&state);
        for (uint32_t byte = 0; byte < SWITCH_LIST_ID_BYTES; byte++) {
            item.post_id[byte] = switch_list_order_low_byte(value);
            value = switch_list_order_next(&state);
        }
        value = switch_list_order_next(&state);
        for (uint32_t byte = 0; byte < SWITCH_LIST_ID_BYTES; byte++) {
            item.pub_id[byte] = switch_list_order_low_byte(value);
            value = switch_list_order_next(&state);
        }
            item.due_utc = (int64_t)(switch_list_order_next(&state) % 1000u);
        item.revision = switch_list_order_next(&state);
        item.kind = switch_list_order_low_byte(switch_list_order_next(&state) % 3u + 1u);
            item.waits = switch_list_order_low_byte(switch_list_order_next(&state) % 8u);
        item.is_under_way = switch_list_order_low_byte(switch_list_order_next(&state) % 2u);
        item.text = (core_str_t){NULL, 0};
        switch_list_order_items[index] = item;
    }
    for (uint32_t place = 0; place < 40u; place++) {
        switch_list_order_places[place] = (place * 17u + 7u) % 40u;
    }
}

static void switch_list_order_id_text(const switch_list_item *item, char out[33]) {
    static const char digits[16] = "0123456789abcdef";
    for (size_t index = 0; index < SWITCH_LIST_ID_BYTES; index++) {
        uint32_t wide = item->post_id[index];
        out[index * 2u] = digits[wide >> 4];
        out[index * 2u + 1u] = digits[wide & 15u];
    }
    out[32] = '\0';
}

static size_t switch_list_order_occurrences(const char *text, const char *needle) {
    size_t count = 0;
    size_t length = strlen(needle);
    const char *cursor = text;
    while ((cursor = strstr(cursor, needle)) != NULL) {
        count++;
        cursor += length;
    }
    return count;
}

static void switch_list_order_check_ids(ctest_t *test, const char *text, uint32_t count) {
    for (uint32_t index = 0; index < count; index++) {
        char shown_id[33];
        switch_list_order_id_text(&switch_list_order_items[index], shown_id);
        CHECK(test, switch_list_order_occurrences(text, shown_id) == 1u);
    }
}

static void switch_list_order_check_from(ctest_t *test, const switch_list_order_atlas *atlas, uint32_t from,
                                         const char *range_text) {
    switch_list_ask ask = switch_list_order_make_ask(atlas, 40u, from);
    switch_list_sum sum;
    switch_list_order_render(switch_list_order_output, sizeof switch_list_order_output - 1u, &ask, &sum);
    CHECK(test, strstr(switch_list_order_output, range_text) != NULL);
}

static void switch_list_order_test_nothing_waits_writes_nothing(ctest_t *test) {
    switch_list_order_atlas atlas = {switch_list_order_items, NULL, 0, {0}};
    switch_list_ask ask = switch_list_order_make_ask(&atlas, 4u, 1u);
    switch_list_sum sum;
    char buffer[16];
    switch_list_text text = {buffer, 10u, 3u, false, {0}};
    memset(buffer, 'x', sizeof buffer);
    switch_list_sum_of(&ask, &sum);
    switch_list_write(&text, &ask, &sum);
    CHECK_EQ_U64(test, sum.count, 0);
    CHECK_EQ_STR(test, sum.code, switch_list_order_code_empty);
    CHECK_EQ_U64(test, text.used, 3);
    CHECK(test, !text.is_full);
    CHECK(test, buffer[0] == 'x' && buffer[15] == 'x');
}

static void switch_list_order_test_one_post_is_one_line(ctest_t *test) {
    static const switch_list_item one_items[1] = {{
        .post_id = {0x30},
        .pub_id = {0},
        .due_utc = 1800093600,
        .revision = 3,
        .kind = SWITCH_LIST_NEW_POST,
        .waits = SWITCH_LIST_WAITS_NOTHING,
        .is_under_way = 0,
        .text = {"Winter Show, doors at ten", 25}
    }};
    switch_list_order_atlas atlas = {one_items, NULL, 1, {0}};
    switch_list_ask ask = switch_list_order_make_ask(&atlas, 1u, 1u);
    switch_list_sum sum;
    switch_list_order_render(switch_list_order_output, sizeof switch_list_order_output - 1u, &ask, &sum);
    CHECK_EQ_STR(test, switch_list_order_output, switch_list_order_one_answer);
    CHECK_EQ_STR(test, sum.code, switch_list_order_code_one);
    CHECK_EQ_U64(test, sum.count, 1);
}

static void switch_list_order_test_deletions_come_last(ctest_t *test) {
    switch_list_order_items[0] = switch_list_order_basic(1u);
    switch_list_order_items[1] = switch_list_order_basic(2u);
    switch_list_order_items[1].due_utc = 100;
    switch_list_order_items[2] = switch_list_order_basic(3u);
    switch_list_order_items[2].kind = SWITCH_LIST_DELETION;
    switch_list_order_items[3] = switch_list_order_basic(4u);
    switch_list_order_items[3].kind = SWITCH_LIST_NEW_TEXT;
    switch_list_order_items[3].due_utc = 50;
    switch_list_order_atlas atlas = {switch_list_order_items, NULL, 4, {0}};
    switch_list_ask ask = switch_list_order_make_ask(&atlas, 4u, 1u);
    switch_list_sum sum;
    switch_list_order_render(switch_list_order_output, sizeof switch_list_order_output - 1u, &ask, &sum);
    CHECK(test, switch_list_order_before(switch_list_order_output, "01000000000000000000000000000000",
                                         "04000000000000000000000000000000"));
    CHECK(test, switch_list_order_before(switch_list_order_output, "04000000000000000000000000000000",
                                         "03000000000000000000000000000000"));
    CHECK(test, switch_list_order_before(switch_list_order_output, "03000000000000000000000000000000",
                                         "02000000000000000000000000000000"));
    CHECK(test, strstr(switch_list_order_output, "1 to 4 of 4:") != NULL);
}

static void switch_list_order_test_equal_times_are_ordered_by_kind_then_id(ctest_t *test) {
    switch_list_order_items[0] = switch_list_order_basic(0x10u);
    switch_list_order_items[0].kind = SWITCH_LIST_NEW_TEXT;
    switch_list_order_items[1] = switch_list_order_basic(0x20u);
    switch_list_order_items[2] = switch_list_order_basic(0x30u);
    switch_list_order_items[2].kind = SWITCH_LIST_DELETION;
    switch_list_order_items[3] = switch_list_order_basic(0x05u);
    switch_list_order_items[4] = switch_list_order_basic(0x40u);
    switch_list_order_items[4].revision = 2u;
    switch_list_order_items[5] = switch_list_order_basic(0x40u);
    switch_list_order_items[5].revision = 1u;
    switch_list_order_atlas atlas = {switch_list_order_items, NULL, 6, {0}};
    switch_list_ask ask = switch_list_order_make_ask(&atlas, 6u, 1u);
    switch_list_sum sum;
    switch_list_order_render(switch_list_order_output, sizeof switch_list_order_output - 1u, &ask, &sum);
    CHECK(test, switch_list_order_before(switch_list_order_output, "05000000000000000000000000000000",
                                         "20000000000000000000000000000000"));
    CHECK(test, switch_list_order_before(switch_list_order_output, "20000000000000000000000000000000",
                                         "10000000000000000000000000000000"));
    CHECK(test, switch_list_order_before(switch_list_order_output, "10000000000000000000000000000000",
                                         "30000000000000000000000000000000"));
    CHECK(test, switch_list_order_before(switch_list_order_output, "40000000000000000000000000000000 revision 1",
                                         "40000000000000000000000000000000 revision 2"));
}

static void switch_list_order_test_sixteen_things_are_one_page(ctest_t *test) {
    for (uint32_t index = 0; index < 16u; index++) switch_list_order_items[index] = switch_list_order_basic(1u);
    switch_list_order_atlas atlas = {switch_list_order_items, NULL, 16, {0}};
    switch_list_ask ask = switch_list_order_make_ask(&atlas, 16u, 1u);
    switch_list_sum sum;
    switch_list_order_render(switch_list_order_output, sizeof switch_list_order_output - 1u, &ask, &sum);
    CHECK_EQ_U64(test, switch_list_order_newlines(switch_list_order_output), 18);
    CHECK(test, strstr(switch_list_order_output, "1 to 16 of 16:") != NULL);
    CHECK(test, strstr(switch_list_order_output, "1. post ") != NULL);
    CHECK(test, strstr(switch_list_order_output, "16. post ") != NULL);
    CHECK(test, strstr(switch_list_order_output, "More follow") == NULL);
    CHECK(test, strstr(switch_list_order_output, "Only then call switch_set again with leaves=\"") != NULL);
}

static void switch_list_order_test_seventeen_things_are_two_pages_and_the_code_stands_on_the_second(ctest_t *test) {
    for (uint32_t index = 0; index < 17u; index++) {
        switch_list_order_items[index] = switch_list_order_basic(switch_list_order_low_byte(index + 1u));
    }
    switch_list_order_atlas atlas = {switch_list_order_items, NULL, 17, {0}};
    switch_list_ask first_ask = switch_list_order_make_ask(&atlas, 17u, 1u);
    switch_list_ask second_ask = switch_list_order_make_ask(&atlas, 17u, 17u);
    switch_list_sum first_sum;
    switch_list_sum second_sum;
    switch_list_order_render(switch_list_order_output, sizeof switch_list_order_output - 1u, &first_ask, &first_sum);
    switch_list_order_render(switch_list_order_other, sizeof switch_list_order_other - 1u, &second_ask, &second_sum);
    CHECK_EQ_U64(test, first_sum.count, 17);
    CHECK(test, strstr(switch_list_order_output, "1 to 16 of 17:") != NULL);
    CHECK(test, strstr(switch_list_order_output, "More follow: call switch_set again with from=17.") != NULL);
    CHECK(test, strstr(switch_list_order_output, "leaves=") == NULL);
    CHECK(test, strstr(switch_list_order_output, switch_list_order_code_seventeen) == NULL);
    CHECK(test, strstr(switch_list_order_other, "17 to 17 of 17:") != NULL);
    CHECK(test, strstr(switch_list_order_other, "More follow") == NULL);
    CHECK(test, strstr(switch_list_order_other, "17. post 11000000000000000000000000000000") != NULL);
    CHECK(test, strstr(switch_list_order_other, "leaves=\"1763ca89f4678fa4\".\n") != NULL);
}

static void switch_list_order_test_last_read_due_at_once_stands_on_the_first_page(ctest_t *test) {
    for (uint32_t index = 0; index < 17u; index++) {
        switch_list_order_items[index] = switch_list_order_basic(switch_list_order_low_byte(index + 1u));
        switch_list_order_items[index].due_utc = 5000;
    }
    switch_list_order_items[16].due_utc = 100;
    switch_list_order_atlas atlas = {switch_list_order_items, NULL, 17, {0}};
    switch_list_ask ask = switch_list_order_make_ask(&atlas, 17u, 1u);
    ask.now_utc = 100;
    switch_list_sum sum;
    switch_list_order_render(switch_list_order_output, sizeof switch_list_order_output - 1u, &ask, &sum);
    CHECK(test, strstr(switch_list_order_output, "1 to 16 of 17:") != NULL);
    CHECK(test, strstr(switch_list_order_output, "1. post 11000000000000000000000000000000") != NULL);
    CHECK(test, strstr(switch_list_order_output, switch_list_order_code_seventeen) == NULL);
}

static void switch_list_order_test_every_page_together_shows_each_thing_once(ctest_t *test) {
    size_t combined_used = 0;
    switch_list_order_build_forty();
    switch_list_order_atlas atlas = {switch_list_order_items, switch_list_order_places, 40, {0}};
    for (uint32_t page = 0; page < 3u; page++) {
        switch_list_ask ask = switch_list_order_make_ask(&atlas, 40u, page * 16u + 1u);
        switch_list_sum sum;
        size_t used;
        switch_list_order_render(switch_list_order_output, sizeof switch_list_order_output - 1u, &ask, &sum);
        used = strlen(switch_list_order_output);
        memcpy(switch_list_order_combined + combined_used, switch_list_order_output, used);
        combined_used += used;
    }
    switch_list_order_combined[combined_used] = '\0';
    switch_list_order_check_ids(test, switch_list_order_combined, 40u);
    CHECK(test, strstr(switch_list_order_combined, "1 to 16 of 40:") != NULL);
    CHECK(test, strstr(switch_list_order_combined, "17 to 32 of 40:") != NULL);
    CHECK(test, strstr(switch_list_order_combined, "33 to 40 of 40:") != NULL);
    CHECK(test, strstr(switch_list_order_combined, "from=17") != NULL);
    CHECK(test, strstr(switch_list_order_combined, "from=33") != NULL);
}

static void switch_list_order_test_from_in_the_middle_and_behind_the_end(ctest_t *test) {
    switch_list_order_build_forty();
    switch_list_order_atlas atlas = {switch_list_order_items, switch_list_order_places, 40, {0}};
    switch_list_order_check_from(test, &atlas, 0u, "1 to 16 of 40:");
    switch_list_order_check_from(test, &atlas, 1u, "1 to 16 of 40:");
    switch_list_order_check_from(test, &atlas, 17u, "17 to 32 of 40:");
    switch_list_order_check_from(test, &atlas, 20u, "17 to 32 of 40:");
    switch_list_order_check_from(test, &atlas, 32u, "17 to 32 of 40:");
    switch_list_order_check_from(test, &atlas, 33u, "33 to 40 of 40:");
    switch_list_order_check_from(test, &atlas, 40u, "33 to 40 of 40:");
    switch_list_order_check_from(test, &atlas, 41u, "33 to 40 of 40:");
    switch_list_order_check_from(test, &atlas, 100u, "33 to 40 of 40:");
}

CTEST_SUITE("switch_list_order",
    {"nothing_waits_writes_nothing", switch_list_order_test_nothing_waits_writes_nothing},
    {"one_post_is_one_line", switch_list_order_test_one_post_is_one_line},
    {"deletions_come_last", switch_list_order_test_deletions_come_last},
    {"equal_times_are_ordered_by_kind_then_id", switch_list_order_test_equal_times_are_ordered_by_kind_then_id},
    {"sixteen_things_are_one_page", switch_list_order_test_sixteen_things_are_one_page},
    {"seventeen_things_are_two_pages_and_the_code_stands_on_the_second",
     switch_list_order_test_seventeen_things_are_two_pages_and_the_code_stands_on_the_second},
    {"last_read_due_at_once_stands_on_the_first_page",
     switch_list_order_test_last_read_due_at_once_stands_on_the_first_page},
    {"every_page_together_shows_each_thing_once", switch_list_order_test_every_page_together_shows_each_thing_once},
    {"from_in_the_middle_and_behind_the_end", switch_list_order_test_from_in_the_middle_and_behind_the_end})
