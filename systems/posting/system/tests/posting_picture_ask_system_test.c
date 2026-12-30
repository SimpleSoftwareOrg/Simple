#include <string.h>

#include "ctest/ctest.h"
#include "lib/rt/rawfile/rawfile.h"
#include "systems/posting/system/tests/posting_composed_kit.h"

enum { ASK_CHANNEL = 1, ASK_DUE = POSTING_BENCH_START_UTC + 1000, ASK_STEP_S = 10, ASK_LONG = 90 };

static const char ASK_OLD[] = "https://media.example.test/poster/One_1.jpg";
static const char ASK_NEW[] = "https://media.example.test/poster/Two_2.jpg";
static const char ASK_ONLINE[] = "{\"ok\":true,\"result\":{\"message_id\":42,\"chat\":{\"id\":-1009998887776,\"type\":\"channel\"}}}";
static const char ASK_LIMITED[] = "{\"ok\":false,\"error_code\":429,\"parameters\":{\"retry_after\":1800}}";

static uint16_t ask_status;
static uint32_t ask_answered;
static uint32_t ask_sends_answered;
static const char *ask_send_answer;

static bool ask_holds(const rawfile_record *rec, const char *needle) {
    size_t width = strlen(needle);
    if (rec->head.kind != CHANNELS_OUTCALL_REQUEST && rec->head.kind != CHANNELS_OUTCALL_REQUEST_HEADERS) return false;
    for (size_t offset = 0; offset + width <= rec->head.len; offset++) {
        if (memcmp(rec->payload + offset, needle, width) == 0) return true;
    }
    return false;
}

static uint32_t ask_count(const char *needle) {
    const evstep_area *area = &approval_kit_bench()->area;
    uint32_t offset = 0;
    uint32_t found = 0;
    rawfile_record rec;
    while (offset < area->used && rawfile_parse(area->bytes + offset, area->used - offset, offset, &rec)) {
        if (ask_holds(&rec, needle)) found += 1u;
        offset += rec.size;
    }
    return found;
}

static uint32_t ask_asked(void) {
    return ask_count("bytes=0-0");
}

static uint32_t ask_sent(void) {
    return ask_count("\"photo\":");
}

static void ask_answer_send(ctest_t *test) {
    const uint16_t status = ask_send_answer == ASK_LIMITED ? 429u : 200u;
    const e2e_answer_spec answer = {.status = status, .exchanged = 1u, .body = ask_send_answer};
    if (ask_sent() == ask_sends_answered) return;
    ask_sends_answered = ask_sent();
    CHECK_EQ_I64(test, e2e_answer_latest_go(approval_kit_bench(), &answer), EVSTEP_DONE);
    ask_send_answer = ASK_ONLINE;
}

static void ask_answer(ctest_t *test) {
    const e2e_answer_spec answer = {.status = ask_status, .exchanged = ask_status != 0u ? 1u : 0u};
    if (ask_status == 1u || ask_asked() == ask_answered) return;
    ask_answered = ask_asked();
    CHECK_EQ_I64(test, e2e_answer_latest_go(approval_kit_bench(), &answer), EVSTEP_DONE);
}

static void ask_run(ctest_t *test, uint32_t turns) {
    for (uint32_t turn = 0; turn < turns; turn++) {
        CHECK_EQ_I64(test, e2e_tick_channels(approval_kit_bench(), ASK_STEP_S), EVSTEP_DONE);
        ask_answer(test);
        ask_answer_send(test);
        e2e_drain_editorial(approval_kit_bench(), 1u);
    }
}

static void ask_ready(ctest_t *test, uint16_t flags, uint16_t status) {
    ask_status = status;
    ask_answered = 0;
    ask_sends_answered = 0;
    ask_send_answer = ASK_ONLINE;
    approval_kit_open(test, ASK_CHANNEL, flags);
    composed_kit_draft(test, ASK_CHANNEL);
    CHECK_EQ_I64(test, composed_kit_picture(ASK_OLD), EVSTEP_DONE);
    composed_kit_schedule(test, ASK_DUE);
    approval_kit_run_to_call(test);
}

static void ask_check_one_alert(ctest_t *test) {
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_ALERTS, "{}"));
    CHECK(test, approval_kit_says("alerts: 1 "));
}

static void ask_check_refused(ctest_t *test, const char *words) {
    CHECK_EQ_U64(test, ask_sent(), 0);
    ask_check_one_alert(test);
    CHECK(test, approval_kit_tool(test, POSTING_TOOL_WAITING, "{}"));
    CHECK(test, approval_kit_says(" state=failed "));
    CHECK(test, approval_kit_says(words));
    ask_run(test, ASK_LONG);
    CHECK_EQ_U64(test, ask_sent(), 0);
    ask_check_one_alert(test);
}

static void t_ask_an_unchanged_file_is_sent_once(ctest_t *test) {
    ask_ready(test, EDITORIAL_CHAN_ASKS_PICTURE, 304u);
    CHECK_EQ_U64(test, ask_sent(), 0);
    ask_run(test, ASK_LONG);
    CHECK_EQ_U64(test, ask_asked(), 1);
    CHECK_EQ_U64(test, ask_sent(), 1);
}

static void t_ask_a_replaced_file_is_never_sent(ctest_t *test) {
    ask_ready(test, EDITORIAL_CHAN_ASKS_PICTURE, 200u);
    ask_run(test, 6);
    CHECK_EQ_U64(test, ask_asked(), 1);
    ask_check_refused(test, "its picture was replaced since it was written");
}

