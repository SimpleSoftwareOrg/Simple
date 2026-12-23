#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/editorial/posting_ask/tests/posting_ask_bench.h"

static posting_ask_bench ask_pics_bench;
static char ask_pics_args[512];
static char ask_pics_words[4097];
static const char *const ASK_PICS_ID = "10000000000000000000000000000001";

static const calendar_image_row ASK_PICS_ROW = {.var_len = 6u, .url_len = 37u, .variant = "poster",
                                                .url = "https://media.example.test/poster.jpg"};

static void ask_pics_give_address(ctest_t *test) {
    static const char base[] = "https://media.example.test/";
    posting_content_state *content = posting_ask_bench_content();
    posts_event_images *known = &posting_ask_bench_posts()->events[0];
    known->used = 1u;
    known->count = 1u;
    memcpy(known->event_id, posting_ask_bench_posts()->entries[0].event_id, EDITORIAL_ID_BYTES);
    memcpy(&known->images[0], &ASK_PICS_ROW, sizeof known->images[0]);
    CHECK_EQ_U64(test, content->events[0].used, 1);
    content->events[0].has_images = 1u;
    content->events[0].images_count = 1u;
    memcpy(&content->events[0].images[0], &ASK_PICS_ROW, sizeof ASK_PICS_ROW);
    content->has_image_base = 1u;
    content->image_base_bytes = sizeof base - 1u;
    memcpy(content->image_base, base, sizeof base - 1u);
}

static void ask_pics_set_pictures(ctest_t *test, uint8_t pictures) {
    posts_entry *entry = &posting_ask_bench_posts()->entries[0];
    uint8_t hash[EDITORIAL_HASH_BYTES] = {0};
    entry->image_count = pictures;
    if (pictures > 0u) memcpy(entry->images, "poster", 6u);
    CHECK(test, posts_post_content_hash(posting_ask_bench_posts(), entry->post_id, hash));
    memcpy(entry->content_hash, hash, sizeof hash);
}

static void ask_pics_setup(ctest_t *test, uint8_t least, uint8_t pictures) {
    posting_ask_bench_post_spec spec = {.num = 1u, .channel = 1u, .start_utc = POSTING_ASK_BENCH_START_UTC + 216000,
                                        .text = "Picture body"};
    CHECK(test, posting_ask_bench_open(&ask_pics_bench));
    CHECK_EQ_I64(test, posting_ask_bench_set_editor(&ask_pics_bench, 5, 2), EVTEST_OK);
    CHECK_EQ_I64(test, posting_ask_bench_set_approver(&ask_pics_bench, 5, 1), EVTEST_OK);
    CHECK(test, posting_ask_bench_seed_post(&spec, NULL));
    if (pictures > 0u) ask_pics_give_address(test);
    ask_pics_set_pictures(test, pictures);
    posting_ask_bench_content()->channels[0].desc.image_min = least;
    posting_ask_bench_content()->channels[0].has_desc = 1u;
}

static editorial_posting_answered ask_pics_call(ctest_t *test, uint16_t tool) {
    posting_ask_bench_call call = {.tool = tool, .caller = CALL_CALLER_PERSON, .person = 5u, .args = ask_pics_args};
    editorial_posting_answered answer = {0};
    CHECK_EQ_I64(test, posting_ask_bench_ask(&ask_pics_bench, &call), EVTEST_OK);
    CHECK(test, posting_ask_bench_answer(&ask_pics_bench, &answer));
    CHECK(test, posting_ask_bench_words(&ask_pics_bench, ask_pics_words, sizeof ask_pics_words));
    return answer;
}

static editorial_posting_answered ask_pics_approve(ctest_t *test) {
    uint8_t raw[EDITORIAL_HASH_BYTES] = {0};
    char hash[65];
    CHECK(test, posting_ask_bench_approval_hash(0u, raw));
    posting_ask_bench_hex(raw, 32, hash);
    (void)snprintf(ask_pics_args, sizeof ask_pics_args, "{\"post_id\":\"%s\",\"content_hash\":\"%s\"}", ASK_PICS_ID, hash);
    return ask_pics_call(test, POSTING_TOOL_APPROVE);
}

static editorial_posting_answered ask_pics_approve_period(ctest_t *test) {
    uint8_t raw[EDITORIAL_HASH_BYTES] = {0};
    char hash[65];
    CHECK(test, posting_ask_bench_approval_hash(0u, raw));
    posting_ask_bench_hex(raw, 32, hash);
    (void)snprintf(ask_pics_args, sizeof ask_pics_args,
                   "{\"from_utc\":1800000000,\"to_utc\":1801000000,\"items\":[{\"post_id\":\"%s\",\"content_hash\":\"%s\"}]}",
                   ASK_PICS_ID, hash);
    return ask_pics_call(test, POSTING_TOOL_APPROVE_PERIOD);
}

