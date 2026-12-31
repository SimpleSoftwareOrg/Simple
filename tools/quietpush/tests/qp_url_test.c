#include <string.h>

#include "ctest/ctest.h"
#include "tools/quietpush/quietpush.h"

static qp_state url_state;
static char url_err[QP_TEXT_BYTES];
static char cfg_out[QP_CFG_BYTES];

typedef struct url_case {
    const char *raw;
    bool allowed;
    const char *scheme;
    const char *netloc;
    const char *target;
} url_case;

static void load_default_settings(ctest_t *test) {
    core_buf_t err;
    core_buf_start(&err, url_err, sizeof url_err);
    CHECK(test, qp_parse_settings(core_str_from_cstr("home /tmp/h\ncontact https://example.org\nline alarm\n"), &url_state, &err));
}

static void check_url_entry(ctest_t *test, const url_case *item) {
    qp_url parsed;
    bool allowed = qp_url_check(&url_state.settings, core_str_from_cstr(item->raw), &parsed, &url_state);
    CHECK_EQ_I64(test, allowed ? 1 : 0, item->allowed ? 1 : 0);
    if (!allowed || !item->allowed) return;
    CHECK(test, core_str_eq(parsed.scheme, core_str_from_cstr(item->scheme)));
    CHECK(test, core_str_eq(parsed.netloc, core_str_from_cstr(item->netloc)));
    CHECK(test, core_str_eq(parsed.target, core_str_from_cstr(item->target)));
}

static void test_known_services_and_forms(ctest_t *test) {
    static const url_case cases[] = {
        {"https://fcm.googleapis.com/fcm/send/abc", true, "https", "fcm.googleapis.com", "/fcm/send/abc"},
        {"https://updates.push.services.mozilla.com/wpush/v2/xyz", true, "https", "updates.push.services.mozilla.com", "/wpush/v2/xyz"},
        {"https://web.push.apple.com/box", true, "https", "web.push.apple.com", "/box"},
        {"https://db5p.notify.windows.com/w/?token=1#frag", true, "https", "db5p.notify.windows.com", "/w/?token=1"},
        {"HTTPS://FCM.GOOGLEAPIS.COM/box/[a]/{b}", true, "https", "fcm.googleapis.com", "/box/[a]/{b}"},
        {"https://fcm.googleapis.com", true, "https", "fcm.googleapis.com", "/"},
        {"https://fcmxgoogleapis.com/box", false, NULL, NULL, NULL},
        {"https://push.apple.com.evil.example/box", false, NULL, NULL, NULL},
        {"https://a.b.push.apple.com/box", false, NULL, NULL, NULL},
        {"https://fcm.googleapis.com:81/secret", false, NULL, NULL, NULL},
        {"https://fcm.googleapis.com:0/secret", false, NULL, NULL, NULL},
        {"http://fcm.googleapis.com/secret", false, NULL, NULL, NULL},
        {"https://user:pass@fcm.googleapis.com/secret", false, NULL, NULL, NULL},
        {"https://fcm.googleapis.com\\x2f@evil.example/secret", false, NULL, NULL, NULL},
        {"https://aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa.push.apple.com/box", true, "https",
         "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa.push.apple.com", "/box"},
        {"https://aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa.push.apple.com/box", false, NULL, NULL, NULL},
        {"http://[", false, NULL, NULL, NULL}
    };
    size_t idx;
    load_default_settings(test);
    for (idx = 0; idx < sizeof cases / sizeof cases[0]; idx += 1) check_url_entry(test, &cases[idx]);
}

static void test_local_url_forms(ctest_t *test) {
    core_buf_t err;
    qp_url parsed;
    core_buf_start(&err, url_err, sizeof url_err);
    CHECK(test, qp_parse_settings(core_str_from_cstr("home /tmp/h\ncontact https://example.org\nline alarm\nhost 127[.]0[.]0[.]1\n"), &url_state, &err));
    CHECK(test, qp_url_check(&url_state.settings, core_str_from_cstr("http://127.0.0.1/box"), &parsed, &url_state));
    CHECK(test, core_str_eq(parsed.netloc, core_str_from_cstr("127.0.0.1")));
    CHECK(test, parsed.is_test);
    CHECK(test, qp_url_check(&url_state.settings, core_str_from_cstr("HTTP://127.0.0.1:12345/box"), &parsed, &url_state));
    CHECK(test, core_str_eq(parsed.netloc, core_str_from_cstr("127.0.0.1:12345")));
    CHECK(test, !qp_url_check(&url_state.settings, core_str_from_cstr("https://127.0.0.1:12345/box"), &parsed, &url_state));
    CHECK(test, !qp_url_check(&url_state.settings, core_str_from_cstr("http://user:pass@127.0.0.1:12345/box"), &parsed, &url_state));
}

static void test_phone_json_and_curl_cfg(ctest_t *test) {
    core_arena_t arena;
    core_str_t endpoint;
    qp_url parsed;
    core_buf_t out;
    load_default_settings(test);
    (void)core_arena_init(&arena, url_state.arena_buf, sizeof url_state.arena_buf);
    CHECK(test, qp_phone_endpoint(core_str_from_cstr("{\"endpoint\":\"https://fcm.googleapis.com/a\\\"b\"}"), &arena, &endpoint));
    CHECK(test, qp_url_check(&url_state.settings, endpoint, &parsed, &url_state));
    core_buf_start(&out, cfg_out, sizeof cfg_out);
    CHECK(test, qp_build_curl_cfg(&parsed, core_str_from_cstr("Authorization: vapid t=a, k=b"), &out));
    CHECK(test, strstr(core_buf_cstr(&out), "url = \"https://fcm.googleapis.com/a\\\"b\"") != NULL);
    CHECK(test, strstr(core_buf_cstr(&out), "header = \"TTL: 3600\"") != NULL);
    CHECK(test, !qp_build_curl_cfg(&parsed, core_str_from_cstr("bad\nline"), &out));
    (void)core_arena_init(&arena, url_state.arena_buf, sizeof url_state.arena_buf);
    CHECK(test, !qp_phone_endpoint(core_str_from_cstr("{\"endpoint\":5}"), &arena, &endpoint));
    (void)core_arena_init(&arena, url_state.arena_buf, sizeof url_state.arena_buf);
    CHECK(test, !qp_phone_endpoint(core_str_from_cstr("{not json"), &arena, &endpoint));
    (void)core_arena_init(&arena, url_state.arena_buf, sizeof url_state.arena_buf);
    CHECK(test, !qp_phone_endpoint((core_str_t){"{\"endpoint\":\"\xff\"}", 16}, &arena, &endpoint));
}

static void test_phone_json_duplicate_key(ctest_t *test) {
    static const char dup_json[] = "{\"endpoint\":\"https://fcm.googleapis.com/a\",\"endpoint\":\"https://fcm.googleapis.com/b\"}";
    core_arena_t arena;
    core_str_t endpoint;
    (void)core_arena_init(&arena, url_state.arena_buf, sizeof url_state.arena_buf);
    CHECK(test, !qp_phone_endpoint(core_str_from_cstr(dup_json), &arena, &endpoint));
}

CTEST_SUITE("qp_url",
    {"known_services_and_forms", test_known_services_and_forms},
    {"local_url_forms", test_local_url_forms},
    {"phone_json_and_curl_cfg", test_phone_json_and_curl_cfg},
    {"phone_json_duplicate_key", test_phone_json_duplicate_key})
