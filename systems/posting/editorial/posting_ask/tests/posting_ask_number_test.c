#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/editorial/posting_ask/tests/posting_ask_bench.h"

enum { ASK_NUM_DUE = POSTING_ASK_BENCH_START_UTC - 600 };

typedef struct ask_num_row {
    const char *more;
    const char *kept;
    const char *words;
} ask_num_row;

typedef struct ask_num_report {
    editorial_pub_live_report head;
    char tail[EDITORIAL_REMOTE_ID_MAX + EDITORIAL_URL_MAX];
} ask_num_report;

static const char ASK_NUM_CHAT[] = "-1009998887776";
static posting_ask_bench ask_num_bench;
static char ask_num_args[900];
static char ask_num_words[4097];
static ask_num_report ask_num_live;

static void ask_num_setup(ctest_t *test, uint8_t service, uint8_t kind, const char *home) {
    const posting_ask_bench_post_spec spec = {.num = 1u, .channel = 1u, .text = "Blue Party",
                                              .start_utc = POSTING_ASK_BENCH_START_UTC + 216000};
    posting_content_channel *channel;
    CHECK(test, posting_ask_bench_open(&ask_num_bench));
    CHECK_EQ_I64(test, posting_ask_bench_set_editor(&ask_num_bench, 5, 2), EVTEST_OK);
    CHECK_EQ_I64(test, posting_ask_bench_set_approver(&ask_num_bench, 5, 1), EVTEST_OK);
    CHECK(test, posting_ask_bench_seed_post(&spec, NULL));
    CHECK(test, posting_ask_bench_seed_place(1u, kind, home));
    CHECK(test, posting_ask_bench_mark_approved(0u));
    channel = &posting_ask_bench_content()->channels[0];
    channel->has_desc = 1u;
    channel->desc.channel = 1u;
    channel->desc.service = service;
    channel->desc.flags = EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE;
}

static void ask_num_seed(ctest_t *test, const posting_ask_bench_pub_spec *more) {
    posting_ask_bench_pub_spec pub = *more;
    pub.mode = EDITORIAL_MODE_API;
    pub.reason = pub.state == EDITORIAL_PUB_WAITS_PERSON_STATE ? EDITORIAL_WAIT_UNKNOWN : 0u;
    CHECK(test, posting_ask_bench_seed_pub(&pub));
}

static void ask_num_unclear(ctest_t *test, uint32_t revision, int64_t due_utc) {
    ask_num_seed(test, &(posting_ask_bench_pub_spec){.due_utc = due_utc, .num = 1u, .post = 1u, .revision = revision,
                                                      .channel = 1u, .state = EDITORIAL_PUB_WAITS_PERSON_STATE});
}

static void ask_num_check(ctest_t *test, const ask_num_row *row) {
    posting_ask_bench_call call = {.tool = POSTING_TOOL_RESOLVE, .caller = CALL_CALLER_PERSON, .person = 5u, .args = ask_num_args};
    editorial_posting_answered answer = {0};
    (void)snprintf(ask_num_args, sizeof ask_num_args,
                   "{\"pub_id\":\"30000000000000000000000000000001\",\"outcome\":\"online\"%s}", row->more);
    CHECK_EQ_I64(test, posting_ask_bench_ask(&ask_num_bench, &call), EVTEST_OK);
    CHECK(test, posting_ask_bench_answer(&ask_num_bench, &answer));
    CHECK(test, posting_ask_bench_words(&ask_num_bench, ask_num_words, sizeof ask_num_words));
    CHECK(test, strstr(ask_num_words, row->words) != NULL);
    if (row->kept == NULL) {
        CHECK_EQ_U64(test, answer.outcome, POSTING_OUTCOME_REFUSED);
        CHECK_EQ_U64(test, posting_ask_bench_count(&ask_num_bench, EDITORIAL_PUB_LIVE_REPORT), 0);
        return;
    }
    CHECK_EQ_U64(test, answer.outcome, POSTING_OUTCOME_OK);
    CHECK(test, posting_ask_bench_copy(&ask_num_bench, EDITORIAL_PUB_LIVE_REPORT, &ask_num_live, sizeof ask_num_live));
    CHECK_EQ_U64(test, ask_num_live.head.remote_id_bytes, strlen(row->kept));
    CHECK(test, memcmp(ask_num_live.tail, row->kept, strlen(row->kept)) == 0);
}

