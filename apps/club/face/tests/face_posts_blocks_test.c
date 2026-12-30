#include <stdio.h>
#include <string.h>

#include "apps/club/screens/clubd_screens.h"
#include "lib/mod/screenbook/catalog/screenbook_book.h"
#include "apps/club/face/tests/face_day_kit.h"
#include "apps/club/face/tests/face_posts_stage.h"
#include "ctest/ctest.h"

static const char posts_role_words[] = "You may not read the posts yet.";
static const char *const posts_blocks[] = {"posts_waiting", "posts_planned", "posts_not_sent"};

static face_day_kit *posts_kit(const char *block, uint8_t role) {
    face_day_kit *kit = face_day_kit_begin(block);
    if (!face_posts_stage_begin(role)) return NULL;
    kit->has_posts = true;
    kit->ask.now_utc = POSTING_VIEW_WAIT_KIT_NOW;
    kit->asking.now_s = POSTING_VIEW_WAIT_KIT_NOW;
    kit->person = (may_person){.person = POSTS_STAGE_OWNER, .flags = MAY_IS_ACTIVE | MAY_IS_OWNER};
    return kit;
}

static bool posts_three_lists(uint8_t role) {
    face_day_kit *kit = posts_kit(posts_blocks[2], role);
    if (kit == NULL) return false;
    face_day_kit_block(kit, posts_blocks[0]);
    face_day_kit_block(kit, posts_blocks[1]);
    return face_day_kit_run(kit) && face_day_kit_sound(kit);
}

static bool posts_shown_one(uint8_t role, const char *thing) {
    face_day_kit *kit = posts_kit("post", role);
    if (kit == NULL) return false;
    kit->thing = thing == NULL ? face_posts_stage_hex(0) : thing;
    return face_day_kit_run(kit) && face_day_kit_sound(kit);
}

static void t_every_block_of_the_table_binds(ctest_t *test) {
    core_str_t name = {0};
    core_str_t text = {0};
    uint32_t count = 0;
    for (; clubd_screens_standard_at(SCREENBOOK_BLOCK, count, &name, &text); count++) {
        static char block[SCREENFILE_NAME_BYTES + 1];
        memset(block, 0, sizeof block);
        CHECK(test, name.len <= SCREENFILE_NAME_BYTES);
        memcpy(block, name.ptr, name.len <= SCREENFILE_NAME_BYTES ? name.len : 0);
        CHECK(test, face_day_kit_bound(face_day_kit_begin(block)));
    }
    CHECK(test, count >= 31);
}

static uint32_t posts_say_of(const char *const *words, uint32_t count) {
    uint32_t said = 0;
    for (uint32_t index = 0; index < count; index++) said += face_day_kit_says(words[index]) ? 1 : 0;
    return said;
}

static uint32_t posts_numbers_said(void) {
    uint32_t said = 0;
    for (uint32_t place = 0; place < 4; place++) said += face_day_kit_says(face_posts_stage_hex(place)) ? 1 : 0;
    return said;
}

static void t_the_lists_hold_their_posts(ctest_t *test) {
    static const char *const never[] = {posts_role_words, "could not be read", "No post waits.", "No post is planned."};
    CHECK(test, posts_three_lists(POSTING_ROLE_READER));
    CHECK(test, !face_day_kit_says("approve it") && !face_day_kit_says("Nothing now") && !face_day_kit_says("Waits for a yes"));
    CHECK_EQ_U64(test, posts_numbers_said(), 4);
    CHECK_EQ_U64(test, posts_say_of(never, 4), 0);
}

static bool posts_not_sent_list_ready(void) {
    face_day_kit *kit = posts_kit(posts_blocks[2], POSTING_ROLE_EDITOR);
    return kit != NULL && face_day_kit_run(kit) && face_day_kit_sound(kit);
}

static void t_a_post_that_was_not_sent_says_why_and_what_to_do(ctest_t *test) {
    static const char *const says[] = {"\"state\":\"not_sent\"", "A person reported that it was not posted", "\"step\":\"send_again\""};
    static const char *const again[] = {"A person reported that it was not posted", "Not sent: "};
    CHECK(test, posts_not_sent_list_ready());
    CHECK(test, face_day_kit_says(says[1]) && face_day_kit_says("Not sent"));
    CHECK(test, face_day_kit_says(face_posts_stage_hex(3)) && !face_day_kit_says(face_posts_stage_hex(4)));
    CHECK(test, posts_shown_one(POSTING_ROLE_EDITOR, face_posts_stage_hex(3)));
    CHECK_EQ_U64(test, posts_say_of(says, 3), 3);
    CHECK(test, face_day_kit_says("Not sent") && face_day_kit_says("Next step, through Claude"));
    CHECK_EQ_U64(test, posts_say_of(again, 2), 1);
}

