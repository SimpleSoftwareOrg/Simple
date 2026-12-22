#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/sources/hooks_send/tests/hooks_send_bench.h"

static bool hooks_send_json_refusal_last_result(outcall_result *out_res) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!hooks_send_bench_find_kind(SOURCES_OUTCALL_RESULT, 0U, &head, &payload)) return false;
    if (head.len < sizeof *out_res) return false;
    memcpy(out_res, payload, sizeof *out_res);
    return true;
}

static bool hooks_send_json_refusal_last_ended(sources_send_ended *out_end) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!hooks_send_bench_find_kind(SOURCES_SEND_ENDED, 0U, &head, &payload)) return false;
    if (head.len < sizeof *out_end) return false;
    memcpy(out_end, payload, sizeof *out_end);
    return true;
}

static bool hooks_send_json_refusal_finish_from_res(const hooks_send_item *item,
                                                    const outcall_result *res) {
    hooks_send_done_arg done_arg;
    hooks_send_done_spec spec = {.call = item->call, .retry_s = res->retry_after_s,
                                 .status = res->http_status, .outcome = res->outcome,
                                 .done_arg = &done_arg};
    memcpy(&done_arg, res->done_arg, sizeof done_arg);
    return hooks_send_bench_done(&spec);
}

static bool hooks_send_json_refusal_zero_hash(const uint8_t *bytes) {
    for (uint32_t index = 0U; index < SOURCES_HASH_BYTES; index++) {
        if (bytes[index] != 0U) return false;
    }
    return true;
}

static const hooks_send_item *hooks_send_json_refusal_start_comment(ctest_t *test, uint8_t tag,
                                                                     uint64_t seq) {
    sources_send_wanted wanted;
    const hooks_send_item *item;
    hooks_send_bench_make_wanted(tag, seq, 42U, &wanted);
    CHECK(test, hooks_send_bench_send_wanted_long(&wanted));
    item = hooks_send_find_reply(hooks_send_bench_book(), wanted.reply_id);
    CHECK(test, item != NULL);
    CHECK(test, hooks_send_bench_go_for(item));
    return hooks_send_find_reply(hooks_send_bench_book(), item->reply_id);
}

static void hooks_send_json_refusal_comment(ctest_t *test, const char *json) {
    const hooks_send_item *item;
    outcall_result result;
    sources_send_ended ended;
    CHECK(test, hooks_send_bench_open());
    item = hooks_send_json_refusal_start_comment(test, 0x31U, 10U);
    CHECK(test, item != NULL);
    CHECK(test, hooks_send_bench_answer_inline(200U, json, 0U, item->go_seq));
    CHECK(test, hooks_send_json_refusal_last_result(&result));
    CHECK_EQ_U64(test, result.outcome, 4);
    CHECK(test, hooks_send_json_refusal_zero_hash(result.done_arg));
    CHECK(test, hooks_send_json_refusal_finish_from_res(item, &result));
    CHECK(test, hooks_send_json_refusal_last_ended(&ended));
    CHECK_EQ_U64(test, ended.outcome, 3);
    CHECK_EQ_U64(test, ended.reason, 4);
    CHECK_EQ_U64(test, hooks_send_pending_count(hooks_send_bench_book()), 0);
    CHECK_EQ_U64(test, hooks_send_bench_count_kind(SOURCES_OUTCALL_WANT), 0);
}

