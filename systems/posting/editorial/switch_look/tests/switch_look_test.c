#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/switch_look/switch_look.h"
#include "systems/posting/editorial/switch_source/tests/switch_source_kit.h"

enum { LOOK_NOW = 1000, LOOK_CHANNEL = 1, LOOK_TEXT = 8192, LOOK_MANY = 17 };

typedef struct look_seen {
    switch_list_sum sum;
    bool agreed;
    char text[LOOK_TEXT + 1];
} look_seen;

static const posting_zone_setting look_zone = {.std_offset_s = 7200, .dst_offset_s = 7200};
static look_seen look_now;

static void look_with(const char *code, uint32_t from, size_t room) {
    const goes_out_facts goes = switch_source_kit_goes(LOOK_NOW);
    const switch_look_ask ask = {.goes = &goes, .zone = &look_zone, .tool = "switch_set", .code = core_str_from_cstr(code),
                                 .from = from, .channel = LOOK_CHANNEL, .has_code = code[0] != '\0' ? 1u : 0u};
    switch_list_text text = {.data = look_now.text, .cap = room};
    memset(look_now.text, 0, sizeof look_now.text);
    look_now.agreed = switch_look_agrees(&ask, &text, &look_now.sum);
}

static void look_open(ctest_t *test, uint8_t posts) {
    switch_source_kit_clear();
    switch_source_kit_channel(LOOK_CHANNEL, POSTING_BOOK_MODE_API, 0u);
    for (uint8_t index = 0u; index < posts; index++) {
        const uint8_t mark = (uint8_t)(index + 1u);
        posting_content_post *post = switch_source_kit_post(mark, LOOK_CHANNEL);
        CHECK(test, post != NULL && switch_source_kit_approve(post, PC_FORM_SEND));
        CHECK(test, switch_source_kit_pub((uint8_t)(mark + 100u), post) != NULL);
    }
}

static bool look_says(const char *words) {
    return strstr(look_now.text, words) != NULL;
}

static void t_nothing_waits_and_no_code_is_asked(ctest_t *test) {
    look_open(test, 0u);
    look_with("", 1u, LOOK_TEXT);
    CHECK(test, look_now.agreed);
    CHECK_EQ_U64(test, look_now.sum.count, 0u);
    CHECK_EQ_STR(test, look_now.text, "");
}

static void t_a_post_is_shown_and_its_code_agrees(ctest_t *test) {
    char code[SWITCH_LIST_CODE_CHARS + 1];
    look_open(test, 1u);
    look_with("", 1u, LOOK_TEXT);
    CHECK(test, !look_now.agreed && look_says("Not switched on yet.") && look_says(look_now.sum.code));
    CHECK_EQ_U64(test, look_now.sum.count, 1u);
    memcpy(code, look_now.sum.code, sizeof code);
    look_with(code, 1u, LOOK_TEXT);
    CHECK(test, look_now.agreed);
    CHECK_EQ_STR(test, look_now.text, "");
}

static void t_another_code_is_told_so(ctest_t *test) {
    look_open(test, 1u);
    look_with("0123456789abcdef", 1u, LOOK_TEXT);
    CHECK(test, !look_now.agreed && look_says("the code is not the one of this list"));
    look_with("0123", 1u, LOOK_TEXT);
    CHECK(test, !look_now.agreed && look_says("the code is not the one of this list"));
}

static void t_a_changed_list_needs_a_new_yes(ctest_t *test) {
    char code[SWITCH_LIST_CODE_CHARS + 1];
    look_open(test, 1u);
    look_with("", 1u, LOOK_TEXT);
    memcpy(code, look_now.sum.code, sizeof code);
    look_open(test, 2u);
    look_with(code, 1u, LOOK_TEXT);
    CHECK(test, !look_now.agreed && look_says("because the list changed"));
}

static void t_the_code_stands_on_the_last_page_only(ctest_t *test) {
    char code[SWITCH_LIST_CODE_CHARS + 1];
    look_open(test, LOOK_MANY);
    look_with("", 1u, LOOK_TEXT);
    CHECK_EQ_U64(test, look_now.sum.count, LOOK_MANY);
    memcpy(code, look_now.sum.code, sizeof code);
    CHECK(test, !look_now.agreed && look_says("again with from=17") && !look_says(code));
    look_with(code, LOOK_MANY, LOOK_TEXT);
    CHECK(test, !look_now.agreed && look_says(code) && !look_says("is not the one"));
    look_with(code, 1u, LOOK_TEXT);
    CHECK(test, look_now.agreed);
}

static void t_a_line_after_the_end_shows_the_list_from_its_start(ctest_t *test) {
    look_open(test, 1u);
    look_with("", 99u, LOOK_TEXT);
    CHECK(test, !look_now.agreed && look_says(look_now.sum.code) && look_says("Not switched on yet."));
}

static void t_a_list_that_does_not_fit_agrees_to_nothing(ctest_t *test) {
    look_open(test, 1u);
    for (size_t room = 0u; room < LOOK_TEXT; room += 40u) {
        look_with("", 1u, room);
        CHECK(test, !look_now.agreed);
        if (look_says(look_now.sum.code)) return;
        CHECK(test, look_now.text[0] == '\0' || look_says("nobody can agree to it"));
    }
    CHECK(test, false);
}

static void look_open_many(ctest_t *test, uint32_t posts) {
    switch_source_kit_clear();
    switch_source_kit_channel(LOOK_CHANNEL, POSTING_BOOK_MODE_API, 0u);
    for (uint32_t index = 0u; index < posts; index++) {
        posting_content_post *post = switch_source_kit_post(1u, LOOK_CHANNEL);
        CHECK(test, post != NULL);
        memcpy(post->post_id + 4u, &index, sizeof index);
        CHECK(test, switch_source_kit_approve(post, PC_FORM_SEND));
    }
}

static void t_more_than_anybody_reads_agrees_to_nothing(ctest_t *test) {
    char code[SWITCH_LIST_CODE_CHARS + 1];
    look_open_many(test, SWITCH_LOOK_MOST);
    look_with("", 1u, LOOK_TEXT);
    CHECK(test, !look_now.agreed && look_says("Not switched on yet."));
    look_open_many(test, SWITCH_LOOK_MOST + 1u);
    look_with("", 1u, LOOK_TEXT);
    CHECK_EQ_U64(test, look_now.sum.count, SWITCH_LOOK_MOST + 1u);
    CHECK(test, !look_now.agreed && look_says("more than 128 things wait") && !look_says("from="));
    memcpy(code, look_now.sum.code, sizeof code);
    look_with(code, 1u, LOOK_TEXT);
    CHECK(test, !look_now.agreed && look_says("more than 128 things wait") && !look_says(code));
}

CTEST_SUITE("switch_look",
            {"nothing_waits_and_no_code_is_asked", t_nothing_waits_and_no_code_is_asked},
            {"a_post_is_shown_and_its_code_agrees", t_a_post_is_shown_and_its_code_agrees},
            {"another_code_is_told_so", t_another_code_is_told_so},
            {"a_changed_list_needs_a_new_yes", t_a_changed_list_needs_a_new_yes},
            {"the_code_stands_on_the_last_page_only", t_the_code_stands_on_the_last_page_only},
            {"a_line_after_the_end_shows_the_list_from_its_start", t_a_line_after_the_end_shows_the_list_from_its_start},
            {"a_list_that_does_not_fit_agrees_to_nothing", t_a_list_that_does_not_fit_agrees_to_nothing},
            {"more_than_anybody_reads_agrees_to_nothing", t_more_than_anybody_reads_agrees_to_nothing})
