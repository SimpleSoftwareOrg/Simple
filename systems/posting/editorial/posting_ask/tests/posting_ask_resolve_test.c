#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/catalog/channels_catalog.h"
#include "systems/posting/editorial/posting_ask/tests/posting_ask_bench.h"

enum { ASK_RES_EVENT_S = 216000, ASK_RES_DUE = POSTING_ASK_BENCH_START_UTC - 600 };

static posting_ask_bench ask_res_bench;
static char ask_res_args[900];
static char ask_res_words[4097];

static posting_ask_bench_pub_spec ask_res_unclear(void) {
    return (posting_ask_bench_pub_spec){.due_utc = ASK_RES_DUE, .num = 1u, .post = 1u, .revision = 1u, .channel = 1u,
                                        .state = EDITORIAL_PUB_WAITS_PERSON_STATE, .reason = EDITORIAL_WAIT_UNKNOWN,
                                        .mode = EDITORIAL_MODE_API};
}

static void ask_res_setup_at(ctest_t *test, const posting_ask_bench_pub_spec *pub, int64_t start_utc) {
    posting_ask_bench_post_spec spec = {.num = 1u, .channel = 1u, .text = "Blue Party", .start_utc = start_utc};
    posting_content_channel *channel;
    CHECK(test, posting_ask_bench_open(&ask_res_bench));
    CHECK_EQ_I64(test, posting_ask_bench_set_editor(&ask_res_bench, 5, 2), EVTEST_OK);
    CHECK_EQ_I64(test, posting_ask_bench_set_editor(&ask_res_bench, 6, 2), EVTEST_OK);
    CHECK_EQ_I64(test, posting_ask_bench_set_approver(&ask_res_bench, 5, 1), EVTEST_OK);
    CHECK(test, posting_ask_bench_seed_post(&spec, NULL));
    CHECK(test, posting_ask_bench_seed_place(1u, EDITORIAL_ROUTE_ID_CHAT, "@example"));
    CHECK(test, posting_ask_bench_mark_approved(0u));
    channel = &posting_ask_bench_content()->channels[0];
    channel->has_desc = 1u;
    channel->desc.channel = 1u;
    channel->desc.service = CHANNELS_SERVICE_BOT;
    channel->desc.flags = EDITORIAL_CHAN_CAN_EDIT | EDITORIAL_CHAN_CAN_DELETE;
    CHECK(test, posting_ask_bench_seed_pub(pub));
}

static void ask_res_setup(ctest_t *test, const posting_ask_bench_pub_spec *pub) {
    ask_res_setup_at(test, pub, POSTING_ASK_BENCH_START_UTC + ASK_RES_EVENT_S);
}

static uint32_t ask_res_changes(void) {
    return posting_ask_bench_count(&ask_res_bench, EDITORIAL_PUB_DUE_WANTED) +
           posting_ask_bench_count(&ask_res_bench, EDITORIAL_PUB_LIVE_REPORT) +
           posting_ask_bench_count(&ask_res_bench, EDITORIAL_PUB_FAILED_REPORT) +
           posting_ask_bench_count(&ask_res_bench, EDITORIAL_SCHEDULE_WANTED);
}

static editorial_posting_answered ask_res_call_by(ctest_t *test, uint32_t person, const char *more) {
    posting_ask_bench_call call = {.tool = POSTING_TOOL_RESOLVE, .caller = CALL_CALLER_PERSON, .person = person,
                                   .args = ask_res_args};
    editorial_posting_answered answer = {0};
    (void)snprintf(ask_res_args, sizeof ask_res_args, "{\"pub_id\":\"30000000000000000000000000000001\"%s}", more);
    CHECK_EQ_I64(test, posting_ask_bench_ask(&ask_res_bench, &call), EVTEST_OK);
    CHECK(test, posting_ask_bench_answer(&ask_res_bench, &answer));
    CHECK(test, posting_ask_bench_words(&ask_res_bench, ask_res_words, sizeof ask_res_words));
    CHECK(test, posting_ask_bench_records_valid(&ask_res_bench));
    return answer;
}

static void ask_res_expect_refused(ctest_t *test, const char *more, uint8_t reason, const char *words) {
    editorial_posting_answered answer = ask_res_call_by(test, 5u, more);
    CHECK_EQ_U64(test, answer.outcome, POSTING_OUTCOME_REFUSED);
    CHECK_EQ_U64(test, answer.reason, reason);
    CHECK_EQ_U64(test, ask_res_changes(), 0);
    CHECK(test, strstr(ask_res_words, words) != NULL);
}