static bool hooks_send_json_refusal_long_string(char *out, size_t cap, const char *key,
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

static bool hooks_send_json_refusal_long_code(char *out, size_t cap, uint32_t count) {
    static const char prefix[] = "{\"error\":{\"code\":";
    static const char suffix[] = "}}";
    size_t prefix_len = sizeof prefix - 1U;
    size_t suffix_len = sizeof suffix - 1U;
    if (prefix_len + (size_t)count + suffix_len + 1U > cap) return false;
    memcpy(out, prefix, prefix_len);
    memset(out + prefix_len, '1', count);
    memcpy(out + prefix_len + (size_t)count, suffix, suffix_len + 1U);
    return true;
}

static bool hooks_send_json_refusal_deep_object(char *out, size_t cap) {
    size_t place = 0U;
    uint32_t count;
    if (cap < 384U) return false;
    for (count = 1U; count < 64U; count++) {
        memcpy(out + place, "{\"x\":", 5U);
        place += 5U;
    }
    memcpy(out + place, "{}", 2U);
    place += 2U;
    for (count = 1U; count < 64U; count++) {
        out[place] = '}';
        place += 1U;
    }
    out[place] = '\0';
    return true;
}

static bool hooks_send_json_refusal_deep_array(char *out, size_t cap) {
    size_t place = 0U;
    uint32_t count;
    if (cap < 136U) return false;
    memcpy(out, "{\"x\":", 5U);
    place = 5U;
    for (count = 1U; count < 64U; count++) {
        out[place] = '[';
        place += 1U;
    }
    out[place] = '1';
    place += 1U;
    for (count = 1U; count < 64U; count++) {
        out[place] = ']';
        place += 1U;
    }
    out[place] = '}';
    place += 1U;
    out[place] = '\0';
    return true;
}

static void t_hooks_send_json_refusal_id_not_string(ctest_t *test) {
    hooks_send_json_refusal_comment(test, "{\"id\":1}");
}

static void t_hooks_send_json_refusal_id_overlong(ctest_t *test) {
    static char body[1200];
    CHECK(test, hooks_send_json_refusal_long_string(body, sizeof body, "id", 1025U));
    hooks_send_json_refusal_comment(test, body);
}

static void t_hooks_send_json_refusal_duplicate_id(ctest_t *test) {
    hooks_send_json_refusal_comment(test, "{\"id\":\"fake_a\",\"id\":\"fake_b\"}");
}

static void t_hooks_send_json_refusal_id_over_128(ctest_t *test) {
    static char body[256];
    CHECK(test, hooks_send_json_refusal_long_string(body, sizeof body, "id", 129U));
    hooks_send_json_refusal_comment(test, body);
}

static void t_hooks_send_json_refusal_id_empty(ctest_t *test) {
    hooks_send_json_refusal_comment(test, "{\"id\":\"\"}");
}

static void t_hooks_send_json_refusal_id_dot(ctest_t *test) {
    hooks_send_json_refusal_comment(test, "{\"id\":\".\"}");
}

static void t_hooks_send_json_refusal_id_dotdot(ctest_t *test) {
    hooks_send_json_refusal_comment(test, "{\"id\":\"..\"}");
}

static void t_hooks_send_json_refusal_id_object(ctest_t *test) {
    hooks_send_json_refusal_comment(test, "{\"id\":{}}");
}

static void t_hooks_send_json_refusal_id_array(ctest_t *test) {
    hooks_send_json_refusal_comment(test, "{\"id\":[]}");
}

static void t_hooks_send_json_refusal_code_not_number(ctest_t *test) {
    hooks_send_json_refusal_comment(test, "{\"error\":{\"code\":\"1\"}}");
}

static void t_hooks_send_json_refusal_code_negative(ctest_t *test) {
    hooks_send_json_refusal_comment(test, "{\"error\":{\"code\":-1}}");
}

static void t_hooks_send_json_refusal_code_over_10_digits(ctest_t *test) {
    hooks_send_json_refusal_comment(test, "{\"error\":{\"code\":12345678901}}");
}

static void t_hooks_send_json_refusal_code_u32_overflow(ctest_t *test) {
    hooks_send_json_refusal_comment(test, "{\"error\":{\"code\":9999999999}}");
}

static void t_hooks_send_json_refusal_code_over_999999(ctest_t *test) {
    hooks_send_json_refusal_comment(test, "{\"error\":{\"code\":1000000}}");
}

static void t_hooks_send_json_refusal_code_overlong(ctest_t *test) {
    static char body[1200];
    CHECK(test, hooks_send_json_refusal_long_code(body, sizeof body, 1025U));
    hooks_send_json_refusal_comment(test, body);
}

static void t_hooks_send_json_refusal_duplicate_code(ctest_t *test) {
    hooks_send_json_refusal_comment(test, "{\"error\":{\"code\":1,\"code\":2}}");
}

static void t_hooks_send_json_refusal_error_scalar(ctest_t *test) {
    hooks_send_json_refusal_comment(test, "{\"error\":\"fake\"}");
}

static void t_hooks_send_json_refusal_error_array(ctest_t *test) {
    hooks_send_json_refusal_comment(test, "{\"error\":[]}");
}

static void t_hooks_send_json_refusal_duplicate_error(ctest_t *test) {
    hooks_send_json_refusal_comment(test, "{\"error\":{},\"error\":{}}");
}

static void t_hooks_send_json_refusal_code_object(ctest_t *test) {
    hooks_send_json_refusal_comment(test, "{\"error\":{\"code\":{}}}");
}

static void t_hooks_send_json_refusal_root_scalar(ctest_t *test) {
    hooks_send_json_refusal_comment(test, "\"fake\"");
}

static void t_hooks_send_json_refusal_root_array(ctest_t *test) {
    hooks_send_json_refusal_comment(test, "[]");
}

static void t_hooks_send_json_refusal_object_depth_64(ctest_t *test) {
    static char body[512];
    CHECK(test, hooks_send_json_refusal_deep_object(body, sizeof body));
    hooks_send_json_refusal_comment(test, body);
}

static void t_hooks_send_json_refusal_array_depth_64(ctest_t *test) {
    static char body[256];
    CHECK(test, hooks_send_json_refusal_deep_array(body, sizeof body));
    hooks_send_json_refusal_comment(test, body);
}

CTEST_SUITE("hooks_send_json_refusal",
            {"id_not_string", t_hooks_send_json_refusal_id_not_string},
            {"id_overlong", t_hooks_send_json_refusal_id_overlong},
            {"duplicate_id", t_hooks_send_json_refusal_duplicate_id},
            {"id_over_128", t_hooks_send_json_refusal_id_over_128},
            {"id_empty", t_hooks_send_json_refusal_id_empty},
            {"id_dot", t_hooks_send_json_refusal_id_dot},
            {"id_dotdot", t_hooks_send_json_refusal_id_dotdot},
            {"id_object", t_hooks_send_json_refusal_id_object},
            {"id_array", t_hooks_send_json_refusal_id_array},
            {"code_not_number", t_hooks_send_json_refusal_code_not_number},
            {"code_negative", t_hooks_send_json_refusal_code_negative},
            {"code_over_10_digits", t_hooks_send_json_refusal_code_over_10_digits},
            {"code_u32_overflow", t_hooks_send_json_refusal_code_u32_overflow},
            {"code_over_999999", t_hooks_send_json_refusal_code_over_999999},
            {"code_overlong", t_hooks_send_json_refusal_code_overlong},
            {"duplicate_code", t_hooks_send_json_refusal_duplicate_code},
            {"error_scalar", t_hooks_send_json_refusal_error_scalar},
            {"error_array", t_hooks_send_json_refusal_error_array},
            {"duplicate_error", t_hooks_send_json_refusal_duplicate_error},
            {"code_object", t_hooks_send_json_refusal_code_object},
            {"root_scalar", t_hooks_send_json_refusal_root_scalar},
            {"root_array", t_hooks_send_json_refusal_root_array},
            {"object_depth_64", t_hooks_send_json_refusal_object_depth_64},
            {"array_depth_64", t_hooks_send_json_refusal_array_depth_64})