static void t_an_owner_without_the_role_is_told_how(ctest_t *test) {
    static const char *const never[] = {"No post waits.", "No post is planned.", "No post is left unsent.", "This post is not here."};
    CHECK(test, posts_three_lists(POSTING_ROLE_NONE));
    CHECK_EQ_U64(test, face_day_kit_count(posts_role_words), 1);
    CHECK(test, face_day_kit_says("Give me the role of a reader in posting."));
    CHECK(test, face_day_kit_says("This list opens with the same role."));
    CHECK_EQ_U64(test, posts_say_of(never, 4), 0);
    CHECK_EQ_U64(test, posts_numbers_said(), 0);
    CHECK(test, posts_shown_one(POSTING_ROLE_NONE, NULL) && face_day_kit_says(posts_role_words));
    CHECK_EQ_U64(test, posts_say_of(never, 4), 0);
}

static void t_empty_lists_say_so(ctest_t *test) {
    face_day_kit *kit = posts_kit(posts_blocks[0], POSTING_ROLE_READER);
    CHECK(test, kit != NULL);
    if (kit == NULL) return;
    face_day_kit_block(kit, posts_blocks[1]);
    memset(posting_view_bench_posts(), 0, sizeof(posts_state));
    memset(posting_view_bench_pubs(), 0, sizeof(publications_book));
    CHECK(test, face_day_kit_run(kit));
    CHECK(test, face_day_kit_says("No post waits.") && face_day_kit_says("Nothing now: Planned."));
    face_day_kit_block(kit, posts_blocks[2]);
    CHECK(test, face_day_kit_run(kit) && face_day_kit_says("Nothing now: Planned, Not sent."));
}

static void t_one_post_and_an_unknown_one(ctest_t *test) {
    CHECK(test, posts_shown_one(POSTING_ROLE_READER, NULL));
    CHECK(test, face_day_kit_says("Post body") && !face_day_kit_says("This page only shows.") && !face_day_kit_says("This post is not here."));
    CHECK(test, posts_shown_one(POSTING_ROLE_READER, "ffffffffffffffffffffffffffffffff") && face_day_kit_says("This post is not here."));
    CHECK(test, posts_shown_one(POSTING_ROLE_READER, "no") && face_day_kit_says("This post is not here."));
}

static void t_nobody_else_reads_a_post(ctest_t *test) {
    static const char *const blocks[] = {"posts_waiting", "posts_planned", "posts_not_sent", "post"};
    for (uint32_t index = 0; index < sizeof blocks / sizeof blocks[0]; index++) {
        face_day_kit *kit = posts_kit(blocks[index], POSTING_ROLE_EDITOR);
        CHECK(test, kit != NULL);
        if (kit == NULL) return;
        kit->person.flags = MAY_IS_ACTIVE;
        kit->thing = face_posts_stage_hex(0);
        CHECK(test, face_day_kit_run(kit));
        CHECK(test, !face_day_kit_says(posts_role_words) && !face_day_kit_says("Post body"));
    }
}

static bool posts_told(const char *block, uint8_t flags, bool has_posts, char told[PAGEBLOCKS_LINES_BYTES]) {
    face_day_kit *kit = posts_kit(block, POSTING_ROLE_NONE);
    if (kit == NULL) return false;
    kit->person.flags = flags;
    kit->thing = face_posts_stage_hex(0);
    if (!has_posts) {
        memset(posting_view_bench_posts(), 0, sizeof(posts_state));
        memset(posting_view_bench_pubs(), 0, sizeof(publications_book));
        memset(posting_view_bench_content(), 0, sizeof(posting_content_state));
    }
    if (!face_day_kit_run(kit)) return false;
    return (size_t)snprintf(told, PAGEBLOCKS_LINES_BYTES, "%s", face_day_kit_lines()) < PAGEBLOCKS_LINES_BYTES;
}

