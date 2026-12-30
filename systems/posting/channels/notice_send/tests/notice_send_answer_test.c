#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/notice_send/tests/notice_send_bench.h"

enum { ANSWER_NO_SECRET = 6, ANSWER_AGAIN = 9 };

typedef struct answer_row {
    const char *name;
    const char *body;
    uint16_t status;
    uint8_t outcome;
    uint8_t exchanged;
    uint8_t result;
    uint8_t why;
} answer_row;

static notice_send_bench answer_bench;

static const char ANSWER_OK[] = "{\"ok\":true,\"result\":{\"message_id\":7,\"chat\":{\"id\":-1001234567890,\"type\":\"supergroup\"},\"text\":\"x\"}}";

static const answer_row answer_rows[] = {
    {"arrived", ANSWER_OK, 200, 0, 1, CHANNELS_NOTICE_ARRIVED, CHANNELS_NOTICE_WHY_NONE},
    {"a small group", "{\"ok\":true,\"result\":{\"message_id\":7,\"chat\":{\"id\":-1001234567890,\"type\":\"group\"}}}", 200, 0, 1,
     CHANNELS_NOTICE_ARRIVED, CHANNELS_NOTICE_WHY_NONE},
    {"a channel", "{\"ok\":true,\"result\":{\"message_id\":7,\"chat\":{\"id\":-1001234567890,\"type\":\"channel\"}}}", 200, 0, 1,
     CHANNELS_NOTICE_UNSURE, CHANNELS_NOTICE_WHY_NOT_A_GROUP},
    {"one person", "{\"ok\":true,\"result\":{\"message_id\":7,\"chat\":{\"id\":-1001234567890,\"type\":\"private\"}}}", 200, 0, 1,
     CHANNELS_NOTICE_UNSURE, CHANNELS_NOTICE_WHY_NOT_A_GROUP},
    {"no type", "{\"ok\":true,\"result\":{\"message_id\":7,\"chat\":{\"id\":-1001234567890}}}", 200, 0, 1,
     CHANNELS_NOTICE_UNSURE, CHANNELS_NOTICE_WHY_NOT_A_GROUP},
    {"a public group", "{\"ok\":true,\"result\":{\"message_id\":7,\"chat\":{\"id\":-1001234567890,\"type\":\"supergroup\","
     "\"username\":\"winter_ball\"}}}", 200, 0, 1, CHANNELS_NOTICE_UNSURE, CHANNELS_NOTICE_WHY_NOT_A_GROUP},
    {"another chat", "{\"ok\":true,\"result\":{\"message_id\":7,\"chat\":{\"id\":-1009999999999}}}", 200, 0, 1,
     CHANNELS_NOTICE_UNSURE, CHANNELS_NOTICE_WHY_OTHER_CHAT},
    {"no chat", "{\"ok\":true,\"result\":{\"message_id\":7}}", 200, 0, 1, CHANNELS_NOTICE_UNSURE, CHANNELS_NOTICE_WHY_OTHER_CHAT},
    {"chat as words", "{\"ok\":true,\"result\":{\"message_id\":7,\"chat\":{\"id\":\"-1001234567890\"}}}", 200, 0, 1,
     CHANNELS_NOTICE_UNSURE, CHANNELS_NOTICE_WHY_OTHER_CHAT},
    {"no message number", "{\"ok\":true,\"result\":{\"chat\":{\"id\":-1001234567890}}}", 200, 0, 1,
     CHANNELS_NOTICE_UNSURE, CHANNELS_NOTICE_WHY_UNREADABLE},
    {"ok alone", "{\"ok\":true}", 200, 0, 1, CHANNELS_NOTICE_UNSURE, CHANNELS_NOTICE_WHY_UNREADABLE},
    {"half an answer", "{\"ok\":true,\"result\":{\"mess", 200, 0, 1, CHANNELS_NOTICE_UNSURE, CHANNELS_NOTICE_WHY_UNREADABLE},
    {"a web page", "<html>hello</html>", 200, 0, 1, CHANNELS_NOTICE_UNSURE, CHANNELS_NOTICE_WHY_UNREADABLE},
    {"empty", "", 200, 0, 1, CHANNELS_NOTICE_UNSURE, CHANNELS_NOTICE_WHY_UNREADABLE},
    {"sent on 301", "", 301, 0, 1, CHANNELS_NOTICE_UNSURE, CHANNELS_NOTICE_WHY_UNREADABLE},
    {"sent on 302", "{\"ok\":false,\"error_code\":302}", 302, 0, 1, CHANNELS_NOTICE_UNSURE, CHANNELS_NOTICE_WHY_UNREADABLE},
    {"sent on 307", ANSWER_OK, 307, 0, 1, CHANNELS_NOTICE_UNSURE, CHANNELS_NOTICE_WHY_UNREADABLE},
    {"sent on 308", "<html>moved</html>", 308, 0, 1, CHANNELS_NOTICE_UNSURE, CHANNELS_NOTICE_WHY_UNREADABLE},
    {"no such chat", "{\"ok\":false,\"error_code\":400,\"description\":\"Bad Request: chat not found\"}", 400, 0, 1,
     CHANNELS_NOTICE_NOT_SENT, CHANNELS_NOTICE_WHY_CHAT},
    {"chat got a new number", "{\"ok\":false,\"error_code\":400,\"description\":\"group chat was upgraded to a supergroup chat\","
     "\"parameters\":{\"migrate_to_chat_id\":-1009999999999}}", 400, 0, 1, CHANNELS_NOTICE_NOT_SENT, CHANNELS_NOTICE_WHY_MOVED},
    {"bot removed", "{\"ok\":false,\"error_code\":403,\"description\":\"Forbidden: bot was kicked\"}", 403, 0, 1,
     CHANNELS_NOTICE_NOT_SENT, CHANNELS_NOTICE_WHY_CHAT},
    {"key refused", "{\"ok\":false,\"error_code\":401,\"description\":\"Unauthorized\"}", 401, 0, 1,
     CHANNELS_NOTICE_NOT_SENT, CHANNELS_NOTICE_WHY_KEY},
    {"no such bot", "{\"ok\":false,\"error_code\":404,\"description\":\"Not Found\"}", 404, 0, 1,
     CHANNELS_NOTICE_NOT_SENT, CHANNELS_NOTICE_WHY_KEY},
    {"too many", "{\"ok\":false,\"error_code\":429,\"parameters\":{\"retry_after\":30}}", 429, 0, 1,
     CHANNELS_NOTICE_NOT_SENT, CHANNELS_NOTICE_WHY_TOO_MANY},
    {"too large", "{\"ok\":false,\"error_code\":413}", 413, 0, 1, CHANNELS_NOTICE_NOT_SENT, CHANNELS_NOTICE_WHY_REFUSED},
    {"a refusal of someone in between", "<html>403</html>", 403, 0, 1, CHANNELS_NOTICE_UNSURE, CHANNELS_NOTICE_WHY_UNREADABLE},
    {"a refusal that says ok", ANSWER_OK, 400, 0, 1, CHANNELS_NOTICE_UNSURE, CHANNELS_NOTICE_WHY_UNREADABLE},
    {"a refusal with 200", "{\"ok\":false,\"error_code\":400}", 200, 0, 1, CHANNELS_NOTICE_UNSURE, CHANNELS_NOTICE_WHY_UNREADABLE},
    {"far side broke", "{\"ok\":false,\"error_code\":500}", 500, 0, 1, CHANNELS_NOTICE_UNSURE, CHANNELS_NOTICE_WHY_NO_ANSWER},
    {"gateway", "<html>502</html>", 502, 0, 1, CHANNELS_NOTICE_UNSURE, CHANNELS_NOTICE_WHY_NO_ANSWER},
    {"never reached", NULL, 0, OUTCALL_OUTCOME_UNREACHABLE, 0, CHANNELS_NOTICE_NOT_SENT, CHANNELS_NOTICE_WHY_NOT_REACHED},
    {"cut off on the way", NULL, 0, OUTCALL_OUTCOME_UNREACHABLE, 1, CHANNELS_NOTICE_UNSURE, CHANNELS_NOTICE_WHY_NO_ANSWER},
    {"answer lost", NULL, 0, OUTCALL_OUTCOME_TIMEOUT, 1, CHANNELS_NOTICE_UNSURE, CHANNELS_NOTICE_WHY_NO_ANSWER},
    {"too slow to connect", NULL, 0, OUTCALL_OUTCOME_TIMEOUT, 0, CHANNELS_NOTICE_NOT_SENT, CHANNELS_NOTICE_WHY_NOT_REACHED},
    {"no key", NULL, 0, ANSWER_NO_SECRET, 0, CHANNELS_NOTICE_NOT_SENT, CHANNELS_NOTICE_WHY_NO_KEY},
    {"key store locked", NULL, 0, OUTCALL_DRIVER_KEY_LOCKED, 0, CHANNELS_NOTICE_NOT_SENT, CHANNELS_NOTICE_WHY_KEY_WAITS},
    {"key store away", NULL, 0, OUTCALL_DRIVER_KEY_AWAY, 0, CHANNELS_NOTICE_NOT_SENT, CHANNELS_NOTICE_WHY_KEY_WAITS},
    {"asked again after a restart", NULL, 0, ANSWER_AGAIN, 0, CHANNELS_NOTICE_UNSURE, CHANNELS_NOTICE_WHY_NO_ANSWER},
};

