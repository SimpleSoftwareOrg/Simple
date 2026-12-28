#include <string.h>

#include "apps/club/face/reach/face_blocks_at.h"
#include "apps/club/face/tests/face_day_kit.h"
#include "apps/club/face/tests/face_posts_stage.h"
#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_columns/posting_columns.h"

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
    for (uint32_t index = 0; index < FACE_BLOCKS_ALL; index++) {
        const screenblock_drawn *drawn = face_block_at(index);
        CHECK(test, drawn != NULL && face_day_kit_drawn(drawn->name) == drawn);
        CHECK(test, face_day_kit_bound(face_day_kit_begin(drawn->name)));
    }
    CHECK(test, face_block_at(FACE_BLOCKS_ALL) == NULL && face_block_at(UINT32_MAX) == NULL);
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
    static const char *const says[] = {"Not sent", "A person reported that it was not posted", "after all."};
    static const char *const again[] = {"A person reported that it was not posted", "Not sent: "};
    CHECK(test, posts_not_sent_list_ready());
    CHECK(test, face_day_kit_says(says[0]) && face_day_kit_says("Not sent"));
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
    CHECK(test, face_day_kit_says("Post body") && face_day_kit_says("This page only shows.") && !face_day_kit_says("This post is not here."));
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

static void t_every_part_of_today_is_still_there(ctest_t *test) {
    static const char *const needed[] = {"\"path\":\"/post/none\"", "\"path\":\"state_bad\"", "\"path\":\"state_asks\"",
                                         "\"path\":\"state_calm\"", "\"path\":\"where\"", "\"path\":\"times\"",
                                         "\"path\":\"warnings\"", "### Text", "\"@path\":\"text\"", "\"path\":\"pictures\"",
                                         "\"path\":\"facts\"", "\"path\":\"places\"", "\"@call\":\"formatString\"",
                                         "${channel} ${state_words}", "\"@path\":\"since\"", "\"path\":\"notes\"",
                                         "\"path\":\"unread\"", "\"path\":\"about\"", "\"@path\":\"way\"",
                                         "\"path\":\"hints\"", "This page only shows."};
    const char *doc = face_day_kit_drawn("post")->document;
    for (size_t index = 0; index < sizeof needed / sizeof needed[0]; index++) {
        const bool present = strstr(doc, needed[index]) != NULL ||
                             (strstr(needed[index], "where") != NULL && strstr(doc, "\"@path\":\"where\"") != NULL);
        CHECK(test, present);
    }
    CHECK(test, strstr(doc, "The text of the post") == NULL);
    CHECK(test, posts_shown_one(POSTING_ROLE_READER, NULL) && face_day_kit_says("### Text"));
}

static void t_no_words_stand_twice(ctest_t *test) {
    static const char *const lists[] = {"\"path\":\"state_bad\"", "\"path\":\"state_asks\"", "\"path\":\"state_calm\"",
                                        "\"path\":\"times\"", "\"path\":\"warnings\"", "\"path\":\"pictures\"",
                                        "\"path\":\"facts\"", "\"path\":\"places\"", "\"path\":\"notes\"",
                                        "\"path\":\"unread\"", "\"path\":\"about\"", "\"path\":\"hints\"",
                                        "### Text", "This page only shows."};
    const char *doc = face_day_kit_drawn("post")->document;
    for (size_t index = 0; index < sizeof lists / sizeof lists[0]; index++) {
        CHECK_EQ_U64(test, posts_doc_hits(doc, lists[index]), 1u);
    }
    CHECK_EQ_U64(test, posts_doc_hits(doc, "\"@path\":\"way\""), 1u);
    CHECK_EQ_U64(test, posts_doc_hits(doc, "\"@path\":\"where\""), 1u);
    CHECK_EQ_U64(test, posts_doc_hits(doc, "\"component\":\"Card\""), 2u);
    CHECK(test, strstr(doc, "### Pictures") == NULL);
}

