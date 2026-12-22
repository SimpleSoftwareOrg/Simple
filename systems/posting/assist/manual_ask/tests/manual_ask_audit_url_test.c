#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "manual_ask_audit_helpers.h"

static manual_ask_bench manual_ask_audit_url_bench;
static char manual_ask_audit_url_args_buf[ASSIST_URL_MAX + 256];
static char manual_ask_audit_url_long[ASSIST_URL_MAX + 2];
static char manual_ask_audit_url_link[ASSIST_URL_MAX];
static const uint8_t manual_ask_audit_url_pub_dummy[ASSIST_ID_BYTES] = {
    1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u, 1u
};
static const manual_ask_audit_expect manual_ask_audit_url_bad_args = {
    .reply = "invalid_argument", .outcome = ASSIST_AUDIT_INVALID, .reason = MANUAL_ASK_REASON_BAD_ARGS
};
static const manual_ask_audit_expect manual_ask_audit_url_bad_url = {
    .reply = "invalid_url", .outcome = ASSIST_AUDIT_INVALID, .reason = MANUAL_ASK_REASON_BAD_URL
};

static const char *manual_ask_audit_url_args(const uint8_t pub_id[ASSIST_ID_BYTES], const char *url,
                                             const char *checked) {
    char hex[33];
    manual_ask_bench_hex(pub_id, ASSIST_ID_BYTES, hex);
    if (checked == NULL) {
        (void)snprintf(manual_ask_audit_url_args_buf, sizeof manual_ask_audit_url_args_buf,
                       "{\"pub_id\":\"%s\",\"url\":\"%s\"}", hex, url);
    } else {
        (void)snprintf(manual_ask_audit_url_args_buf, sizeof manual_ask_audit_url_args_buf,
                       "{\"pub_id\":\"%s\",\"url\":\"%s\",\"checklist_checked\":%s}", hex, url, checked);
    }
    return manual_ask_audit_url_args_buf;
}

static void manual_ask_audit_url_fill_long(size_t len) {
    static const char prefix[] = "https://board.example/";
    size_t prefix_len = sizeof prefix - 1u;
    memcpy(manual_ask_audit_url_long, prefix, prefix_len);
    memset(manual_ask_audit_url_long + prefix_len, 'a', len - prefix_len);
    manual_ask_audit_url_long[len] = '\0';
}

static bool manual_ask_audit_url_seed(uint8_t pub_id[ASSIST_ID_BYTES], uint8_t post_id[ASSIST_ID_BYTES]) {
    manual_ask_bench_pack_spec spec = {.num = 13u, .channel = 6u, .approved = 1u,
                                       .due_utc = 1800000300, .text = "Body", .site_name = "board"};
    return manual_ask_bench_seed_pack(&spec, pub_id, post_id);
}

static void manual_ask_audit_url_refuse(ctest_t *test, const char *args, const manual_ask_audit_expect *spec) {
    manual_ask_bench_call call = {.tool = 10u, .caller = CALL_CALLER_PERSON,
                                  .person = MANUAL_ASK_BENCH_EDITOR, .args = args};
    manual_ask_audit_helpers_check_refusal(test, &manual_ask_audit_url_bench, &call, spec);
}

static void manual_ask_audit_url_refuse_value(ctest_t *test, const char *url,
                                              const manual_ask_audit_expect *spec) {
    manual_ask_audit_url_refuse(test, manual_ask_audit_url_args(manual_ask_audit_url_pub_dummy, url, "true"), spec);
}

static void t_manual_ask_audit_posted_url_empty_refused(ctest_t *test) {
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_url_bench));
    manual_ask_audit_url_refuse_value(test, "", &manual_ask_audit_url_bad_args);
}

static void t_manual_ask_audit_posted_url_1_byte_refused(ctest_t *test) {
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_url_bench));
    manual_ask_audit_url_refuse_value(test, "x", &manual_ask_audit_url_bad_url);
}

static void t_manual_ask_audit_posted_url_512_accepted(ctest_t *test) {
    manual_ask_audit_expect spec = {.outputs = 3u, .outcome = ASSIST_AUDIT_ALLOWED, .reason = MANUAL_ASK_REASON_OK};
    uint8_t pub_id[ASSIST_ID_BYTES];
    uint8_t post_id[ASSIST_ID_BYTES];
    assist_manual_link_recorded link = {0};
    uint32_t url_len = 0u;
    manual_ask_bench_call call = {.tool = 10u, .caller = CALL_CALLER_PERSON, .person = MANUAL_ASK_BENCH_EDITOR};
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_url_bench));
    CHECK(test, manual_ask_audit_url_seed(pub_id, post_id));
    manual_ask_audit_url_fill_long(512u);
    call.args = manual_ask_audit_url_args(pub_id, manual_ask_audit_url_long, "true");
    manual_ask_audit_helpers_check_allowed(test, &manual_ask_audit_url_bench, &call, &spec);
    CHECK(test, manual_ask_bench_link(&manual_ask_audit_url_bench, &link, manual_ask_audit_url_link, &url_len));
    CHECK_EQ_U64(test, url_len, 512u);
    CHECK_EQ_MEM(test, manual_ask_audit_url_link, url_len, manual_ask_audit_url_long, 512u);
}

