#include <stdalign.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/edge/tokencheck/tokencheck.h"
#include "tools/e2e/keys/config.h"
#include "tools/e2e/keys/jwks.h"
#include "tools/e2e/keys/tests/keyfx.h"

enum { PAGEKEYS_NOW_S = 1800045000, PAGEKEYS_YOUNG_S = 1800044700, PAGEKEYS_STALE_S = 1800043200,
       PAGEKEYS_AUDIENCE_HEX = 64 };

static keyfx_row_t g_rows[KEYFX_ROWS_MAX];
static signin_store g_keys;
static alignas(16) unsigned char g_scratch[EDGETOKEN_SCRATCH_BYTES];

static core_str_t pagekeys_setting(const char *name) {
    return keyfx_setting(keyfx_file(e2e_config, e2e_config_len), name);
}

static const keyfx_row_t *pagekeys_row(const char *name) {
    size_t count = keyfx_rows(g_rows, KEYFX_ROWS_MAX);
    return keyfx_row(g_rows, count, name);
}

static bool pagekeys_load(void) {
    core_str_t host = {NULL, 0};
    memset(&g_keys, 0, sizeof g_keys);
    if (!keyset_issuer_host(pagekeys_setting("issuer"), &host) || host.len == 0 || host.len > sizeof g_keys.issuer) {
        return false;
    }
    memcpy(g_keys.issuer, host.ptr, host.len);
    g_keys.issuer_bytes = (uint16_t)host.len;
    g_keys.age_known = 1;
    return keyfx_store(&g_keys.store, keyfx_file(e2e_jwks, e2e_jwks_len));
}

static edgetoken_verdict_t pagekeys_check(const char *name, const char *audience, edgetoken_result_t *out) {
    const keyfx_row_t *row = pagekeys_row(name);
    edgetoken_config_t config = {pagekeys_setting("issuer"), pagekeys_setting(audience)};
    edgetoken_input_t input = {row == NULL ? (core_str_t){NULL, 0} : row->token, &g_keys, &config, PAGEKEYS_NOW_S};
    return edgetoken_run(&input, g_scratch, sizeof g_scratch, out);
}

static bool pagekeys_passes(const char *name, const char *audience, const char *email) {
    edgetoken_result_t out;
    return pagekeys_check(name, audience, &out) == EDGETOKEN_OK && out.identity == EDGETOKEN_IDENTITY_EMAIL &&
           core_str_eq((core_str_t){out.email, out.email_len}, core_str_from_cstr(email));
}

static bool pagekeys_refused(const char *name, const char *audience, edgetoken_verdict_t verdict) {
    edgetoken_result_t out;
    return pagekeys_row(name) != NULL && pagekeys_check(name, audience, &out) == verdict;
}

static bool pagekeys_is_hex(core_str_t text) {
    for (size_t index = 0; index < text.len; index++) {
        if (strchr("0123456789abcdef", text.ptr[index]) == NULL) {
            return false;
        }
    }
    return text.len == PAGEKEYS_AUDIENCE_HEX;
}

static bool pagekeys_issued(const char *name, int64_t expected) {
    int64_t issued = 0;
    return keyfx_claim_number(pagekeys_row(name), "iat", &issued) && issued == expected;
}

static void t_the_page_and_the_fresh_audience_are_64_hex_signs_and_differ(ctest_t *test) {
    core_str_t page = pagekeys_setting("page_audience");
    core_str_t fresh = pagekeys_setting("fresh_audience");
    CHECK(test, pagekeys_is_hex(page));
    CHECK(test, pagekeys_is_hex(fresh));
    CHECK(test, !core_str_eq(page, fresh));
    CHECK(test, !core_str_eq(page, pagekeys_setting("audience")));
    CHECK(test, !core_str_eq(fresh, pagekeys_setting("audience")));
}

static void t_every_page_token_passes_the_page_audience_with_its_own_email(ctest_t *test) {
    char name[16];
    char email[32];
    CHECK(test, pagekeys_load());
    for (unsigned number = 1; number <= 16u; number++) {
        (void)snprintf(name, sizeof name, "page%02u", number);
        (void)snprintf(email, sizeof email, "caller%02u@example.org", number);
        CHECK(test, pagekeys_passes(name, "page_audience", email));
        CHECK(test, pagekeys_refused(name, "audience", EDGETOKEN_E_AUDIENCE));
        CHECK(test, pagekeys_refused(name, "fresh_audience", EDGETOKEN_E_AUDIENCE));
    }
}

static void t_the_expired_and_the_other_key_page_tokens_are_refused(ctest_t *test) {
    CHECK(test, pagekeys_load());
    CHECK(test, pagekeys_refused("page_expired", "page_audience", EDGETOKEN_E_EXPIRED));
    CHECK(test, pagekeys_refused("page_other_key", "page_audience", EDGETOKEN_E_SIGNATURE));
}

static void t_the_fresh_and_stale_tokens_pass_the_fresh_audience_only(ctest_t *test) {
    static const char *const names[] = {"page01_fresh", "page01_stale", "page02_fresh"};
    static const char *const emails[] = {"caller01@example.org", "caller01@example.org", "caller02@example.org"};
    CHECK(test, pagekeys_load());
    for (size_t index = 0; index < sizeof names / sizeof names[0]; index++) {
        CHECK(test, pagekeys_passes(names[index], "fresh_audience", emails[index]));
        CHECK(test, pagekeys_refused(names[index], "audience", EDGETOKEN_E_AUDIENCE));
        CHECK(test, pagekeys_refused(names[index], "page_audience", EDGETOKEN_E_AUDIENCE));
    }
}

static void t_the_young_first_token_fails_at_the_fresh_audience(ctest_t *test) {
    CHECK(test, pagekeys_load());
    CHECK(test, pagekeys_passes("page01_young", "page_audience", "caller01@example.org"));
    CHECK(test, pagekeys_refused("page01_young", "fresh_audience", EDGETOKEN_E_AUDIENCE));
    CHECK(test, pagekeys_refused("page01_young", "audience", EDGETOKEN_E_AUDIENCE));
}

static void t_the_issue_times_are_young_fresh_and_stale(ctest_t *test) {
    CHECK(test, pagekeys_issued("page01_young", PAGEKEYS_YOUNG_S));
    CHECK(test, pagekeys_issued("page01_fresh", PAGEKEYS_YOUNG_S));
    CHECK(test, pagekeys_issued("page02_fresh", PAGEKEYS_YOUNG_S));
    CHECK(test, pagekeys_issued("page01_stale", PAGEKEYS_STALE_S));
}

CTEST_SUITE("keys_page",
            {"the_page_and_the_fresh_audience_are_64_hex_signs_and_differ",
             t_the_page_and_the_fresh_audience_are_64_hex_signs_and_differ},
            {"every_page_token_passes_the_page_audience_with_its_own_email",
             t_every_page_token_passes_the_page_audience_with_its_own_email},
            {"the_expired_and_the_other_key_page_tokens_are_refused",
             t_the_expired_and_the_other_key_page_tokens_are_refused},
            {"the_fresh_and_stale_tokens_pass_the_fresh_audience_only",
             t_the_fresh_and_stale_tokens_pass_the_fresh_audience_only},
            {"the_young_first_token_fails_at_the_fresh_audience", t_the_young_first_token_fails_at_the_fresh_audience},
            {"the_issue_times_are_young_fresh_and_stale", t_the_issue_times_are_young_fresh_and_stale})
