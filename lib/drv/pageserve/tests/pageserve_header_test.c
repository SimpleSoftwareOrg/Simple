#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/pageserve/tests/pageserve_kit.h"

enum { HEADER_ROOM = 2048 };

static const char HEADER_POLICY[] =
    "default-src 'none'; script-src 'self' 'wasm-unsafe-eval'; worker-src 'self'; connect-src 'self' blob:; img-src 'self'; "
    "style-src 'self' 'sha256-wWTPfh8lqGPmQYpjl/NBs/vuOlWkMcWNUo/aownqFNQ='; form-action 'none'; frame-ancestors 'none'; "
    "base-uri 'none'";
static const char HEADER_ALONE[] = "\r\nCross-Origin-Embedder-Policy: require-corp";
static const char HEADER_SHIELD[] =
    "\r\nReferrer-Policy: no-referrer\r\nX-Content-Type-Options: nosniff\r\nCross-Origin-Resource-Policy: same-origin\r\n"
    "Cross-Origin-Opener-Policy: same-origin\r\nStrict-Transport-Security: max-age=31536000\r\n"
    "Permissions-Policy: camera=(), microphone=(), geolocation=()\r\nConnection: close";

typedef struct pageserve_header_want {
    const char *status;
    const char *type;
    const char *length;
    const char *cache;
    bool alone;
} pageserve_header_want;

static void pageserve_header_expect(ctest_t *test, const pageserve_kit_ask *ask, const pageserve_header_want *want) {
    static char text[HEADER_ROOM];
    core_buf_t lead;
    core_str_t head;
    pageserve_kit_client *client = pageserve_kit_send(ask);
    pageserve_kit_turns(2);
    head = pageserve_kit_head(client);
    CHECK(test, core_buf_init(&lead, text, sizeof text));
    core_buf_put_str(&lead, core_str_from_cstr("HTTP/1.1 "));
    core_buf_put_str(&lead, core_str_from_cstr(want->status));
    core_buf_put_str(&lead, core_str_from_cstr("\r\nContent-Type: "));
    core_buf_put_str(&lead, core_str_from_cstr(want->type));
    core_buf_put_str(&lead, core_str_from_cstr("\r\nContent-Length: "));
    core_buf_put_str(&lead, core_str_from_cstr(want->length));
    core_buf_put_str(&lead, core_str_from_cstr("\r\nContent-Security-Policy: "));
    core_buf_put_str(&lead, core_str_from_cstr(HEADER_POLICY));
    core_buf_put_str(&lead, core_str_from_cstr("\r\nCache-Control: "));
    core_buf_put_str(&lead, core_str_from_cstr(want->cache));
    if (want->alone) core_buf_put_str(&lead, core_str_from_cstr(HEADER_ALONE));
    core_buf_put_str(&lead, core_str_from_cstr(HEADER_SHIELD));
    CHECK_EQ_MEM(test, head.ptr, head.len, core_buf_cstr(&lead), core_buf_len(&lead));
}

static void pageserve_the_shell_has_these_headers_byte_for_byte(ctest_t *test) {
    pageserve_kit_ask ask = pageserve_kit_get("/nights");
    pageserve_header_want want = {"200 OK", "text/html; charset=utf-8", "146", "no-store", false};
    CHECK(test, pageserve_kit_start());
    pageserve_header_expect(test, &ask, &want);
}

static void pageserve_a_present_file_has_these_headers_byte_for_byte(ctest_t *test) {
    pageserve_kit_ask ask = pageserve_kit_get("/app/bfd2632829b8/club.js");
    pageserve_header_want want = {"200 OK", "text/javascript; charset=utf-8", "22", "private, max-age=31536000, immutable", true};
    CHECK(test, pageserve_kit_start());
    pageserve_header_expect(test, &ask, &want);
}

static void pageserve_a_refusal_has_these_headers_byte_for_byte(ctest_t *test) {
    pageserve_kit_ask ask = pageserve_kit_get("/");
    pageserve_header_want want = {"401 Unauthorized", "application/json", "2", "no-store", false};
    CHECK(test, pageserve_kit_start());
    ask.token = NULL;
    pageserve_header_expect(test, &ask, &want);
}

static void pageserve_the_policy_is_told_as_it_is_sent(ctest_t *test) {
    core_str_t policy = pageserve_policy();
    CHECK_EQ_MEM(test, policy.ptr, policy.len, HEADER_POLICY, strlen(HEADER_POLICY));
}

CTEST_SUITE("pageserve_header", {"the_shell_has_these_headers_byte_for_byte", pageserve_the_shell_has_these_headers_byte_for_byte},
            {"a_present_file_has_these_headers_byte_for_byte", pageserve_a_present_file_has_these_headers_byte_for_byte},
            {"a_refusal_has_these_headers_byte_for_byte", pageserve_a_refusal_has_these_headers_byte_for_byte},
            {"the_policy_is_told_as_it_is_sent", pageserve_the_policy_is_told_as_it_is_sent})
