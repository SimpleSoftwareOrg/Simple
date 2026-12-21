#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/edge/access/tests/edgekit.h"

static const char LOCAL_TOKEN_ONE[] = "test-local-credential-0000000001";
static const char LOCAL_TOKEN_TWO[] = "test-local-credential-0000000002";
static const char LOCAL_EMAIL_ONE[] = "local@localhost";
static const char LOCAL_EMAIL_TWO[] = "worker@local";
static const char WRONG_TOKEN[] = "test-local-credential-000000000X";
static const char LONGER_TOKEN[] = "test-local-credential-0000000001X";
static const char SHORT_TOKEN[] = "test-local";
static const char BAD_ORIGIN[] = "https://other.example";

static edgekit_outcome g_outcome;
static edge_local_table g_table;

static void set_entry(uint32_t index, const char *token, const char *email) {
    edge_local_entry *entry = &g_table.entries[index];
    size_t token_len = strlen(token);
    size_t email_len = strlen(email);
    memset(entry, 0, sizeof *entry);
    memcpy(entry->token, token, token_len);
    entry->token_len = (uint16_t)token_len;
    memcpy(entry->email, email, email_len);
    entry->email_len = (uint16_t)email_len;
}

static void prepare_table(uint8_t count) {
    memset(&g_table, 0, sizeof g_table);
    g_table.count = count;
    if (count >= 1) set_entry(0, LOCAL_TOKEN_ONE, LOCAL_EMAIL_ONE);
}

static size_t append_text(char *buffer, size_t used, const char *text) {
    size_t len = strlen(text);
    memcpy(buffer + used, text, len);
    return used + len;
}

static size_t append_header(char *buffer, size_t used, const char *name, const char *value) {
    if (value == NULL) return used;
    used = append_text(buffer, used, name);
    used = append_text(buffer, used, value);
    return append_text(buffer, used, "\r\n");
}

static void build_with_headers(const char *token, const char *origin) {
    static char request[1024];
    size_t used = 0;
    edgekit_case item = edgekit_named("post_mcp", EDGEKIT_NONE, EDGEKIT_NORMAL, EDGEKIT_MODE_ENFORCE);
    (void)edgekit_build_case(&item);
    memset(request, 0, sizeof request);
    used = append_text(request, used, "POST /mcp HTTP/1.1\r\nHost: 127.0.0.1\r\n");
    used = append_header(request, used, "Cf-Access-Jwt-Assertion: ", token);
    used = append_header(request, used, "Origin: ", origin);
    used = append_text(request, used, "Content-Length: 2\r\n\r\n{}");
    edgekit_frame()->len = (uint32_t)used;
    memcpy(edgekit_frame()->bytes, request, used);
}

static bool buffer_has(const unsigned char *bytes, uint32_t len, const char *needle) {
    size_t needle_len = strlen(needle);
    if (needle_len == 0 || len < needle_len) return false;
    for (uint32_t offset = 0; offset + needle_len <= len; offset++) {
        if (memcmp(bytes + offset, needle, needle_len) == 0) return true;
    }
    return false;
}

static bool frame_is_wiped(void) {
    const edge_frame *frame = edgekit_frame();
    for (uint32_t index = 0; index < frame->len; index++) {
        if (frame->bytes[index] != 0) return false;
    }
    return true;
}

static void t_matching_local_credential_is_received_without_storing_token(ctest_t *test) {
    prepare_table(1);
    build_with_headers(LOCAL_TOKEN_ONE, NULL);
    edgekit_config()->local = &g_table;
    CHECK_EQ_U64(test, edgekit_run(&g_outcome), EDGE_RECEIVED);
    CHECK_EQ_U64(test, g_outcome.received.check.present, 1);
    CHECK_EQ_U64(test, g_outcome.received.check.checked, 1);
    CHECK_EQ_U64(test, g_outcome.received.check.verdict, 0);
    CHECK_EQ_U64(test, g_outcome.received.check.verdict_class, 0);
    CHECK_EQ_U64(test, g_outcome.received.check.mode, EDGEKIT_MODE_ENFORCE);
    CHECK_EQ_U64(test, g_outcome.received.check.identity, 1);
    CHECK(test, core_str_eq(g_outcome.email, core_str_from_cstr(LOCAL_EMAIL_ONE)));
    CHECK_EQ_U64(test, g_outcome.kid.len, 0);
    CHECK_EQ_U64(test, g_outcome.claim.len, 0);
    CHECK(test, !buffer_has(edgekit_event(), g_outcome.len, LOCAL_TOKEN_ONE));
    CHECK(test, frame_is_wiped());
}

static void t_single_entry_reports_its_configured_email(ctest_t *test) {
    prepare_table(1);
    set_entry(0, LOCAL_TOKEN_TWO, LOCAL_EMAIL_TWO);
    build_with_headers(LOCAL_TOKEN_TWO, NULL);
    edgekit_config()->local = &g_table;
    CHECK_EQ_U64(test, edgekit_run(&g_outcome), EDGE_RECEIVED);
    CHECK(test, core_str_eq(g_outcome.email, core_str_from_cstr(LOCAL_EMAIL_TWO)));
    CHECK(test, !buffer_has(edgekit_event(), g_outcome.len, LOCAL_TOKEN_TWO));
}