static void t_who_has_no_role_cannot_tell_that_posts_are_there(ctest_t *test) {
    static const char *const blocks[] = {"posts_waiting", "posts_planned", "posts_not_sent", "post", "post_approval"};
    static const uint8_t people[] = {MAY_IS_ACTIVE | MAY_IS_OWNER, MAY_IS_ACTIVE};
    static char with[PAGEBLOCKS_LINES_BYTES];
    static char without[PAGEBLOCKS_LINES_BYTES];
    for (size_t index = 0; index < 2 * sizeof blocks / sizeof blocks[0]; index++) {
        const char *block = blocks[index / 2];
        CHECK(test, posts_told(block, people[index % 2], true, with));
        CHECK(test, posts_told(block, people[index % 2], false, without));
        CHECK(test, with[0] != '\0' && strcmp(with, without) == 0);
    }
}

static uint32_t posts_str_pos(const char *haystack, const char *needle) {
    const char *found = strstr(haystack, needle);
    if (found == NULL) return UINT32_MAX;
    return (uint32_t)(found - haystack);
}

static uint32_t posts_doc_hits(const char *doc, const char *needle) {
    uint32_t count = 0;
    size_t length = strlen(needle);
    for (const char *place = strstr(doc, needle); place != NULL; place = strstr(place + length, needle)) count++;
    return count;
}

static void t_no_words_stand_twice(ctest_t *test) {
    static const char *const lists[] = {"\"path\":\"looks\"", "\"path\":\"pictures\"", "\"path\":\"prices\"", "\"path\":\"firsts\"",
                                        "\"path\":\"notes\"", "\"path\":\"finds\"", "\"path\":\"unread\"", "### Text"};
    const char *doc = face_day_kit_read("post", SCREENFILE_WIDE)->drawn.document;
    for (size_t index = 0; index < sizeof lists / sizeof lists[0]; index++) {
        CHECK_EQ_U64(test, posts_doc_hits(doc, lists[index]), 1u);
    }
    CHECK_EQ_U64(test, posts_doc_hits(doc, "\"path\":\"places\""), 2u);
    CHECK_EQ_U64(test, posts_doc_hits(doc, "\"component\":\"Card\""), 3u);
    CHECK(test, strstr(doc, "### Pictures") == NULL);
}

static void t_a_post_with_nothing_but_text_has_no_empty_card(ctest_t *test) {
    const char *lines = NULL;
    CHECK(test, posts_shown_one(POSTING_ROLE_READER, NULL));
    lines = face_day_kit_lines();
    CHECK_EQ_U64(test, posts_doc_hits(lines, "\"id\":\"b1__a\",\"component\":\"Card\""), 1u);
    CHECK_EQ_U64(test, posts_doc_hits(lines, "\"id\":\"b1__b\",\"component\":\"Card\""), 1u);
    CHECK_EQ_U64(test, posts_doc_hits(lines, "\"component\":\"Card\""), 5u);
    CHECK(test, strstr(lines, "\"id\":\"b1__a\",\"component\":\"Card\",\"child\":\"b1__c\"") != NULL);
    CHECK(test, strstr(lines, "\"id\":\"b1__b\",\"component\":\"Card\",\"child\":\"b1__z\"") != NULL);
    CHECK(test, strstr(lines, "\"id\":\"b1__c\",\"component\":\"Column\",\"children\":[\"b1__g\",\"b1__s\",\"b1__x\",\"b1__w\",\"b1__u\",\"b1__f\"]") != NULL);
    CHECK(test, strstr(lines, "\"id\":\"b1__z\",\"component\":\"Column\",\"children\":[\"b1__j\",\"b1__k\"]") != NULL);
}

static void t_a_warning_stands_above_the_text(ctest_t *test) {
    const char *lines = NULL;
    uint32_t warn_pos = 0;
    uint32_t head_pos = 0;
    uint32_t text_pos = 0;
    CHECK(test, posts_shown_one(POSTING_ROLE_READER, face_posts_stage_hex(0)));
    lines = face_day_kit_lines();
    warn_pos = posts_str_pos(lines, "\"path\":\"looks\"");
    head_pos = posts_str_pos(lines, "### Text");
    text_pos = posts_str_pos(lines, "\"id\":\"b1__k\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"text\"}");
    CHECK(test, warn_pos != UINT32_MAX && head_pos != UINT32_MAX && text_pos != UINT32_MAX);
    CHECK(test, warn_pos < head_pos && head_pos < text_pos);
    CHECK(test, strstr(lines, "\"id\":\"b1__ti\",\"component\":\"Icon\",\"name\":\"warning\",\"juiTone\":\"error\"") != NULL);
    CHECK(test, strstr(lines, "\"id\":\"b1__tw\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"error\",\"weight\":1") != NULL);
}

