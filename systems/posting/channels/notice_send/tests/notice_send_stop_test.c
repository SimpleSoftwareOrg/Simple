#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/notice_send/tests/notice_send_bench.h"

typedef struct stop_row {
    const char *name;
    const char *body;
    int64_t new_chat_id;
    uint16_t status;
    uint8_t stops_first;
    uint8_t stops_later;
} stop_row;

static const stop_row stop_rows[] = {
    {"arrived", "{\"ok\":true,\"result\":{\"message_id\":7,\"chat\":{\"id\":-1001234567890,\"type\":\"supergroup\"}}}", 0, 200, 0, 0},
    {"another chat", "{\"ok\":true,\"result\":{\"message_id\":7,\"chat\":{\"id\":-1009999999999,\"type\":\"supergroup\"}}}", 0, 200, 1, 1},
    {"a channel", "{\"ok\":true,\"result\":{\"message_id\":7,\"chat\":{\"id\":-1001234567890,\"type\":\"channel\"}}}", 0, 200, 1, 1},
    {"a new number", "{\"ok\":false,\"parameters\":{\"migrate_to_chat_id\":-1009999999999}}", -1009999999999, 400, 1, 1},
    {"a new number that is none", "{\"ok\":false,\"parameters\":{\"migrate_to_chat_id\":1234567890}}", 0, 400, 1, 1},
    {"no such chat", "{\"ok\":false,\"error_code\":400}", 0, 400, 1, 0},
    {"too many", "{\"ok\":false,\"error_code\":429}", 0, 429, 1, 0},
    {"half an answer", "{\"ok\":true,\"resu", 0, 200, 1, 0},
    {"far side broke", "", 0, 502, 1, 0},
};

static notice_send_bench stop_bench;

static void stop_flight(uint8_t is_first) {
    send_bench_open(&stop_bench);
    stop_bench.is_first = is_first;
    send_bench_set(&stop_bench, SEND_BENCH_CHAT, 1u);
    send_bench_wanted(&stop_bench, 1u, "x");
    send_bench_go(&stop_bench, &stop_bench.want, SEND_BENCH_NOON + 1);
}

static void stop_answer(const stop_row *row) {
    const outcall_answered event = {.status = row->status, .exchanged = 1u};
    send_bench_answer(&stop_bench, &event, row->body);
    send_bench_done(&stop_bench, stop_bench.result.outcome);
}

static void stop_check(ctest_t *test, const stop_row *row, uint8_t is_first) {
    uint8_t stops = is_first != 0u ? row->stops_first : row->stops_later;
    stop_flight(is_first);
    stop_answer(row);
    CHECK_EQ_STR(test, stop_bench.ended.stopped == stops ? "as in the table" : row->name, "as in the table");
    CHECK_EQ_I64(test, stop_bench.ended.new_chat_id, row->new_chat_id);
    send_bench_wanted(&stop_bench, 2u, "y");
    CHECK_EQ_U64(test, stop_bench.wants, stops != 0u ? 1u : 2u);
}

static void t_notice_send_stops_by_the_table(ctest_t *test) {
    for (size_t index = 0; index < sizeof stop_rows / sizeof stop_rows[0]; index++) {
        stop_check(test, &stop_rows[index], 1u);
        stop_check(test, &stop_rows[index], 0u);
    }
}

static void t_notice_send_a_first_message_without_an_answer_stops(ctest_t *test) {
    static const uint8_t lost[] = {OUTCALL_OUTCOME_UNKNOWN, OUTCALL_OUTCOME_LOST};
    for (size_t index = 0; index < sizeof lost; index++) {
        stop_flight(1u);
        send_bench_done(&stop_bench, lost[index]);
        CHECK_EQ_U64(test, stop_bench.ended.stopped, 1u);
        stop_flight(0u);
        send_bench_done(&stop_bench, lost[index]);
        CHECK_EQ_U64(test, stop_bench.ended.stopped, 0u);
    }
}

static void t_notice_send_without_a_key_every_message_stops(ctest_t *test) {
    for (uint8_t is_first = 0; is_first < 2u; is_first++) {
        const outcall_answered event = {.outcome = OUTCALL_DRIVER_NO_SECRET};
        stop_flight(is_first);
        send_bench_answer(&stop_bench, &event, "");
        send_bench_done(&stop_bench, stop_bench.result.outcome);
        CHECK_EQ_U64(test, stop_bench.ended.why, CHANNELS_NOTICE_WHY_NO_KEY);
        CHECK_EQ_U64(test, stop_bench.ended.stopped, 1u);
        send_bench_wanted(&stop_bench, 2u, "y");
        CHECK_EQ_U64(test, stop_bench.wants, 1u);
    }
}

static void t_notice_send_an_old_answer_does_not_stop_a_new_choice(ctest_t *test) {
    static const int64_t chats[] = {-1001234567890, -1009876543210};
    for (size_t index = 0; index < sizeof chats / sizeof chats[0]; index++) {
        stop_flight(1u);
        send_bench_set(&stop_bench, SEND_BENCH_CHAT, 0u);
        send_bench_set(&stop_bench, chats[index], 1u);
        stop_answer(&stop_rows[1]);
        CHECK_EQ_U64(test, stop_bench.ends, 1u);
        CHECK_EQ_U64(test, stop_bench.ended.stopped, 0u);
        send_bench_wanted(&stop_bench, 2u, "y");
        CHECK_EQ_U64(test, stop_bench.wants, 2u);
    }
}

static void t_notice_send_a_person_who_switched_off_is_not_told_so(ctest_t *test) {
    stop_flight(1u);
    send_bench_set(&stop_bench, SEND_BENCH_CHAT, 0u);
    stop_answer(&stop_rows[2]);
    CHECK_EQ_U64(test, stop_bench.ended.why, CHANNELS_NOTICE_WHY_NOT_A_GROUP);
    CHECK_EQ_U64(test, stop_bench.ended.stopped, 0u);
}

CTEST_SUITE("notice_send_stop",
            {"stops_by_the_table", t_notice_send_stops_by_the_table},
            {"a_first_message_without_an_answer_stops", t_notice_send_a_first_message_without_an_answer_stops},
            {"without_a_key_every_message_stops", t_notice_send_without_a_key_every_message_stops},
            {"an_old_answer_does_not_stop_a_new_choice", t_notice_send_an_old_answer_does_not_stop_a_new_choice},
            {"a_person_who_switched_off_is_not_told_so", t_notice_send_a_person_who_switched_off_is_not_told_so})
