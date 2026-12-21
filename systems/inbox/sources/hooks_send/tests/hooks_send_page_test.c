#include <string.h>

#include "ctest/ctest.h"
#include "lib/base/core/buf.h"
#include "lib/fmt/cred/cred.h"
#include "lib/fmt/sha256/sha256.h"
#include "systems/inbox/sources/hooks_send/tests/hooks_send_bench.h"

static const char hooks_send_page_prefix[] = "recipient=%7B%22id%22%3A%22";
static const char hooks_send_page_suffix[] = "%22%7D&messaging_type=RESPONSE&message=";
static hooks_send_req_parts hooks_send_page_parts;

static core_str_t hooks_send_page_lookup(const void *context, core_str_t name, bool taken) {
    (void)context;
    (void)name;
    (void)taken;
    return (core_str_t){NULL, 0};
}

static bool hooks_send_page_fill(core_str_t tpl, char *room, size_t cap, core_str_t *out_str) {
    static core_buf_t buf;
    static cred_filled filled;
    cred_source source = {.lookup = hooks_send_page_lookup, .identity = NULL};
    memset(&filled, 0, sizeof filled);
    if (!core_buf_init(&buf, room, cap)) return false;
    filled.out = &buf;
    filled.most = (uint32_t)cap;
    if (cred_fill(tpl, &source, &filled) != CRED_OK) return false;
    *out_str = core_buf_str(&buf);
    return true;
}

static const hooks_send_item *hooks_send_page_start(ctest_t *test, uint64_t seq,
                                                     sources_send_wanted_page *out_wanted) {
    sources_send_wanted_page wanted;
    const hooks_send_item *item;
    hooks_send_bench_make_page_wanted(0x21U, seq, 42U, &wanted);
    CHECK(test, hooks_send_bench_send_wanted_page(&wanted));
    item = hooks_send_find_reply(hooks_send_bench_book(), wanted.reply_id);
    CHECK(test, item != NULL);
    CHECK_EQ_U64(test, item->state, 2);
    if (out_wanted != NULL) *out_wanted = wanted;
    return item;
}

static bool hooks_send_page_last_result(outcall_result *out_res) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!hooks_send_bench_find_kind(SOURCES_OUTCALL_RESULT, 0U, &head, &payload)) return false;
    if (head.len < sizeof *out_res) return false;
    memcpy(out_res, payload, sizeof *out_res);
    return true;
}

static bool hooks_send_page_last_ended(sources_send_ended *out_end) {
    ev_head head;
    const unsigned char *payload = NULL;
    if (!hooks_send_bench_find_kind(SOURCES_SEND_ENDED, 0U, &head, &payload)) return false;
    if (head.len < sizeof *out_end) return false;
    memcpy(out_end, payload, sizeof *out_end);
    return true;
}

static bool hooks_send_page_finish(const hooks_send_item *item, const outcall_result *res) {
    hooks_send_done_arg done_arg;
    hooks_send_done_spec spec = {.call = item->call, .retry_s = res->retry_after_s,
                                 .status = res->http_status, .outcome = res->outcome,
                                 .done_arg = &done_arg};
    memcpy(&done_arg, res->done_arg, sizeof done_arg);
    return hooks_send_bench_done(&spec);
}

static void hooks_send_page_check_path_auth(ctest_t *test, const hooks_send_req_parts *parts) {
    static const char secret_name[] = "FACEBOOK_PAGE_TOKEN";
    static char room[CRED_PATH_MAX];
    core_str_t filled;
    bool found = false;
    CHECK(test, hooks_send_page_fill(parts->path, room, sizeof room, &filled));
    CHECK(test, core_str_eq(filled, core_str_from_cstr("/v21.0/me/messages")));
    CHECK_EQ_MEM(test, parts->method.ptr, parts->method.len, "POST", 4);
    CHECK_EQ_MEM(test, parts->host.ptr, parts->host.len, "graph.facebook.com", 18);
    CHECK_EQ_MEM(test, parts->content_type.ptr, parts->content_type.len,
                 "application/x-www-form-urlencoded", 33);
    for (size_t pos = 0U; pos + sizeof secret_name - 1U <= parts->auth.len; pos++) {
        if (memcmp(parts->auth.ptr + pos, secret_name, sizeof secret_name - 1U) == 0) found = true;
    }
    CHECK(test, found);
    CHECK_EQ_I64(test, cred_check(parts->auth), CRED_OK);
}