static void ask_num_all(ctest_t *test, const ask_num_row *rows, size_t count) {
    for (size_t index = 0; index < count; index++) ask_num_check(test, &rows[index]);
}

static void t_ask_num_a_link_to_another_chat_is_refused(ctest_t *test) {
    static const ask_num_row ROWS[] = {
        {",\"url\":\"https://t.me/c/9998887776/42\"", "-1009998887776:42", "It is noted as message 42. Simple did not look"},
        {",\"message\":\"42\"", "-1009998887776:42", "Simple does not change or delete it, because its number was typed by hand."},
        {",\"url\":\"https://t.me/c/9998887777/42\"", NULL, "not a message in the place this post was sent to. How to check: open channel 1"},
        {",\"message\":\"42\",\"url\":\"https://t.me/c/9998887777/42\"", NULL, "not a message in the place"},
        {",\"message\":\"42\",\"url\":\"https://example.test/42\"", NULL, "not a message in the place"},
        {",\"url\":\"https://t.me/example/42\"", NULL, "Give the number of the message as message too."},
        {",\"message\":\"42\",\"url\":\"https://t.me/example/42\"", "-1009998887776:42", "message 42"}};
    ask_num_setup(test, CHANNELS_SERVICE_BOT, EDITORIAL_ROUTE_ID_CHAT, ASK_NUM_CHAT);
    ask_num_unclear(test, 1u, ASK_NUM_DUE);
    ask_num_all(test, ROWS, sizeof ROWS / sizeof ROWS[0]);
}

static void t_ask_num_a_taken_number_counts_with_its_chat(ctest_t *test) {
    static const ask_num_row ROWS[] = {
        {",\"message\":\"41\"", NULL, "belongs to another post on this channel"},
        {",\"message\":\"43\"", NULL, "belongs to another post on this channel"},
        {",\"message\":\"44\"", NULL, "belongs to another post on this channel"},
        {",\"message\":\"45\"", "-1009998887776:45", "message 45"},
        {",\"message\":\"46\"", "-1009998887776:46", "message 46"}};
    static const char *const OTHERS[] = {"-1009998887776:41", "43", "-1009998887776:44", "-1009998887777:45", "46"};
    ask_num_setup(test, CHANNELS_SERVICE_BOT, EDITORIAL_ROUTE_ID_CHAT, ASK_NUM_CHAT);
    ask_num_unclear(test, 1u, ASK_NUM_DUE);
    for (uint8_t index = 0; index < 5u; index++) {
        ask_num_seed(test, &(posting_ask_bench_pub_spec){.due_utc = 1, .num = index + 2u, .post = index + 2u, .revision = 1u,
                                                         .channel = index == 2u || index == 4u ? 2u : 1u,
                                                         .state = EDITORIAL_PUB_LIVE_STATE, .remote_id = OTHERS[index]});
    }
    ask_num_all(test, ROWS, sizeof ROWS / sizeof ROWS[0]);
}

static void t_ask_num_another_destination_keeps_no_number(ctest_t *test) {
    static const ask_num_row ROWS[] = {
        {",\"message\":\"42\"", "", "This channel has another destination since then, so Simple cannot change or delete the message."},
        {",\"message\":\"4a\"", NULL, "digits only"}};
    ask_num_setup(test, CHANNELS_SERVICE_BOT, EDITORIAL_ROUTE_ID_CHAT, ASK_NUM_CHAT);
    ask_num_unclear(test, 1u, ASK_NUM_DUE);
    CHECK(test, posting_ask_bench_seed_place(1u, EDITORIAL_ROUTE_ID_CHAT, "-1009998887777"));
    ask_num_all(test, ROWS, 2u);
    ask_num_setup(test, CHANNELS_SERVICE_BOT, EDITORIAL_ROUTE_ID_CHAT, ASK_NUM_CHAT);
    ask_num_unclear(test, 1u, ASK_NUM_DUE);
    posting_ask_bench_content()->posts[0].setup.marks = POSTING_ROUTE_PLACE_CHANGED;
    ask_num_check(test, &(ask_num_row){",\"message\":\"42\"", "-1009998887776:42", "message 42"});
}

