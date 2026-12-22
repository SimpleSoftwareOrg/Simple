#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/sources/hooks_send/tests/hooks_send_bench.h"

static bool hooks_send_message_json_refusal_last_result(outcall_result *out_res) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!hooks_send_bench_find_kind(SOURCES_OUTCALL_RESULT, 0U, &head, &payload)) return false;
    if (head.len < sizeof *out_res) return false;
    memcpy(out_res, payload, sizeof *out_res);
    return true;
}

static bool hooks_send_message_json_refusal_last_ended(sources_send_ended *out_end) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!hooks_send_bench_find_kind(SOURCES_SEND_ENDED, 0U, &head, &payload)) return false;
    if (head.len < sizeof *out_end) return false;
    memcpy(out_end, payload, sizeof *out_end);
    return true;
}

static bool hooks_send_message_json_refusal_finish_from_res(const hooks_send_item *item,
                                                           const outcall_result *res) {
    hooks_send_done_arg done_arg;
    hooks_send_done_spec spec = {.call = item->call, .retry_s = res->retry_after_s,
                                 .status = res->http_status, .outcome = res->outcome,
                                 .done_arg = &done_arg};
    memcpy(&done_arg, res->done_arg, sizeof done_arg);
    return hooks_send_bench_done(&spec);
}

static bool hooks_send_message_json_refusal_zero_hash(const uint8_t *bytes) {
    for (uint32_t index = 0U; index < SOURCES_HASH_BYTES; index++) {
        if (bytes[index] != 0U) return false;
    }
    return true;
}

static const hooks_send_item *hooks_send_message_json_refusal_start(ctest_t *test, uint8_t tag,
                                                                    uint64_t seq) {
    sources_send_wanted_page wanted;
    const hooks_send_item *item;
    hooks_send_bench_make_page_wanted(tag, seq, 42U, &wanted);
    CHECK(test, hooks_send_bench_send_wanted_page(&wanted));
    item = hooks_send_find_reply(hooks_send_bench_book(), wanted.reply_id);
    CHECK(test, item != NULL);
    CHECK(test, hooks_send_bench_go_for(item));
    return hooks_send_find_reply(hooks_send_bench_book(), item->reply_id);
}

static void hooks_send_message_json_refusal_message(ctest_t *test, const char *json) {
    const hooks_send_item *item;
    outcall_result result;
    sources_send_ended ended;
    CHECK(test, hooks_send_bench_open());
    item = hooks_send_message_json_refusal_start(test, 0x32U, 11U);
    CHECK(test, item != NULL);
    CHECK(test, hooks_send_bench_answer_inline(200U, json, 0U, item->go_seq));
    CHECK(test, hooks_send_message_json_refusal_last_result(&result));
    CHECK_EQ_U64(test, result.outcome, 4);
    CHECK(test, hooks_send_message_json_refusal_zero_hash(result.done_arg));
    CHECK(test, hooks_send_message_json_refusal_finish_from_res(item, &result));
    CHECK(test, hooks_send_message_json_refusal_last_ended(&ended));
    CHECK_EQ_U64(test, ended.outcome, 3);
    CHECK_EQ_U64(test, ended.reason, 4);
    CHECK_EQ_U64(test, hooks_send_pending_count(hooks_send_bench_book()), 0);
    CHECK_EQ_U64(test, hooks_send_bench_count_kind(SOURCES_OUTCALL_WANT), 0);
}

static bool hooks_send_message_json_refusal_long_string(char *out, size_t cap, const char *key,
                                                        uint32_t count) {
    size_t key_len = strlen(key);
    size_t place = 0U;
    if (key_len + (size_t)count + 8U > cap) return false;
    out[place] = '{';
    place += 1U;
    out[place] = '"';
    place += 1U;
    memcpy(out + place, key, key_len);
    place += key_len;
    memcpy(out + place, "\":\"", 3U);
    place += 3U;
    memset(out + place, 'a', count);
    place += (size_t)count;
    memcpy(out + place, "\"}", 3U);
    return true;
}

static void t_hooks_send_message_json_refusal_not_string(ctest_t *test) {
    hooks_send_message_json_refusal_message(test, "{\"message_id\":1}");
}

static void t_hooks_send_message_json_refusal_overlong(ctest_t *test) {
    static char body[1200];
    CHECK(test, hooks_send_message_json_refusal_long_string(body, sizeof body, "message_id", 1025U));
    hooks_send_message_json_refusal_message(test, body);
}

static void t_hooks_send_message_json_refusal_duplicate(ctest_t *test) {
    hooks_send_message_json_refusal_message(test,
                                            "{\"message_id\":\"fake_a\",\"message_id\":\"fake_b\"}");
}

static void t_hooks_send_message_json_refusal_over_128(ctest_t *test) {
    static char body[256];
    CHECK(test, hooks_send_message_json_refusal_long_string(body, sizeof body, "message_id", 129U));
    hooks_send_message_json_refusal_message(test, body);
}

static void t_hooks_send_message_json_refusal_empty(ctest_t *test) {
    hooks_send_message_json_refusal_message(test, "{\"message_id\":\"\"}");
}

static void t_hooks_send_message_json_refusal_dot(ctest_t *test) {
    hooks_send_message_json_refusal_message(test, "{\"message_id\":\".\"}");
}

static void t_hooks_send_message_json_refusal_dotdot(ctest_t *test) {
    hooks_send_message_json_refusal_message(test, "{\"message_id\":\"..\"}");
}

static void t_hooks_send_message_json_refusal_invalid_char(ctest_t *test) {
    hooks_send_message_json_refusal_message(test, "{\"message_id\":\"bad/id\"}");
}

CTEST_SUITE("hooks_send_message_json_refusal",
            {"not_string", t_hooks_send_message_json_refusal_not_string},
            {"overlong", t_hooks_send_message_json_refusal_overlong},
            {"duplicate", t_hooks_send_message_json_refusal_duplicate},
            {"over_128", t_hooks_send_message_json_refusal_over_128},
            {"empty", t_hooks_send_message_json_refusal_empty},
            {"dot", t_hooks_send_message_json_refusal_dot},
            {"dotdot", t_hooks_send_message_json_refusal_dotdot},
            {"invalid_char", t_hooks_send_message_json_refusal_invalid_char})