static void t_ask_res_only_an_approver_may_settle(ctest_t *test) {
    posting_ask_bench_pub_spec pub = ask_res_unclear();
    editorial_posting_answered answer;
    ask_res_setup(test, &pub);
    answer = ask_res_call_by(test, 6u, ",\"outcome\":\"send_again\"");
    CHECK_EQ_U64(test, answer.outcome, POSTING_OUTCOME_REFUSED);
    CHECK_EQ_U64(test, answer.reason, POSTING_REASON_NOT_APPROVER);
    CHECK_EQ_U64(test, ask_res_changes(), 0);
    answer = ask_res_call_by(test, 5u, "");
    CHECK_EQ_U64(test, answer.outcome, POSTING_OUTCOME_OK);
    CHECK_EQ_U64(test, ask_res_changes(), 0);
    CHECK(test, strstr(ask_res_words, "How to check: open channel 1 and look for a post that begins \"Blue Party\", sent soon"
                                      " after due_utc 1799999400.") != NULL);
}

static void t_ask_res_online_reports_the_number(ctest_t *test) {
    posting_ask_bench_pub_spec pub = ask_res_unclear();
    editorial_pub_live_report report;
    struct { editorial_pub_live_report head; char tail[34]; } whole;
    ask_res_setup(test, &pub);
    CHECK_EQ_U64(test, ask_res_call_by(test, 5u, ",\"outcome\":\"online\",\"url\":\"https://t.me/example/42\"").outcome,
                 POSTING_OUTCOME_OK);
    CHECK_EQ_U64(test, ask_res_changes(), 1);
    CHECK(test, posting_ask_bench_payload(&ask_res_bench, EDITORIAL_PUB_LIVE_REPORT, &whole, sizeof whole.head + 34u));
    report = whole.head;
    CHECK_EQ_I64(test, report.live_utc, POSTING_ASK_BENCH_START_UTC);
    CHECK_EQ_U64(test, report.person, 5);
    CHECK_EQ_U64(test, report.actor, EDITORIAL_PUB_ACTOR_PERSON);
    CHECK_EQ_U64(test, report.remote_id_bytes, 11);
    CHECK_EQ_U64(test, report.url_bytes, 23);
    CHECK(test, memcmp(whole.tail, "@example:42https://t.me/example/42", 34) == 0);
    CHECK(test, strstr(ask_res_words, "message 42. Simple did not look whether that number is right. Simple does not change or") != NULL);
}

static void t_ask_res_online_without_a_number_says_so(ctest_t *test) {
    posting_ask_bench_pub_spec pub = ask_res_unclear();
    editorial_pub_live_report report;
    ask_res_setup(test, &pub);
    CHECK_EQ_U64(test, ask_res_call_by(test, 5u, ",\"outcome\":\"online\"").outcome, POSTING_OUTCOME_OK);
    CHECK(test, posting_ask_bench_payload(&ask_res_bench, EDITORIAL_PUB_LIVE_REPORT, &report, sizeof report));
    CHECK_EQ_U64(test, report.remote_id_bytes, 0);
    CHECK(test, strstr(ask_res_words, "Its number is not known, so Simple cannot change or delete it.") != NULL);
}

static void t_ask_res_a_wrong_number_is_refused(ctest_t *test) {
    posting_ask_bench_pub_spec pub = ask_res_unclear();
    posting_ask_bench_pub_spec other = {.due_utc = 1, .num = 2u, .post = 2u, .revision = 1u, .channel = 1u,
                                        .state = EDITORIAL_PUB_LIVE_STATE, .mode = EDITORIAL_MODE_API, .remote_id = "-77:41"};
    ask_res_setup(test, &pub);
    CHECK(test, posting_ask_bench_seed_pub(&other));
    ask_res_expect_refused(test, ",\"outcome\":\"online\",\"message\":\"abc\"", POSTING_REASON_BAD_ARGS, "digits only");
    ask_res_expect_refused(test, ",\"outcome\":\"online\",\"url\":\"http://t.me/example/42\"", POSTING_REASON_BAD_ARGS, "give pub_id");
    ask_res_expect_refused(test, ",\"outcome\":\"online\",\"url\":\"https://t.me/a b\"", POSTING_REASON_BAD_ARGS, "give pub_id");
    ask_res_expect_refused(test, ",\"outcome\":\"online\",\"message\":\"43\",\"url\":\"https://t.me/example/42\"",
                           POSTING_REASON_BAD_ARGS, "names another message");
    ask_res_expect_refused(test, ",\"outcome\":\"online\",\"message\":\"41\"", POSTING_REASON_BAD_ARGS,
                           "belongs to another post on this channel");
    ask_res_expect_refused(test, ",\"outcome\":\"online\",\"url\":\"https://t.me/example/41\"", POSTING_REASON_BAD_ARGS,
                           "belongs to another post on this channel");
    ask_res_expect_refused(test, ",\"outcome\":\"online\",\"url\":\"https://t.me/c/1/41\"", POSTING_REASON_BAD_ARGS, "cannot tell whether");
    CHECK(test, strstr(ask_res_words, " How to check: open channel 1") != NULL);
}