static void t_a_post_with_nothing_but_text_has_no_empty_card(ctest_t *test) {
    const char *lines = NULL;
    CHECK(test, posts_shown_one(POSTING_ROLE_READER, NULL));
    lines = face_day_kit_lines();
    CHECK_EQ_U64(test, posts_doc_hits(lines, "\"id\":\"b1__a\",\"component\":\"Card\""), 1u);
    CHECK_EQ_U64(test, posts_doc_hits(lines, "\"id\":\"b1__b\",\"component\":\"Card\""), 1u);
    CHECK_EQ_U64(test, posts_doc_hits(lines, "\"component\":\"Card\""), 4u);
    CHECK(test, strstr(lines, "\"id\":\"b1__a\",\"component\":\"Card\",\"child\":\"b1__c\"") != NULL);
    CHECK(test, strstr(lines, "\"id\":\"b1__b\",\"component\":\"Card\",\"child\":\"b1__z\"") != NULL);
    CHECK(test, strstr(lines, "\"id\":\"b1__c\",\"component\":\"Column\",\"children\":[\"b1__e\",\"b1__g\",\"b1__i\",\"b1__s\",\"b1__x\",\"b1__w\"]") != NULL);
    CHECK(test, strstr(lines, "\"id\":\"b1__z\",\"component\":\"Column\",\"children\":[\"b1__j\",\"b1__k\"]") != NULL);
}

typedef struct posts_tone_entry {
    uint8_t state;
    uint8_t tone;
    const char *word;
} posts_tone_entry;

static void posts_check_tone_half(ctest_t *test, const posts_tone_entry *table, size_t start, size_t end) {
    for (size_t index = start; index < end; index++) {
        CHECK_EQ_STR(test, posting_columns_state_word(table[index].state), table[index].word);
        CHECK(test, table[index].tone <= 2u);
    }
}

static void posts_check_doc_tones(ctest_t *test, const char *doc) {
    CHECK(test, strstr(doc, "\"component\":\"Card\",\"juiTone\"") == NULL);
    CHECK(test, strstr(doc, "\"id\":\"a2\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"error\"") != NULL);
    CHECK(test, strstr(doc, "\"id\":\"a5\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"warning\"") != NULL);
    CHECK(test, strstr(doc, "\"id\":\"a6\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"quiet\"") != NULL);
}

static void posts_check_state_group(ctest_t *test, uint32_t slot, const char *needle) {
    face_day_kit *kit = posts_kit("post", POSTING_ROLE_READER);
    CHECK(test, kit != NULL);
    if (kit == NULL) return;
    kit->thing = face_posts_stage_hex(slot);
    CHECK(test, face_day_kit_run(kit) && face_day_kit_sound(kit));
    CHECK(test, face_day_kit_says(needle));
}

static void t_the_frame_is_yellow_only_while_somebody_is_needed(ctest_t *test) {
    static const posts_tone_entry table[POSTING_COLUMNS_STATE_COUNT] = {
        {POSTING_COLUMNS_STATE_NEEDS_YES, 1u, "needs_a_yes"}, {POSTING_COLUMNS_STATE_TEXT_OLD, 0u, "text_is_old"},
        {POSTING_COLUMNS_STATE_WAITS_OTHERS, 0u, "waits_for_the_others"}, {POSTING_COLUMNS_STATE_PLANNED, 0u, "planned"},
        {POSTING_COLUMNS_STATE_SENDING, 0u, "being_sent"}, {POSTING_COLUMNS_STATE_POSTED, 0u, "posted"},
        {POSTING_COLUMNS_STATE_NOT_SURE, 2u, "not_sure"}, {POSTING_COLUMNS_STATE_NOT_SENT, 2u, "not_sent"},
        {POSTING_COLUMNS_STATE_STOPPED, 2u, "stopped"}, {POSTING_COLUMNS_STATE_TOO_LATE, 2u, "too_late"},
        {POSTING_COLUMNS_STATE_TAKEN_BACK, 0u, "taken_back"}, {POSTING_COLUMNS_STATE_BY_HAND, 1u, "by_hand"},
        {POSTING_COLUMNS_STATE_NO_ADDRESS, 1u, "no_address"}, {POSTING_COLUMNS_STATE_NEEDS_NEW_YES, 1u, "needs_a_new_yes"},
        {POSTING_COLUMNS_STATE_NO_TIME_YET, 0u, "no_time_yet"}, {POSTING_COLUMNS_STATE_HAS_BEGUN, 0u, "has_begun"},
        {POSTING_COLUMNS_STATE_OUT_OF_DATE, 0u, "out_of_date"}, {POSTING_COLUMNS_STATE_NO_TEXT, 1u, "no_text"},
        {POSTING_COLUMNS_STATE_WAITS, 0u, "waits"}, {POSTING_COLUMNS_STATE_SWITCHED_OFF, 0u, "switched_off"},
        {POSTING_COLUMNS_STATE_QUIET_DAY, 0u, "quiet_day"}, {POSTING_COLUMNS_STATE_GONE, 0u, "gone"},
        {POSTING_COLUMNS_STATE_NEEDS_HELP, 2u, "needs_help"}, {POSTING_COLUMNS_STATE_STILL_ONLINE, 2u, "still_online"},
        {POSTING_COLUMNS_STATE_TOO_LONG, 1u, "too_long"}, {POSTING_COLUMNS_STATE_NO_KEY, 1u, "no_key"}};
    posts_check_tone_half(test, table, 0u, POSTING_COLUMNS_STATE_COUNT);
    posts_check_doc_tones(test, face_day_kit_drawn("post")->document);
    posts_check_state_group(test, 0u, "\"state_asks\":[{\"id\":\"");
    posts_check_state_group(test, 2u, "\"state_calm\":[{\"id\":\"");
    posts_check_state_group(test, 3u, "\"state_bad\":[{\"id\":\"");
}