static editorial_posting_answered ask_pics_schedule(ctest_t *test) {
    CHECK(test, posting_ask_bench_mark_approved(0u));
    (void)snprintf(ask_pics_args, sizeof ask_pics_args, "{\"post_id\":\"%s\",\"due_utc\":1800000100}", ASK_PICS_ID);
    return ask_pics_call(test, POSTING_TOOL_SCHEDULE);
}

static void t_ask_pics_no_picture_is_refused(ctest_t *test) {
    editorial_posting_answered answer;
    ask_pics_setup(test, 1u, 0u);
    answer = ask_pics_approve(test);
    CHECK_EQ_U64(test, answer.reason, POSTING_REASON_TOO_FEW_PICTURES);
    CHECK_EQ_U64(test, posting_ask_bench_count(&ask_pics_bench, EDITORIAL_APPROVE_WANTED), 0);
    CHECK_EQ_STR(test, ask_pics_words,
                 "Refused: this post has 0 pictures, but channel 1 needs at least 1. To do: put the picture into the event's page in the"
                 " calendar; the draft follows by itself, then approve it.");
    (void)ask_pics_approve_period(test);
    CHECK_EQ_U64(test, posting_ask_bench_count(&ask_pics_bench, EDITORIAL_APPROVE_WANTED), 0);
    CHECK_EQ_STR(test, ask_pics_words, "10000000000000000000000000000001 0 53 0 1\n");
    answer = ask_pics_schedule(test);
    CHECK_EQ_U64(test, answer.reason, POSTING_REASON_TOO_FEW_PICTURES);
    CHECK_EQ_U64(test, posting_ask_bench_count(&ask_pics_bench, EDITORIAL_SCHEDULE_WANTED), 0);
    CHECK_EQ_STR(test, ask_pics_words,
                 "Refused: this post has 0 pictures, but channel 1 needs at least 1. Withdraw it, add pictures with edit,"
                 " then approve it again.");
}

static void t_ask_pics_one_picture_is_enough(ctest_t *test) {
    editorial_posting_answered answer;
    ask_pics_setup(test, 1u, 1u);
    answer = ask_pics_approve(test);
    CHECK_EQ_U64(test, answer.outcome, POSTING_OUTCOME_OK);
    CHECK_EQ_U64(test, posting_ask_bench_count(&ask_pics_bench, EDITORIAL_APPROVE_WANTED), 1);
    answer = ask_pics_approve_period(test);
    CHECK_EQ_U64(test, answer.outcome, POSTING_OUTCOME_OK);
    CHECK_EQ_U64(test, posting_ask_bench_count(&ask_pics_bench, EDITORIAL_APPROVE_WANTED), 1);
    answer = ask_pics_schedule(test);
    CHECK_EQ_U64(test, answer.outcome, POSTING_OUTCOME_OK);
    CHECK_EQ_U64(test, posting_ask_bench_count(&ask_pics_bench, EDITORIAL_SCHEDULE_WANTED), 1);
}

static void t_ask_pics_both_numbers_are_named(ctest_t *test) {
    ask_pics_setup(test, 3u, 1u);
    CHECK_EQ_U64(test, ask_pics_approve(test).reason, POSTING_REASON_TOO_FEW_PICTURES);
    CHECK_EQ_STR(test, ask_pics_words,
                 "Refused: this post has 1 picture, but channel 1 needs at least 3. To do: put the picture into the event's page in the"
                 " calendar; the draft follows by itself, then approve it.");
}

static void t_ask_pics_a_post_without_an_event_gets_its_picture_by_edit(ctest_t *test) {
    ask_pics_setup(test, 1u, 0u);
    memset(posting_ask_bench_posts()->entries[0].event_id, 0xEE, EDITORIAL_ID_BYTES);
    CHECK_EQ_U64(test, ask_pics_approve(test).reason, POSTING_REASON_TOO_FEW_PICTURES);
    CHECK_EQ_STR(test, ask_pics_words,
                 "Refused: this post has 0 pictures, but channel 1 needs at least 1. Add pictures with edit, then approve"
                 " it.");
}

static void t_ask_pics_channel_without_descriptor(ctest_t *test) {
    ask_pics_setup(test, 1u, 0u);
    posting_ask_bench_content()->channels[0].has_desc = 0u;
    CHECK_EQ_U64(test, ask_pics_approve(test).outcome, POSTING_OUTCOME_OK);
}

CTEST_SUITE("posting_ask_pictures",
            {"no_picture_is_refused", t_ask_pics_no_picture_is_refused},
            {"one_picture_is_enough", t_ask_pics_one_picture_is_enough},
            {"both_numbers_are_named", t_ask_pics_both_numbers_are_named},
            {"a_post_without_an_event_gets_its_picture_by_edit",
             t_ask_pics_a_post_without_an_event_gets_its_picture_by_edit},
            {"channel_without_descriptor", t_ask_pics_channel_without_descriptor})