static void t_ask_res_the_service_decides_how_a_number_is_read(ctest_t *test) {
    posting_ask_bench_pub_spec pub = ask_res_unclear();
    editorial_pub_live_report report;
    ask_res_setup(test, &pub);
    posting_ask_bench_content()->channels[0].desc.service = CHANNELS_SERVICE_BUSINESS;
    ask_res_expect_refused(test, ",\"outcome\":\"online\",\"message\":\"4.2\"", POSTING_REASON_BAD_ARGS, "must be the id of the post");
    ask_res_setup(test, &pub);
    posting_ask_bench_content()->channels[0].desc.service = CHANNELS_SERVICE_PHOTO_NET;
    ask_res_expect_refused(test, ",\"outcome\":\"online\",\"message\":\"4.2\"", POSTING_REASON_BAD_ARGS, "written with digits only");
    CHECK_EQ_U64(test, ask_res_call_by(test, 5u, ",\"outcome\":\"online\",\"message\":\"42\"").outcome, POSTING_OUTCOME_OK);
    CHECK(test, posting_ask_bench_payload(&ask_res_bench, EDITORIAL_PUB_LIVE_REPORT, &report, sizeof report));
    CHECK_EQ_U64(test, report.remote_id_bytes, 2);
}

static void t_ask_res_send_again_wants_the_same_time(ctest_t *test) {
    posting_ask_bench_pub_spec pub = ask_res_unclear();
    editorial_pub_due_wanted wanted;
    ask_res_setup(test, &pub);
    CHECK_EQ_U64(test, ask_res_call_by(test, 5u, ",\"outcome\":\"send_again\"").outcome, POSTING_OUTCOME_OK);
    CHECK_EQ_U64(test, ask_res_changes(), 1);
    CHECK(test, posting_ask_bench_payload(&ask_res_bench, EDITORIAL_PUB_DUE_WANTED, &wanted, sizeof wanted));
    CHECK_EQ_I64(test, wanted.due_utc, ASK_RES_DUE);
    CHECK_EQ_U64(test, wanted.revision, 1);
    CHECK_EQ_U64(test, wanted.mode, EDITORIAL_MODE_API);
    CHECK_EQ_U64(test, wanted.actor, EDITORIAL_PUB_ACTOR_PERSON);
    CHECK_EQ_U64(test, wanted.pub_id[0], 0x30);
    CHECK_EQ_U64(test, wanted.post_id[0], 0x10);
    CHECK(test, strstr(ask_res_words, "goes out once more on channel 1, at once if the channel is on.") != NULL);
}

static void t_ask_res_send_again_asks_the_approval_anew(ctest_t *test) {
    posting_ask_bench_pub_spec pub = ask_res_unclear();
    ask_res_setup(test, &pub);
    posting_ask_bench_content()->posts[0].approved_hash[0] ^= 1u;
    ask_res_expect_refused(test, ",\"outcome\":\"send_again\"", POSTING_REASON_APPROVAL_REFUSED,
                           "Not sent again: a picture, the event's title or its end is no longer the approved one.");
    CHECK(test, strstr(ask_res_words, "call resolve with outcome \"not_online\"") != NULL);
    CHECK(test, strstr(ask_res_words, "How to check: ") != NULL);
}

static void t_ask_res_send_again_has_the_limit_of_the_schedule(ctest_t *test) {
    posting_ask_bench_pub_spec pub = ask_res_unclear();
    ask_res_setup(test, &pub);
    ask_res_bench.shift_s = 21000;
    CHECK_EQ_U64(test, ask_res_call_by(test, 5u, ",\"outcome\":\"send_again\"").outcome, POSTING_OUTCOME_OK);
    ask_res_bench.shift_s = 21001;
    ask_res_expect_refused(test, ",\"outcome\":\"send_again\"", POSTING_REASON_TIME_REFUSED,
                           "passed more than 6 h ago, and a post that late is not sent. Settle this one first: if it is"
                           " not online, call resolve with outcome \"not_online\". To post it later, then call withdraw,");
    CHECK(test, strstr(ask_res_words, "Call schedule with at") == NULL);
}