static void t_manual_ask_audit_posted_url_513_refused(ctest_t *test) {
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_url_bench));
    manual_ask_audit_url_fill_long(513u);
    manual_ask_audit_url_refuse_value(test, manual_ask_audit_url_long, &manual_ask_audit_url_bad_args);
}

static void t_manual_ask_audit_posted_url_http_refused(ctest_t *test) {
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_url_bench));
    manual_ask_audit_url_refuse_value(test, "http://board.example/p", &manual_ask_audit_url_bad_url);
}

static void t_manual_ask_audit_posted_url_empty_host_refused(ctest_t *test) {
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_url_bench));
    manual_ask_audit_url_refuse_value(test, "https://", &manual_ask_audit_url_bad_url);
}

static void t_manual_ask_audit_posted_url_empty_host_with_path_refused(ctest_t *test) {
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_url_bench));
    manual_ask_audit_url_refuse_value(test, "https:///board", &manual_ask_audit_url_bad_url);
}

static void t_manual_ask_audit_posted_url_space_refused(ctest_t *test) {
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_url_bench));
    manual_ask_audit_url_refuse_value(test, "https://board example/p", &manual_ask_audit_url_bad_url);
}

static void t_manual_ask_audit_posted_url_control_refused(ctest_t *test) {
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_url_bench));
    manual_ask_audit_url_refuse_value(test, "https://board.example/a\\u0001b", &manual_ask_audit_url_bad_url);
}

static void t_manual_ask_audit_posted_url_above_7e_refused(ctest_t *test) {
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_url_bench));
    manual_ask_audit_url_refuse_value(test, "https://board.example/a\\u007fb", &manual_ask_audit_url_bad_url);
}

static void t_manual_ask_audit_posted_url_userinfo_pinned_accepted(ctest_t *test) {
    manual_ask_audit_expect spec = {.outputs = 3u, .outcome = ASSIST_AUDIT_ALLOWED, .reason = MANUAL_ASK_REASON_OK};
    static const char url[] = "https://user@board.example/p";
    uint8_t pub_id[ASSIST_ID_BYTES];
    uint8_t post_id[ASSIST_ID_BYTES];
    assist_manual_link_recorded link = {0};
    uint32_t url_len = 0u;
    manual_ask_bench_call call = {.tool = 10u, .caller = CALL_CALLER_PERSON, .person = MANUAL_ASK_BENCH_EDITOR};
    CHECK(test, manual_ask_audit_open_editor(&manual_ask_audit_url_bench));
    CHECK(test, manual_ask_audit_url_seed(pub_id, post_id));
    call.args = manual_ask_audit_url_args(pub_id, url, "true");
    manual_ask_audit_helpers_check_allowed(test, &manual_ask_audit_url_bench, &call, &spec);
    CHECK(test, manual_ask_bench_link(&manual_ask_audit_url_bench, &link, manual_ask_audit_url_link, &url_len));
    CHECK_EQ_U64(test, url_len, sizeof url - 1u);
    CHECK_EQ_MEM(test, manual_ask_audit_url_link, url_len, url, sizeof url - 1u);
}

CTEST_SUITE("manual_ask_audit_url",
            {"posted_url_empty_refused", t_manual_ask_audit_posted_url_empty_refused},
            {"posted_url_1_byte_refused", t_manual_ask_audit_posted_url_1_byte_refused},
            {"posted_url_512_accepted", t_manual_ask_audit_posted_url_512_accepted},
            {"posted_url_513_refused", t_manual_ask_audit_posted_url_513_refused},
            {"posted_url_http_refused", t_manual_ask_audit_posted_url_http_refused},
            {"posted_url_empty_host_refused", t_manual_ask_audit_posted_url_empty_host_refused},
            {"posted_url_empty_host_with_path_refused", t_manual_ask_audit_posted_url_empty_host_with_path_refused},
            {"posted_url_space_refused", t_manual_ask_audit_posted_url_space_refused},
            {"posted_url_control_refused", t_manual_ask_audit_posted_url_control_refused},
            {"posted_url_above_7e_refused", t_manual_ask_audit_posted_url_above_7e_refused},
            {"posted_url_userinfo_pinned_accepted", t_manual_ask_audit_posted_url_userinfo_pinned_accepted})