static void t_ask_a_gone_file_is_never_sent(ctest_t *test) {
    ask_ready(test, EDITORIAL_CHAN_ASKS_PICTURE, 404u);
    ask_run(test, 6);
    ask_check_refused(test, "its picture is gone from the store");
}

static void t_ask_a_silent_store_is_asked_five_times(ctest_t *test) {
    ask_ready(test, EDITORIAL_CHAN_ASKS_PICTURE, 500u);
    ask_run(test, ASK_LONG);
    CHECK_EQ_U64(test, ask_asked(), CHAN_SYNC_PICTURE_TRIES);
    ask_check_refused(test, "the picture store gave no answer");
}

static void t_ask_silent_twice_then_the_same(ctest_t *test) {
    ask_ready(test, EDITORIAL_CHAN_ASKS_PICTURE, 500u);
    for (uint32_t turn = 0; turn < ASK_LONG && ask_answered < 2u; turn++) ask_run(test, 1);
    ask_status = 304u;
    ask_run(test, ASK_LONG);
    CHECK_EQ_U64(test, ask_asked(), 3);
    CHECK_EQ_U64(test, ask_sent(), 1);
    CHECK_EQ_U64(test, approval_kit_count(CHANNELS_ALERT), 0);
}

static void ask_until_asked(ctest_t *test) {
    for (uint32_t turn = 0; turn < ASK_LONG && ask_asked() == 0u; turn++) ask_run(test, 1);
    CHECK_EQ_U64(test, ask_asked(), 1);
}

static void t_ask_restart_while_the_question_is_out(ctest_t *test) {
    ask_ready(test, EDITORIAL_CHAN_ASKS_PICTURE, 1u);
    ask_until_asked(test);
    approval_kit_restart(test);
    ask_status = 304u;
    ask_run(test, ASK_LONG);
    CHECK_EQ_U64(test, ask_sent(), 1);
}

static void t_ask_withdrawn_while_the_question_is_out(ctest_t *test) {
    ask_ready(test, EDITORIAL_CHAN_ASKS_PICTURE, 1u);
    ask_until_asked(test);
    CHECK(test, approval_kit_post_tool(test, POSTING_TOOL_WITHDRAW, ""));
    ask_status = 304u;
    ask_answered = 0;
    ask_answer(test);
    ask_run(test, ASK_LONG);
    CHECK_EQ_U64(test, ask_sent(), 0);
}

static void t_ask_switched_off_while_the_question_is_out(ctest_t *test) {
    ask_ready(test, EDITORIAL_CHAN_ASKS_PICTURE, 1u);
    ask_until_asked(test);
    CHECK_EQ_I64(test, e2e_set_switch(approval_kit_bench(), ASK_CHANNEL, 0), EVSTEP_DONE);
    ask_status = 304u;
    ask_answered = 0;
    ask_answer(test);
    ask_run(test, ASK_LONG);
    CHECK_EQ_U64(test, ask_sent(), 0);
}

static void t_ask_the_list_changed_while_the_question_is_out(ctest_t *test) {
    ask_ready(test, EDITORIAL_CHAN_ASKS_PICTURE, 1u);
    ask_until_asked(test);
    CHECK_EQ_I64(test, composed_kit_picture(ASK_NEW), EVSTEP_DONE);
    ask_status = 304u;
    ask_answered = 0;
    ask_answer(test);
    ask_run(test, ASK_LONG);
    CHECK_EQ_U64(test, ask_sent(), 0);
}

static void t_ask_again_after_half_an_hour_of_too_many_requests(ctest_t *test) {
    ask_ready(test, EDITORIAL_CHAN_ASKS_PICTURE, 304u);
    ask_send_answer = ASK_LIMITED;
    for (uint32_t turn = 0; turn < 3u * ASK_LONG && ask_sent() < 2u; turn++) ask_run(test, 1);
    CHECK_EQ_U64(test, ask_asked(), 2);
    CHECK_EQ_U64(test, ask_sent(), 2);
}

static void t_ask_a_channel_without_the_flag_asks_nothing(ctest_t *test) {
    ask_ready(test, 0, 304u);
    CHECK_EQ_U64(test, ask_sent(), 1);
    ask_run(test, ASK_LONG);
    CHECK_EQ_U64(test, ask_asked(), 0);
}

CTEST_SUITE("posting_picture_ask_system",
            {"an_unchanged_file_is_sent_once", t_ask_an_unchanged_file_is_sent_once},
            {"a_replaced_file_is_never_sent", t_ask_a_replaced_file_is_never_sent},
            {"a_gone_file_is_never_sent", t_ask_a_gone_file_is_never_sent},
            {"a_silent_store_is_asked_five_times", t_ask_a_silent_store_is_asked_five_times},
            {"silent_twice_then_the_same", t_ask_silent_twice_then_the_same},
            {"restart_while_the_question_is_out", t_ask_restart_while_the_question_is_out},
            {"withdrawn_while_the_question_is_out", t_ask_withdrawn_while_the_question_is_out},
            {"switched_off_while_the_question_is_out", t_ask_switched_off_while_the_question_is_out},
            {"the_list_changed_while_the_question_is_out", t_ask_the_list_changed_while_the_question_is_out},
            {"again_after_half_an_hour_of_too_many_requests", t_ask_again_after_half_an_hour_of_too_many_requests},
            {"a_channel_without_the_flag_asks_nothing", t_ask_a_channel_without_the_flag_asks_nothing})