static void t_ask_res_nothing_goes_out_after_the_start(ctest_t *test) {
    posting_ask_bench_pub_spec pub = ask_res_unclear();
    pub.due_utc = POSTING_ASK_BENCH_START_UTC + ASK_RES_EVENT_S - 60;
    ask_res_setup(test, &pub);
    ask_res_bench.shift_s = ASK_RES_EVENT_S;
    CHECK_EQ_U64(test, ask_res_call_by(test, 5u, ",\"outcome\":\"send_again\"").outcome, POSTING_OUTCOME_OK);
    ask_res_bench.shift_s = ASK_RES_EVENT_S + 1;
    ask_res_expect_refused(test, ",\"outcome\":\"send_again\"", POSTING_REASON_TIME_REFUSED, "already started on");
    CHECK_EQ_U64(test, ask_res_call_by(test, 5u, ",\"outcome\":\"not_online\"").outcome, POSTING_OUTCOME_OK);
}

static void t_ask_res_an_event_with_a_start_of_zero_has_started(ctest_t *test) {
    posting_ask_bench_pub_spec pub = ask_res_unclear();
    ask_res_setup_at(test, &pub, 0);
    ask_res_expect_refused(test, ",\"outcome\":\"send_again\"", POSTING_REASON_TIME_REFUSED, "already started on");
    CHECK_EQ_U64(test, ask_res_changes(), 0);
}

static void t_ask_res_a_wrong_clock_sends_nothing(ctest_t *test) {
    posting_ask_bench_pub_spec pub = ask_res_unclear();
    ask_res_setup(test, &pub);
    ask_res_bench.shift_s = -(int64_t)POSTING_ASK_BENCH_START_UTC - 5;
    ask_res_expect_refused(test, ",\"outcome\":\"send_again\"", POSTING_REASON_TIME_REFUSED, "does not know the time yet");
    ask_res_expect_refused(test, ",\"outcome\":\"online\",\"message\":\"42\"", POSTING_REASON_TIME_REFUSED, "Try again in a minute");
    ask_res_bench.shift_s = 5000000000;
    ask_res_expect_refused(test, ",\"outcome\":\"send_again\"", POSTING_REASON_TIME_REFUSED, "already started on");
}

static void t_ask_res_not_online_reports_the_failure(ctest_t *test) {
    posting_ask_bench_pub_spec pub = ask_res_unclear();
    editorial_pub_failed_report report;
    ask_res_setup(test, &pub);
    CHECK_EQ_U64(test, ask_res_call_by(test, 5u, ",\"outcome\":\"not_online\"").outcome, POSTING_OUTCOME_OK);
    CHECK_EQ_U64(test, ask_res_changes(), 1);
    CHECK(test, posting_ask_bench_payload(&ask_res_bench, EDITORIAL_PUB_FAILED_REPORT, &report, sizeof report));
    CHECK_EQ_U64(test, report.person, 5);
    CHECK_EQ_U64(test, report.retryable, 0);
    CHECK_EQ_U64(test, report.actor, EDITORIAL_PUB_ACTOR_PERSON);
    CHECK(test, strstr(ask_res_words, "Nothing is sent.") != NULL);
}

CTEST_SUITE("posting_ask_resolve",
            {"only_an_approver_may_settle", t_ask_res_only_an_approver_may_settle},
            {"online_reports_the_number", t_ask_res_online_reports_the_number},
            {"online_without_a_number_says_so", t_ask_res_online_without_a_number_says_so},
            {"a_wrong_number_is_refused", t_ask_res_a_wrong_number_is_refused},
            {"the_service_decides_how_a_number_is_read", t_ask_res_the_service_decides_how_a_number_is_read},
            {"send_again_wants_the_same_time", t_ask_res_send_again_wants_the_same_time},
            {"send_again_asks_the_approval_anew", t_ask_res_send_again_asks_the_approval_anew},
            {"send_again_has_the_limit_of_the_schedule", t_ask_res_send_again_has_the_limit_of_the_schedule},
            {"nothing_goes_out_after_the_start", t_ask_res_nothing_goes_out_after_the_start},
            {"an_event_with_a_start_of_zero_has_started", t_ask_res_an_event_with_a_start_of_zero_has_started},
            {"a_wrong_clock_sends_nothing", t_ask_res_a_wrong_clock_sends_nothing},
            {"not_online_reports_the_failure", t_ask_res_not_online_reports_the_failure})