static void posts_make_long_text(char out[4097]) {
    static const char head[] = "# Heading\n\n*bold* _em_ `code`\nhttps://club.example/free/\n";
    const size_t head_len = strlen(head);
    memcpy(out, head, head_len);
    memset(out + head_len, 'a', 300u);
    out[head_len + 300u] = '\n';
    memset(out + head_len + 301u, 'b', 4096u - head_len - 301u);
    out[4096] = '\0';
}

static void posts_check_width(ctest_t *test, uint32_t wide, const char *body, const char *word) {
    face_day_kit *kit = posts_kit("post", POSTING_ROLE_READER);
    CHECK(test, kit != NULL);
    if (kit == NULL) return;
    kit->ask.wide = wide;
    kit->thing = face_posts_stage_hex(0);
    posting_view_bench_posts()->entries[0].text_bytes = 4096u;
    memcpy(posting_view_bench_posts()->texts[0], body, 4096u);
    CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
    CHECK(test, face_day_kit_says("# Heading\\u000a\\u000a*bold* _em_ `code`\\u000ahttps://club.example/free/\\u000a"));
    CHECK(test, face_day_kit_says(word));
}

static void t_the_text_keeps_every_line(ctest_t *test) {
    static char body[4097];
    static char word[301];
    const char *doc = face_day_kit_read("post", SCREENFILE_WIDE)->drawn.document;
    posts_make_long_text(body);
    memset(word, 'a', 300u);
    word[300] = '\0';
    CHECK(test, strstr(doc, "\"id\":\"k\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"text\"}") != NULL);
    posts_check_width(test, 390u, body, word);
    posts_check_width(test, 195u, body, word);
}

static void t_the_state_is_read_before_the_text(ctest_t *test) {
    const char *lines = NULL;
    uint32_t card_state = 0;
    uint32_t card_text = 0;
    uint32_t state = 0;
    uint32_t text_head = 0;
    CHECK(test, posts_shown_one(POSTING_ROLE_READER, face_posts_stage_hex(0)));
    lines = face_day_kit_lines();
    card_state = posts_str_pos(lines, "\"id\":\"b1__a\",\"component\":\"Card\"");
    card_text = posts_str_pos(lines, "\"id\":\"b1__b\",\"component\":\"Card\"");
    state = posts_str_pos(lines, "\"id\":\"b1__gw\",\"component\":\"Text\"");
    text_head = posts_str_pos(lines, "### Text");
    CHECK(test, card_state < card_text && state < text_head);
    CHECK(test, strstr(lines, "\"id\":\"b1__q\",\"component\":\"Column\",\"children\":[\"b1__a\",\"b1__b\"") != NULL);
}

CTEST_SUITE("face_posts_blocks", {"every_block_of_the_table_binds", t_every_block_of_the_table_binds},
            {"the_lists_hold_their_posts", t_the_lists_hold_their_posts},
            {"a_post_that_was_not_sent_says_why_and_what_to_do", t_a_post_that_was_not_sent_says_why_and_what_to_do},
            {"an_owner_without_the_role_is_told_how", t_an_owner_without_the_role_is_told_how},
            {"empty_lists_say_so", t_empty_lists_say_so}, {"one_post_and_an_unknown_one", t_one_post_and_an_unknown_one},
            {"nobody_else_reads_a_post", t_nobody_else_reads_a_post},
            {"who_has_no_role_cannot_tell_that_posts_are_there", t_who_has_no_role_cannot_tell_that_posts_are_there},
            {"no_words_stand_twice", t_no_words_stand_twice},
            {"a_post_with_nothing_but_text_has_no_empty_card", t_a_post_with_nothing_but_text_has_no_empty_card},
            {"a_warning_stands_above_the_text", t_a_warning_stands_above_the_text},
            {"the_text_keeps_every_line", t_the_text_keeps_every_line},
            {"the_state_is_read_before_the_text", t_the_state_is_read_before_the_text})