static void t_ask_num_a_bot_without_a_chat_has_not_moved(ctest_t *test) {
    ask_num_setup(test, CHANNELS_SERVICE_BOT, EDITORIAL_ROUTE_ID_ACCOUNT, "100001");
    ask_num_unclear(test, 1u, ASK_NUM_DUE);
    ask_num_check(test, &(ask_num_row){",\"message\":\"42\"", "", "Noted: this post is online on channel 1."});
    CHECK(test, strstr(ask_num_words, "another destination") == NULL);
}

static void t_ask_num_a_newer_draft_still_knows_the_place(ctest_t *test) {
    ask_num_setup(test, CHANNELS_SERVICE_BOT, EDITORIAL_ROUTE_ID_CHAT, ASK_NUM_CHAT);
    ask_num_unclear(test, 1u, ASK_NUM_DUE);
    posting_ask_bench_posts()->entries[0].revision = 2u;
    posting_ask_bench_content()->posts[0].revision = 2u;
    posting_ask_bench_content()->posts[0].has_approval = 0;
    ask_num_check(test, &(ask_num_row){",\"message\":\"42\"", "-1009998887776:42", "message 42"});
}

static void ask_num_approve_at(ctest_t *test, uint32_t revision, const char *home) {
    posting_ask_bench_posts()->entries[0].revision = revision;
    posting_ask_bench_content()->posts[0].revision = revision;
    CHECK(test, posting_ask_bench_seed_place(1u, EDITORIAL_ROUTE_ID_CHAT, home));
    posting_ask_bench_content()->posts[0].has_approval = 0;
    (void)posting_ask_bench_mark_approved(0u);
    CHECK_EQ_U64(test, posting_ask_bench_content()->posts[0].has_approval, 1);
}

static void t_ask_num_an_approval_for_another_chat_takes_no_message_there(ctest_t *test) {
    for (uint32_t revision = 1u; revision <= 2u; revision++) {
        ask_num_setup(test, CHANNELS_SERVICE_BOT, EDITORIAL_ROUTE_ID_CHAT, ASK_NUM_CHAT);
        ask_num_unclear(test, 1u, ASK_NUM_DUE);
        ask_num_approve_at(test, revision, "-1009998887777");
        ask_num_check(test, &(ask_num_row){",\"message\":\"42\"", "", "This channel has another destination since then"});
        posting_ask_bench_content()->posts[0].has_approval = 0;
        ask_num_check(test, &(ask_num_row){",\"message\":\"42\"", "", "do that by hand on the channel"});
    }
}

static void t_ask_num_an_approval_for_the_same_chat_keeps_the_number(ctest_t *test) {
    ask_num_setup(test, CHANNELS_SERVICE_BOT, EDITORIAL_ROUTE_ID_CHAT, ASK_NUM_CHAT);
    ask_num_unclear(test, 1u, ASK_NUM_DUE);
    ask_num_approve_at(test, 2u, ASK_NUM_CHAT);
    ask_num_check(test, &(ask_num_row){",\"message\":\"42\"", "-1009998887776:42", "message 42"});
}