static void t_a_warning_stands_above_the_text(ctest_t *test) {
    const char *lines = NULL;
    uint32_t warn_pos = 0;
    uint32_t head_pos = 0;
    uint32_t text_pos = 0;
    CHECK(test, posts_shown_one(POSTING_ROLE_READER, face_posts_stage_hex(0)));
    lines = face_day_kit_lines();
    warn_pos = posts_str_pos(lines, "\"path\":\"warnings\"");
    head_pos = posts_str_pos(lines, "### Text");
    text_pos = posts_str_pos(lines, "\"id\":\"b1__k\",\"component\":\"Text\",\"juiVerbatim\":true,\"text\":{\"@path\":\"text\"}");
    CHECK(test, warn_pos != UINT32_MAX && head_pos != UINT32_MAX && text_pos != UINT32_MAX);
    CHECK(test, warn_pos < head_pos && head_pos < text_pos);
    CHECK(test, strstr(lines, "\"id\":\"b1__a9\",\"component\":\"Icon\",\"name\":\"warning\",\"juiTone\":\"error\"") != NULL);
    CHECK(test, strstr(lines, "\"id\":\"b1__b0\",\"component\":\"Text\",\"juiVerbatim\":true,\"juiTone\":\"error\",\"weight\":1") != NULL);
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
    const char *doc = face_day_kit_drawn("post")->document;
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
    uint32_t state_bad = 0;
    uint32_t state_asks = 0;
    uint32_t state_calm = 0;
    uint32_t text_head = 0;
    CHECK(test, posts_shown_one(POSTING_ROLE_READER, face_posts_stage_hex(0)));
    lines = face_day_kit_lines();
    card_state = posts_str_pos(lines, "\"id\":\"b1__a\",\"component\":\"Card\"");
    card_text = posts_str_pos(lines, "\"id\":\"b1__b\",\"component\":\"Card\"");
    state_bad = posts_str_pos(lines, "\"path\":\"state_bad\"");
    state_asks = posts_str_pos(lines, "\"path\":\"state_asks\"");
    state_calm = posts_str_pos(lines, "\"path\":\"state_calm\"");
    text_head = posts_str_pos(lines, "### Text");
    CHECK(test, card_state < card_text && state_bad < text_head && state_asks < text_head && state_calm < text_head);
    CHECK(test, strstr(lines, "\"id\":\"b1__q\",\"component\":\"Column\",\"children\":[\"b1__a\",\"b1__b\"") != NULL);
}

CTEST_SUITE("face_posts_blocks", {"every_block_of_the_table_binds", t_every_block_of_the_table_binds},
            {"the_lists_hold_their_posts", t_the_lists_hold_their_posts},
            {"a_post_that_was_not_sent_says_why_and_what_to_do", t_a_post_that_was_not_sent_says_why_and_what_to_do},
            {"an_owner_without_the_role_is_told_how", t_an_owner_without_the_role_is_told_how},
            {"empty_lists_say_so", t_empty_lists_say_so}, {"one_post_and_an_unknown_one", t_one_post_and_an_unknown_one},
            {"nobody_else_reads_a_post", t_nobody_else_reads_a_post},
            {"every_part_of_today_is_still_there", t_every_part_of_today_is_still_there},
            {"no_words_stand_twice", t_no_words_stand_twice},
            {"a_post_with_nothing_but_text_has_no_empty_card", t_a_post_with_nothing_but_text_has_no_empty_card},
            {"the_frame_is_yellow_only_while_somebody_is_needed", t_the_frame_is_yellow_only_while_somebody_is_needed},
            {"a_warning_stands_above_the_text", t_a_warning_stands_above_the_text},
            {"the_text_keeps_every_line", t_the_text_keeps_every_line},
            {"the_state_is_read_before_the_text", t_the_state_is_read_before_the_text})