static void hooks_send_page_check_blobs(ctest_t *test, const hooks_send_req_parts *parts) {
    static char room[CRED_PATH_MAX];
    uint8_t expect_recipient[32];
    uint8_t expect_text[32];
    core_str_t filled;
    size_t prefix_len = strlen(hooks_send_page_prefix);
    size_t suffix_len = strlen(hooks_send_page_suffix);
    memset(expect_recipient, 0x41, 32);
    memset(expect_text, 0x61, 32);
    CHECK_EQ_U64(test, parts->fixed.to_blob, 1);
    CHECK_EQ_U64(test, parts->fixed.blob_count, 2);
    CHECK_EQ_U64(test, parts->fixed.blob_encoding[0], 3);
    CHECK_EQ_U64(test, parts->fixed.blob_encoding[1], 3);
    CHECK_EQ_U64(test, parts->fixed.blob_bytes[0], 10);
    CHECK_EQ_U64(test, parts->fixed.blob_bytes[1], 42);
    CHECK_EQ_MEM(test, parts->fixed.blob_hash, 32, expect_recipient, 32);
    CHECK_EQ_MEM(test, parts->fixed.blob_hash + 32, 32, expect_text, 32);
    CHECK_EQ_U64(test, parts->fixed.blob_place[0], 4U + prefix_len);
    CHECK_EQ_U64(test, parts->fixed.blob_place[1], 8U + prefix_len + suffix_len);
    CHECK_EQ_U64(test, parts->body.len, 8U + prefix_len + suffix_len);
    CHECK(test, hooks_send_page_fill((core_str_t){parts->body.ptr, parts->fixed.blob_place[0]},
                                     room, sizeof room, &filled));
    CHECK(test, core_str_eq(filled, core_str_from_cstr(hooks_send_page_prefix)));
    CHECK(test, hooks_send_page_fill(
                   (core_str_t){parts->body.ptr + parts->fixed.blob_place[0],
                                parts->body.len - parts->fixed.blob_place[0]},
                   room, sizeof room, &filled));
    CHECK(test, core_str_eq(filled, core_str_from_cstr(hooks_send_page_suffix)));
}

static void t_hooks_send_page_request_shape_pinned(ctest_t *test) {
    ev_head head;
    const unsigned char *payload = NULL;
    const hooks_send_item *item;
    CHECK(test, hooks_send_bench_open());
    item = hooks_send_page_start(test, 7U, NULL);
    CHECK(test, hooks_send_bench_go_for(item));
    CHECK(test, hooks_send_bench_find_kind(SOURCES_OUTCALL_REQUEST_BLOBS, 0U, &head, &payload));
    CHECK(test, hooks_send_bench_unpack_req(payload, head.len, &hooks_send_page_parts));
    hooks_send_page_check_path_auth(test, &hooks_send_page_parts);
    hooks_send_page_check_blobs(test, &hooks_send_page_parts);
}