static void t_ask_num_each_service_has_its_form(ctest_t *test) {
    static const ask_num_row FEED[] = {
        {",\"message\":\"100000000001_42\"", "100000000001_42", "message 100000000001_42."},
        {",\"message\":\"42\"", NULL, "two numbers with _ between them"},
        {",\"message\":\"100000000002_42\"", NULL, "not a message in the place"},
        {",\"url\":\"https://example.test/42\"", "", "Its number is not known"}};
    static const ask_num_row BUSINESS[] = {
        {",\"message\":\"77-a\"", "77-a", "message 77-a."},
        {",\"message\":\"77:a\"", NULL, "the id of the post on this channel, or its whole name"},
        {",\"message\":\"accounts/100001/locations/200002/localPosts/77-a\"", NULL, "Simple cannot tell whether that address"}};
    ask_num_setup(test, CHANNELS_SERVICE_SOCIAL_FEED, EDITORIAL_ROUTE_ID_PAGE, "100000000001");
    ask_num_unclear(test, 1u, ASK_NUM_DUE);
    ask_num_all(test, FEED, sizeof FEED / sizeof FEED[0]);
    ask_num_setup(test, CHANNELS_SERVICE_BUSINESS, EDITORIAL_ROUTE_ID_ACCOUNT, "100001");
    ask_num_unclear(test, 1u, ASK_NUM_DUE);
    ask_num_all(test, BUSINESS, sizeof BUSINESS / sizeof BUSINESS[0]);
    ask_num_setup(test, CHANNELS_SERVICE_BROADCAST, EDITORIAL_ROUTE_ID_ACCOUNT, "100001");
    ask_num_unclear(test, 1u, ASK_NUM_DUE);
    ask_num_check(test, &(ask_num_row){",\"message\":\"42\"", "", "Its number is not known"});
}

static void ask_num_edited(ctest_t *test, const char *before) {
    ask_num_setup(test, CHANNELS_SERVICE_BOT, EDITORIAL_ROUTE_ID_CHAT, ASK_NUM_CHAT);
    ask_num_unclear(test, 2u, 0);
    if (before == NULL) return;
    ask_num_seed(test, &(posting_ask_bench_pub_spec){.due_utc = 1, .num = 2u, .post = 1u, .revision = 1u, .channel = 1u,
                                                      .state = EDITORIAL_PUB_LIVE_STATE, .remote_id = before});
}

static void t_ask_num_a_changed_message_keeps_the_known_number(ctest_t *test) {
    static const ask_num_row ROWS[] = {
        {"", "-1009998887777:42", "It is noted as message 42. Simple can change"},
        {",\"message\":\"42\"", "-1009998887777:42", "message 42"},
        {",\"url\":\"https://t.me/c/9998887777/42\"", "-1009998887777:42", "message 42"},
        {",\"url\":\"https://t.me/example/42\"", "-1009998887777:42", "message 42"},
        {",\"message\":\"43\"", NULL, "not the one Simple knows. Leave message and url out."},
        {",\"message\":\"x\"", NULL, "not the one Simple knows."},
        {",\"url\":\"https://t.me/example/43\"", NULL, "not the one Simple knows."},
        {",\"url\":\"https://t.me/c/9998887776/42\"", NULL, "not the one Simple knows."}};
    ask_num_edited(test, "-1009998887777:42");
    ask_num_all(test, ROWS, sizeof ROWS / sizeof ROWS[0]);
    ask_num_edited(test, "42");
    ask_num_check(test, &(ask_num_row){",\"message\":\"42\"", "42", "message 42"});
    ask_num_check(test, &(ask_num_row){",\"message\":\"43\"", NULL, "not the one Simple knows."});
}

static void t_ask_num_a_change_without_a_known_number_takes_none(ctest_t *test) {
    ask_num_edited(test, NULL);
    ask_num_check(test, &(ask_num_row){",\"message\":\"42\"", NULL, "not the one Simple knows."});
    ask_num_check(test, &(ask_num_row){",\"url\":\"https://t.me/c/9998887776/42\"", NULL, "not the one Simple knows."});
    ask_num_check(test, &(ask_num_row){"", "", "Its number is not known"});
}

static void t_ask_num_a_typed_number_is_corrected_only_after_a_refusal(ctest_t *test) {
    ask_num_edited(test, "-1009998887777:42");
    posting_ask_bench_pubs()->records[1].is_number_typed = 1u;
    ask_num_check(test, &(ask_num_row){",\"message\":\"43\"", NULL, "not the one Simple knows."});
    ask_num_check(test, &(ask_num_row){",\"message\":\"42\"", "-1009998887777:42", "message 42"});
}

