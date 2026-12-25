#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/webhead/webhead.h"
#include "lib/sim/hostsim/hostsim.h"

enum { VIEWER_HEAD_ROOM = 4096, VIEWER_NOW = 1800000000, VIEWER_REST = 7 };

static const char VIEWER_ORIGIN[] = "https://club.example.org";

static char head[VIEWER_HEAD_ROOM];
static unsigned char scratch[EDGETOKEN_SCRATCH_BYTES];
static edgetoken_result_t result;
static webhead_fields fields;
static signin_store keys;
static char email[EDGETOKEN_EMAIL_BYTES];
static webhead_person person;

static bool webhead_viewer_keys(void) {
    static unsigned char room[KEYSET_SCRATCH_BYTES];
    keyset_doc_stats_t stats;
    keyset_scratch_t parsing = {.bytes = room, .cap = sizeof room};
    core_str_t host = hostsim_issuer_host();
    memset(&keys, 0, sizeof keys);
    if (host.len == 0 || host.len > sizeof keys.issuer) return false;
    memcpy(keys.issuer, host.ptr, host.len);
    keys.issuer_bytes = host.len & UINT16_MAX;
    keys.age_known = 1;
    return keyset_parse_doc(hostsim_jwks(), parsing, &keys.store, &stats) == KEYSET_OK;
}

static bool webhead_viewer_sent(const char *token_name) {
    static unsigned char bytes[VIEWER_HEAD_ROOM];
    core_str_t token = hostsim_token(token_name);
    int32_t len = snprintf(head, sizeof head, "GET / HTTP/1.1\r\nOrigin: %s\r\nSec-Fetch-Site: same-origin\r\nCf-Access-Jwt-Assertion: %.*s\r\n\r\n",
                           VIEWER_ORIGIN, (int)token.len, token.ptr);
    if (token.len == 0 || len <= 0 || len >= VIEWER_HEAD_ROOM) return false;
    memcpy(bytes, head, (size_t)len);
    return webhead_scan(bytes, (size_t)len, &fields) == 0;
}

static uint16_t webhead_viewer_status(const char *token_name, const core_str_t *viewer, bool reading) {
    webhead_site site = {.origin = core_str_from_cstr(VIEWER_ORIGIN), .token = {hostsim_setting("issuer"), hostsim_setting("audience")},
                         .viewer = viewer};
    webhead_signer signer = {.site = &site, .keys = &keys, .now_utc = VIEWER_NOW, .scratch = scratch,
                             .scratch_cap = sizeof scratch, .result = &result};
    webhead_asked asked = {.reading = reading};
    person = (webhead_person){.email = email, .email_cap = sizeof email, .email_len = VIEWER_REST, .viewer = true};
    memset(email, 'x', sizeof email);
    if (!webhead_viewer_keys() || !webhead_viewer_sent(token_name)) return 1;
    return webhead_person_check(&fields, &signer, &asked, &person);
}

static const core_str_t *webhead_viewer_named(void) {
    static core_str_t named;
    named = hostsim_setting("reader_client_id");
    return &named;
}

static void t_webhead_the_viewer_reads_without_an_email(ctest_t *test) {
    CHECK_EQ_U64(test, webhead_viewer_status("service_reader", webhead_viewer_named(), true), 0);
    CHECK(test, person.viewer && person.email_len == 0 && email[0] == '\0');
}

static void t_webhead_the_viewer_never_writes(ctest_t *test) {
    CHECK_EQ_U64(test, webhead_viewer_status("service_reader", webhead_viewer_named(), false), 403);
    CHECK(test, !person.viewer);
    CHECK_EQ_U64(test, webhead_viewer_status("caller01", webhead_viewer_named(), false), 0);
    CHECK(test, !person.viewer && person.email_len > 0);
}

static void t_webhead_no_viewer_named_is_no_viewer(ctest_t *test) {
    CHECK_EQ_U64(test, webhead_viewer_status("service_reader", NULL, true), 403);
    CHECK(test, !person.viewer);
    CHECK_EQ_U64(test, webhead_viewer_status("email_and_client", NULL, true), 0);
    CHECK(test, !person.viewer);
}

static void t_webhead_only_exactly_the_named_client(ctest_t *test) {
    const core_str_t *named = webhead_viewer_named();
    core_str_t shorter = {.ptr = named->ptr, .len = named->len - 1u};
    core_str_t empty = {.ptr = named->ptr, .len = 0};
    CHECK_EQ_U64(test, webhead_viewer_status("service_reader", &shorter, true), 403);
    CHECK_EQ_U64(test, webhead_viewer_status("service_reader", &empty, true), 403);
    CHECK_EQ_U64(test, webhead_viewer_status("service_other", named, true), 403);
    CHECK(test, !person.viewer);
    CHECK_EQ_U64(test, webhead_viewer_status("service_no_name", named, true), 401);
    CHECK_EQ_U64(test, webhead_viewer_status("email_missing", named, true), 401);
    CHECK(test, !person.viewer);
}

static void t_webhead_both_names_are_refused_beside_a_viewer(ctest_t *test) {
    CHECK_EQ_U64(test, webhead_viewer_status("email_and_client", webhead_viewer_named(), true), 403);
    CHECK(test, !person.viewer && person.email_len == 0 && email[0] == '\0');
    for (size_t index = 0; index < sizeof scratch; index++) {
        if (scratch[index] == 0) continue;
        CHECK_EQ_U64(test, scratch[index], 0);
        break;
    }
}

CTEST_SUITE("webhead_viewer", {"the_viewer_reads_without_an_email", t_webhead_the_viewer_reads_without_an_email},
            {"the_viewer_never_writes", t_webhead_the_viewer_never_writes},
            {"no_viewer_named_is_no_viewer", t_webhead_no_viewer_named_is_no_viewer},
            {"only_exactly_the_named_client", t_webhead_only_exactly_the_named_client},
            {"both_names_are_refused_beside_a_viewer", t_webhead_both_names_are_refused_beside_a_viewer})