static void t_hooks_send_page_message_answer_emits_sent(ctest_t *test) {
    const hooks_send_item *item;
    outcall_result res;
    sources_send_ended ended;
    uint8_t expect_hash[32];
    CHECK(test, hooks_send_bench_open());
    item = hooks_send_page_start(test, 9U, NULL);
    CHECK(test, hooks_send_bench_go_for(item));
    item = hooks_send_find_reply(hooks_send_bench_book(), item->reply_id);
    CHECK(test, hooks_send_bench_answer_inline(
                   200, "{\"recipient_id\":\"r_fake_1\",\"message_id\":\"m_reply_7001\"}", 0U, item->go_seq));
    CHECK(test, hooks_send_page_last_result(&res));
    CHECK_EQ_U64(test, res.outcome, OUTCALL_OUTCOME_OK);
    CHECK(test, hooks_send_bench_all_outputs_lack("m_reply_7001"));
    CHECK(test, hooks_send_bench_all_outputs_lack("r_fake_1"));
    CHECK(test, hooks_send_page_finish(item, &res));
    CHECK(test, hooks_send_page_last_ended(&ended));
    CHECK_EQ_U64(test, ended.outcome, 1);
    CHECK(test, sha256_of("fb:sent:m_reply_7001", 20, expect_hash));
    CHECK_EQ_MEM(test, ended.far_id_hash, 32, expect_hash, 32);
}

static void t_hooks_send_page_id_only_answer_ends_unknown(ctest_t *test) {
    const hooks_send_item *item;
    outcall_result res;
    sources_send_ended ended;
    CHECK(test, hooks_send_bench_open());
    item = hooks_send_page_start(test, 11U, NULL);
    CHECK(test, hooks_send_bench_go_for(item));
    item = hooks_send_find_reply(hooks_send_bench_book(), item->reply_id);
    CHECK(test, hooks_send_bench_answer_inline(200, "{\"id\":\"fb_reply_7001\"}", 0U, item->go_seq));
    CHECK(test, hooks_send_page_last_result(&res));
    CHECK_EQ_U64(test, res.outcome, OUTCALL_OUTCOME_BAD_ANSWER);
    CHECK(test, hooks_send_page_finish(item, &res));
    CHECK(test, hooks_send_page_last_ended(&ended));
    CHECK_EQ_U64(test, ended.outcome, 3);
}

static void hooks_send_page_check_go_closed(ctest_t *test, int64_t when_us, uint32_t want_requests) {
    const hooks_send_item *item;
    outcall_result res;
    sources_send_ended ended;
    sources_send_wanted_page wanted;
    CHECK(test, hooks_send_bench_open());
    item = hooks_send_page_start(test, 13U, &wanted);
    CHECK(test, hooks_send_bench_go_for_at(item, when_us));
    CHECK_EQ_U64(test, hooks_send_bench_count_kind(SOURCES_OUTCALL_REQUEST_BLOBS), want_requests);
    if (want_requests != 0U) return;
    CHECK(test, hooks_send_page_last_result(&res));
    CHECK_EQ_U64(test, res.outcome, OUTCALL_OUTCOME_REFUSED);
    item = hooks_send_find_reply(hooks_send_bench_book(), wanted.reply_id);
    CHECK(test, hooks_send_page_finish(item, &res));
    CHECK(test, hooks_send_page_last_ended(&ended));
    CHECK_EQ_U64(test, ended.outcome, 2);
    CHECK_EQ_U64(test, ended.reason, 4);
}

static void t_hooks_send_page_last_second_sends_and_after_close_not_sent(ctest_t *test) {
    int64_t base_us = (int64_t)HOOKS_SEND_BENCH_BASE_S * 1000000LL;
    hooks_send_page_check_go_closed(test, base_us + 3599LL * 1000000LL, 1U);
    hooks_send_page_check_go_closed(test, base_us + 3600LL * 1000000LL, 0U);
}

CTEST_SUITE("hooks_send_page",
            {"request_shape_pinned", t_hooks_send_page_request_shape_pinned},
            {"message_answer_emits_sent", t_hooks_send_page_message_answer_emits_sent},
            {"id_only_answer_ends_unknown", t_hooks_send_page_id_only_answer_ends_unknown},
            {"last_second_sends_and_after_close_not_sent",
             t_hooks_send_page_last_second_sends_and_after_close_not_sent})