static void answer_check(ctest_t *test, const answer_row *row) {
    const outcall_answered event = {.status = row->status, .outcome = row->outcome, .exchanged = row->exchanged};
    bool fits;
    send_bench_flight(&answer_bench);
    send_bench_answer(&answer_bench, &event, row->body);
    send_bench_done(&answer_bench, answer_bench.result.outcome);
    fits = answer_bench.results == 1u && answer_bench.ends == 1u && answer_bench.requests == 1u && answer_bench.wants == 1u;
    CHECK_EQ_STR(test, fits ? "one answer" : row->name, "one answer");
    fits = answer_bench.ended.result == row->result && answer_bench.ended.why == row->why;
    CHECK_EQ_STR(test, fits ? "as in the table" : row->name, "as in the table");
    CHECK_EQ_U64(test, answer_bench.ended.http_status, row->status);
    CHECK_EQ_U64(test, answer_bench.ended.number, 1u);
}

static void t_notice_send_every_answer_has_its_meaning(ctest_t *test) {
    for (size_t index = 0; index < sizeof answer_rows / sizeof answer_rows[0]; index++) answer_check(test, &answer_rows[index]);
}

static void t_notice_send_asks_for_one_try_only(ctest_t *test) {
    send_bench_flight(&answer_bench);
    CHECK_EQ_U64(test, answer_bench.want.attempts_max, 1u);
    CHECK_EQ_U64(test, answer_bench.want.service, CHANNELS_SERVICE_NOTICE);
    CHECK_EQ_U64(test, answer_bench.want.operation, CHANNELS_OP_NOTICE);
}