static void t_ask_num_a_new_send_does_not_take_the_number_of_the_old_one(ctest_t *test) {
    ask_num_setup(test, CHANNELS_SERVICE_BOT, EDITORIAL_ROUTE_ID_CHAT, ASK_NUM_CHAT);
    ask_num_unclear(test, 2u, ASK_NUM_DUE);
    ask_num_seed(test, &(posting_ask_bench_pub_spec){.due_utc = 1, .num = 2u, .post = 1u, .revision = 1u, .channel = 1u,
                                                      .state = EDITORIAL_PUB_LIVE_STATE, .remote_id = "-1009998887776:42"});
    ask_num_check(test, &(ask_num_row){",\"message\":\"42\"", NULL, "belongs to another post on this channel"});
}

static void t_ask_num_a_long_number_is_kept_whole_or_refused(ctest_t *test) {
    static const ask_num_row FEED[] = {
        {",\"message\":\"1000000000000001_1000000000000000042\"", "1000000000000001_1000000000000000042",
         "message 1000000000000001_1000000000000000042."},
        {",\"message\":\"1000000000000001_10000000000000000042\"", NULL, "Simple keeps no number longer than 36 signs."}};
    static const ask_num_row BUSINESS[] = {
        {",\"message\":\"abcdefghijklmnopqrstuvwxyz0123456789\"", "abcdefghijklmnopqrstuvwxyz0123456789",
         "message abcdefghijklmnopqrstuvwxyz0123456789."},
        {",\"message\":\"abcdefghijklmnopqrstuvwxyz0123456789-\"", NULL, "Simple keeps no id longer than 36 signs."}};
    ask_num_setup(test, CHANNELS_SERVICE_SOCIAL_FEED, EDITORIAL_ROUTE_ID_PAGE, "1000000000000001");
    ask_num_unclear(test, 1u, ASK_NUM_DUE);
    ask_num_all(test, FEED, sizeof FEED / sizeof FEED[0]);
    ask_num_setup(test, CHANNELS_SERVICE_BUSINESS, EDITORIAL_ROUTE_ID_ACCOUNT, "100001");
    ask_num_unclear(test, 1u, ASK_NUM_DUE);
    ask_num_all(test, BUSINESS, sizeof BUSINESS / sizeof BUSINESS[0]);
}

CTEST_SUITE("posting_ask_number",
            {"a_link_to_another_chat_is_refused", t_ask_num_a_link_to_another_chat_is_refused},
            {"a_taken_number_counts_with_its_chat", t_ask_num_a_taken_number_counts_with_its_chat},
            {"another_destination_keeps_no_number", t_ask_num_another_destination_keeps_no_number},
            {"a_bot_without_a_chat_has_not_moved", t_ask_num_a_bot_without_a_chat_has_not_moved},
            {"a_newer_draft_still_knows_the_place", t_ask_num_a_newer_draft_still_knows_the_place},
            {"an_approval_for_another_chat_takes_no_message_there",
             t_ask_num_an_approval_for_another_chat_takes_no_message_there},
            {"an_approval_for_the_same_chat_keeps_the_number", t_ask_num_an_approval_for_the_same_chat_keeps_the_number},
            {"each_service_has_its_form", t_ask_num_each_service_has_its_form},
            {"a_long_number_is_kept_whole_or_refused", t_ask_num_a_long_number_is_kept_whole_or_refused},
            {"a_changed_message_keeps_the_known_number", t_ask_num_a_changed_message_keeps_the_known_number},
            {"a_change_without_a_known_number_takes_none", t_ask_num_a_change_without_a_known_number_takes_none},
            {"a_typed_number_is_corrected_only_after_a_refusal", t_ask_num_a_typed_number_is_corrected_only_after_a_refusal},
            {"a_new_send_does_not_take_the_number_of_the_old_one", t_ask_num_a_new_send_does_not_take_the_number_of_the_old_one})