static void t_missing_or_wrong_credential_is_refused(ctest_t *test) {
    prepare_table(1);
    build_with_headers(NULL, NULL);
    edgekit_config()->local = &g_table;
    CHECK_EQ_U64(test, edgekit_run(&g_outcome), EDGE_REFUSED);
    CHECK_EQ_U64(test, g_outcome.refused.reason, HTTP_REFUSED_FORGED);
    CHECK_EQ_U64(test, g_outcome.refused.status, 403);
    CHECK_EQ_U64(test, g_outcome.refused.check.present, 0);
    CHECK_EQ_U64(test, g_outcome.refused.check.mode, EDGEKIT_MODE_ENFORCE);

    build_with_headers(WRONG_TOKEN, NULL);
    edgekit_config()->local = &g_table;
    CHECK_EQ_U64(test, edgekit_run(&g_outcome), EDGE_REFUSED);
    CHECK_EQ_U64(test, g_outcome.refused.reason, HTTP_REFUSED_FORGED);
    CHECK_EQ_U64(test, g_outcome.refused.status, 403);
    CHECK_EQ_U64(test, g_outcome.refused.check.verdict, 8);
    CHECK_EQ_U64(test, g_outcome.refused.check.verdict_class, 1);
    CHECK(test, !buffer_has(edgekit_event(), g_outcome.len, WRONG_TOKEN));
    CHECK(test, frame_is_wiped());

    build_with_headers(SHORT_TOKEN, NULL);
    edgekit_config()->local = &g_table;
    CHECK_EQ_U64(test, edgekit_run(&g_outcome), EDGE_REFUSED);
    CHECK_EQ_U64(test, g_outcome.refused.status, 403);
}

static void t_presented_credential_one_byte_longer_is_refused(ctest_t *test) {
    prepare_table(1);
    build_with_headers(LONGER_TOKEN, NULL);
    edgekit_config()->local = &g_table;
    CHECK_EQ_U64(test, strlen(LONGER_TOKEN), strlen(LOCAL_TOKEN_ONE) + 1u);
    CHECK_EQ_U64(test, edgekit_run(&g_outcome), EDGE_REFUSED);
    CHECK_EQ_U64(test, g_outcome.refused.reason, HTTP_REFUSED_FORGED);
    CHECK_EQ_U64(test, g_outcome.refused.status, 403);
    CHECK_EQ_U64(test, g_outcome.refused.check.verdict, 8);
    CHECK_EQ_U64(test, g_outcome.refused.check.verdict_class, 1);
    CHECK(test, !buffer_has(edgekit_event(), g_outcome.len, LONGER_TOKEN));
    CHECK(test, frame_is_wiped());
}

static void t_empty_or_oversized_table_fails_closed(ctest_t *test) {
    prepare_table(0);
    build_with_headers(LOCAL_TOKEN_ONE, NULL);
    edgekit_config()->local = &g_table;
    CHECK_EQ_U64(test, edgekit_run(&g_outcome), EDGE_REFUSED);
    CHECK_EQ_U64(test, g_outcome.refused.status, 403);

    prepare_table(EDGE_LOCAL_MAX + 1);
    build_with_headers(LOCAL_TOKEN_ONE, NULL);
    edgekit_config()->local = &g_table;
    CHECK_EQ_U64(test, edgekit_run(&g_outcome), EDGE_REFUSED);
    CHECK_EQ_U64(test, g_outcome.refused.status, 403);
}

static void t_local_mode_keeps_unsynced_origin_and_enforce(ctest_t *test) {
    prepare_table(1);
    build_with_headers(LOCAL_TOKEN_ONE, NULL);
    edgekit_config()->local = &g_table;
    edgekit_frame()->now_known = false;
    CHECK_EQ_U64(test, edgekit_run(&g_outcome), EDGE_REFUSED);
    CHECK_EQ_U64(test, g_outcome.refused.reason, HTTP_REFUSED_UNSYNCED);
    CHECK_EQ_U64(test, g_outcome.refused.status, 503);

    build_with_headers(LOCAL_TOKEN_ONE, BAD_ORIGIN);
    edgekit_config()->local = &g_table;
    CHECK_EQ_U64(test, edgekit_run(&g_outcome), EDGE_REFUSED);
    CHECK_EQ_U64(test, g_outcome.refused.reason, HTTP_REFUSED_ORIGIN);
    CHECK_EQ_U64(test, g_outcome.refused.status, 403);

    build_with_headers(WRONG_TOKEN, NULL);
    edgekit_config()->local = &g_table;
    edgekit_config()->mode = EDGEKIT_MODE_LOG;
    CHECK_EQ_U64(test, edgekit_run(&g_outcome), EDGE_REFUSED);
    CHECK_EQ_U64(test, g_outcome.refused.status, 403);
    CHECK_EQ_U64(test, g_outcome.refused.check.mode, EDGEKIT_MODE_ENFORCE);
}

CTEST_SUITE("access_local",
            {"matching_local_credential_is_received_without_storing_token",
             t_matching_local_credential_is_received_without_storing_token},
            {"single_entry_reports_its_configured_email", t_single_entry_reports_its_configured_email},
            {"missing_or_wrong_credential_is_refused", t_missing_or_wrong_credential_is_refused},
            {"presented_credential_one_byte_longer_is_refused", t_presented_credential_one_byte_longer_is_refused},
            {"empty_or_oversized_table_fails_closed", t_empty_or_oversized_table_fails_closed},
            {"local_mode_keeps_unsynced_origin_and_enforce", t_local_mode_keeps_unsynced_origin_and_enforce})
