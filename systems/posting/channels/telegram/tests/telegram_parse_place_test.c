#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/telegram/tests/telegram_bench.h"

typedef struct place_row {
    const char *chat;
    const char *ref;
    const char *body;
    const char *remote;
    uint8_t outcome;
    uint8_t reserved[7];
} place_row;

static unsigned char place_scratch[TELEGRAM_PARSE_JSON_SCRATCH];

static const char place_one[] =
    "{\"ok\":true,\"result\":{\"message_id\":42,\"chat\":{\"id\":-1001,\"username\":\"Example_One\",\"type\":\"channel\"}}}";
static const char place_nameless[] = "{\"ok\":true,\"result\":{\"message_id\":42,\"chat\":{\"id\":-1001,\"type\":\"channel\"}}}";
static const char place_bare[] = "{\"ok\":true,\"result\":{\"message_id\":42}}";
static const char place_twice[] =
    "{\"ok\":true,\"result\":{\"message_id\":42,\"chat\":{\"id\":-1001,\"username\":\"example_one\",\"username\":\"example_two\"}}}";
static const char place_empty_name[] = "{\"ok\":true,\"result\":{\"message_id\":42,\"chat\":{\"id\":-1001,\"username\":null}}}";

static const place_row place_sends[] = {
    {.chat = "-1001", .body = place_one, .remote = "-1001:42", .outcome = OUTCALL_OUTCOME_OK},
    {.chat = "-1002", .body = place_one, .remote = "", .outcome = OUTCALL_OUTCOME_BAD_ANSWER},
    {.chat = "@example_one", .body = place_one, .remote = "-1001:42", .outcome = OUTCALL_OUTCOME_OK},
    {.chat = "@EXAMPLE_ONE", .body = place_one, .remote = "-1001:42", .outcome = OUTCALL_OUTCOME_OK},
    {.chat = "@example_two", .body = place_one, .remote = "", .outcome = OUTCALL_OUTCOME_BAD_ANSWER},
    {.chat = "@example_on", .body = place_one, .remote = "", .outcome = OUTCALL_OUTCOME_BAD_ANSWER},
    {.chat = "@example_one", .body = place_nameless, .remote = "-1001:42", .outcome = OUTCALL_OUTCOME_OK},
    {.chat = "@example_one", .body = place_empty_name, .remote = "-1001:42", .outcome = OUTCALL_OUTCOME_OK},
    {.chat = "-1001", .body = place_bare, .remote = "42", .outcome = OUTCALL_OUTCOME_OK},
    {.chat = "", .body = place_one, .remote = "-1001:42", .outcome = OUTCALL_OUTCOME_OK},
    {.chat = "@example_one", .body = place_twice, .remote = "", .outcome = OUTCALL_OUTCOME_BAD_ANSWER}
};

static const place_row place_edits[] = {
    {.chat = "-1001", .ref = "-1001:42", .body = place_one, .remote = "-1001:42", .outcome = OUTCALL_OUTCOME_OK},
    {.chat = "-1001", .ref = "-1001:43", .body = place_one, .remote = "", .outcome = OUTCALL_OUTCOME_BAD_ANSWER},
    {.chat = "-1001", .ref = "-1001:4", .body = place_one, .remote = "", .outcome = OUTCALL_OUTCOME_BAD_ANSWER},
    {.chat = "-1002", .ref = "-1002:42", .body = place_one, .remote = "", .outcome = OUTCALL_OUTCOME_BAD_ANSWER},
    {.chat = "@example_one", .ref = "-1001:42", .body = place_one, .remote = "-1001:42", .outcome = OUTCALL_OUTCOME_OK},
    {.chat = "@example_one", .ref = "-1002:42", .body = place_one, .remote = "", .outcome = OUTCALL_OUTCOME_BAD_ANSWER},
    {.chat = "-1001", .ref = "@example_one:42", .body = place_one, .remote = "-1001:42", .outcome = OUTCALL_OUTCOME_OK},
    {.chat = "-1001", .ref = "@example_two:42", .body = place_one, .remote = "", .outcome = OUTCALL_OUTCOME_BAD_ANSWER},
    {.chat = "-1002", .ref = "42", .body = place_one, .remote = "", .outcome = OUTCALL_OUTCOME_BAD_ANSWER},
    {.chat = "-1001", .ref = "42", .body = place_one, .remote = "-1001:42", .outcome = OUTCALL_OUTCOME_OK},
    {.chat = "-1001", .ref = "-1001:42", .body = place_bare, .remote = "-1001:42", .outcome = OUTCALL_OUTCOME_OK},
    {.chat = "-1001", .ref = "", .body = place_bare, .remote = "42", .outcome = OUTCALL_OUTCOME_OK}
};

static void place_check(ctest_t *test, const place_row *row, uint16_t operation) {
    outcall_answered event = tg_bench_make_answered(5u, 200u, 0u, 1u);
    telegram_ref ref = tg_bench_ref(row->ref != NULL ? row->ref : "");
    telegram_parse_input input = {.event = &event, .call_ref = &ref, .scratch = place_scratch, .scratch_cap = sizeof place_scratch,
                                  .body = core_str_from_cstr(row->body), .chat = core_str_from_cstr(row->chat), .operation = operation};
    static telegram_parsed parsed;
    channels_done_arg done;
    CHECK(test, telegram_parse_answer(&input, &parsed));
    CHECK_EQ_U64(test, parsed.result.outcome, row->outcome);
    memcpy(&done, parsed.result.done_arg, sizeof done);
    CHECK_EQ_U64(test, done.flags, CHANNELS_DONE_FLAG_EXCHANGED);
    CHECK(test, tg_bench_str_is((core_str_t){done.remote_id, done.remote_id_bytes}, row->remote));
}

static void t_place_send_answered_from_another_chat_is_unclear(ctest_t *test) {
    for (size_t index = 0; index < sizeof place_sends / sizeof place_sends[0]; index++) {
        place_check(test, &place_sends[index], CHANNELS_OP_SEND);
    }
}

static void t_place_edit_answered_for_another_message_is_unclear(ctest_t *test) {
    for (size_t index = 0; index < sizeof place_edits / sizeof place_edits[0]; index++) {
        place_check(test, &place_edits[index], CHANNELS_OP_EDIT);
    }
}

CTEST_SUITE("telegram_parse_place",
            {"send_answered_from_another_chat_is_unclear", t_place_send_answered_from_another_chat_is_unclear},
            {"edit_answered_for_another_message_is_unclear", t_place_edit_answered_for_another_message_is_unclear})