static void t_notice_send_an_end_without_an_answer(ctest_t *test) {
    static const uint8_t lost[] = {OUTCALL_OUTCOME_UNKNOWN, OUTCALL_OUTCOME_LOST};
    for (size_t index = 0; index < sizeof lost; index++) {
        send_bench_flight(&answer_bench);
        send_bench_done(&answer_bench, lost[index]);
        CHECK_EQ_U64(test, answer_bench.ended.result, CHANNELS_NOTICE_UNSURE);
        CHECK_EQ_U64(test, answer_bench.ended.why, CHANNELS_NOTICE_WHY_NO_ANSWER);
    }
    send_bench_flight(&answer_bench);
    answer_bench.want.operation = CHANNELS_OP_SEND;
    send_bench_done(&answer_bench, OUTCALL_OUTCOME_UNKNOWN);
    CHECK_EQ_U64(test, answer_bench.ends, 0u);
}

static void t_notice_send_no_place_in_the_queue_is_not_sent(ctest_t *test) {
    outcall_done done = {.call = 4u, .service = CHANNELS_SERVICE_NOTICE, .operation = CHANNELS_OP_NOTICE,
                         .outcome = OUTCALL_OUTCOME_LIMITED};
    channels_notice_ended ended = notice_send_ended_of(&done);
    CHECK_EQ_U64(test, ended.result, CHANNELS_NOTICE_NOT_SENT);
    CHECK_EQ_U64(test, ended.why, CHANNELS_NOTICE_WHY_BUSY);
    CHECK_EQ_U64(test, ended.number, 4u);
    done.attempts = 1u;
    ended = notice_send_ended_of(&done);
    CHECK_EQ_U64(test, ended.result, CHANNELS_NOTICE_UNSURE);
}

static void t_notice_send_an_answer_to_another_call_is_not_ours(ctest_t *test) {
    const outcall_answered event = {.go_seq = UINT64_C(987654), .status = 200, .exchanged = 1u};
    send_bench_flight(&answer_bench);
    send_bench_answer(&answer_bench, &event, ANSWER_OK);
    CHECK_EQ_U64(test, answer_bench.results, 0u);
}

CTEST_SUITE("notice_send_answer",
            {"every_answer_has_its_meaning", t_notice_send_every_answer_has_its_meaning},
            {"asks_for_one_try_only", t_notice_send_asks_for_one_try_only},
            {"an_end_without_an_answer", t_notice_send_an_end_without_an_answer},
            {"no_place_in_the_queue_is_not_sent", t_notice_send_no_place_in_the_queue_is_not_sent},
            {"an_answer_to_another_call_is_not_ours", t_notice_send_an_answer_to_another_call_is_not_ours})
