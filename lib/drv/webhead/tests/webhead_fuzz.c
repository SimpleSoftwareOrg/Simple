#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/drv/media/tests/mediakit.h"
#include "lib/drv/webhead/tests/webhead_session_kit.h"
#include "lib/drv/webhead/webhead.h"

enum { WEBHEAD_FUZZ_ROOM = 2 * WEBHEAD_BYTES_MAX, WEBHEAD_FUZZ_LENGTH_MAX = 4096, WEBHEAD_FUZZ_COOKIE_MAX = 2000 };

static const char COOKIE_LEAD[] = "GET / HTTP/1.1\r\nSec-Fetch-Site: same-origin\r\nCookie: ";
static const char COOKIE_TAIL[] = "\r\n\r\n";

static unsigned char fuzzed[WEBHEAD_FUZZ_ROOM];
static unsigned char cookie_head[WEBHEAD_FUZZ_COOKIE_MAX + 128];
static unsigned char scratch[EDGETOKEN_SCRATCH_BYTES];
static edgetoken_result_t result;
static webhead_fields fields;
static webhead_fields cookie_fields;
static char email_plain[EDGETOKEN_EMAIL_BYTES];
static char email_session[EDGETOKEN_EMAIL_BYTES];
static bool fuzz_seeded;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void webhead_require(bool holds) {
    if (!holds) abort();
}

static bool has_signs(const unsigned char *text, size_t len, const char *signs) {
    size_t signs_len = strlen(signs);
    if (len < signs_len) return false;
    for (size_t index = 0; index + signs_len <= len; index++) {
        if (memcmp(text + index, signs, signs_len) == 0) return true;
    }
    return false;
}

static void webhead_fuzz_length(void) {
    size_t length = 0;
    uint16_t status = webhead_length_check(&fields, WEBHEAD_FUZZ_LENGTH_MAX, true, &length);
    webhead_require(status == 0 || status == 400 || status == 413);
    webhead_require(length <= WEBHEAD_FUZZ_LENGTH_MAX && (status == 0 || length == 0));
    webhead_require(webhead_single_check(&fields, true) <= webhead_single_check(&fields, false));
}

static void webhead_fuzz_person(bool reading) {
    webhead_site site = {.origin = core_str_from_cstr(mediakit_origin), .token = mediakit_site()->token};
    webhead_signer signer = {.site = &site, .keys = mediakit_keys(), .now_utc = MEDIAKIT_NOW, .scratch = scratch,
                             .scratch_cap = sizeof scratch, .result = &result};
    webhead_asked asked = {.reading = reading, .page_itself = false, .site_optional = false};
    webhead_person person = {.email = email_plain, .email_cap = sizeof email_plain, .email_len = 0};
    uint16_t status = webhead_person_check(&fields, &signer, &asked, &person);
    webhead_require(status == 0 || status == 401 || status == 403);
    webhead_require(person.email_len < sizeof email_plain && email_plain[person.email_len] == '\0');
    webhead_require(status == 0 || person.email_len == 0);
    webhead_require(status != 0 || fields.field[WEBHEAD_FIELD_FETCH_SITE].count == 1);
}

static void webhead_fuzz_with_sessions(bool reading) {
    webhead_session_world *world = webhead_session_kit_fresh();
    webhead_signer plain = webhead_session_kit_signer(world, MEDIAKIT_NOW, false);
    webhead_signer with = webhead_session_kit_signer(world, MEDIAKIT_NOW, true);
    webhead_asked asked = {.reading = reading};
    webhead_person one = {.email = email_plain, .email_cap = sizeof email_plain};
    webhead_person two = {.email = email_session, .email_cap = sizeof email_session};
    uint16_t first = webhead_person_check(&fields, &plain, &asked, &one);
    uint16_t second = webhead_person_check(&fields, &with, &asked, &two);
    webhead_require(second == 0 || second == 401 || second == 403);
    webhead_require(two.email_len < sizeof email_session && email_session[two.email_len] == '\0');
    webhead_require(second == 0 || two.email_len == 0);
    if (fields.field[WEBHEAD_FIELD_COOKIE].count != 1) {
        webhead_require(first == second && one.email_len == two.email_len);
        webhead_require(memcmp(email_plain, email_session, one.email_len) == 0);
    }
}

static size_t cookie_stripped(const uint8_t *data, size_t size, unsigned char *out) {
    size_t len = 0;
    for (size_t index = 0; index < size && len < WEBHEAD_FUZZ_COOKIE_MAX; index++) {
        if (data[index] != '\r' && data[index] != '\n') out[len++] = data[index];
    }
    return len;
}

static bool matches_person(const webhead_session_world *world, const char *address) {
    return world->person.email_len == strlen(address) && strcmp(world->email, address) == 0;
}

static void check_cookie_answer(uint16_t status, const webhead_session_world *world, const unsigned char *value, size_t value_len) {
    bool ana_ok = matches_person(world, mediakit_email) && has_signs(value, value_len, webhead_kit_ana_signs);
    bool boris_ok = matches_person(world, webhead_kit_boris_email) && has_signs(value, value_len, webhead_kit_boris_signs);
    webhead_require(status == 0 || status == 401 || status == 403);
    webhead_require(world->person.email_len < sizeof world->email && world->email[world->person.email_len] == '\0');
    webhead_require(status == 0 || world->person.email_len == 0);
    if (status == 0) webhead_require(ana_ok || boris_ok);
}

static void webhead_fuzz_cookie(const uint8_t *data, size_t size) {
    webhead_session_world *world = webhead_session_kit_fresh();
    size_t lead = sizeof COOKIE_LEAD - 1u;
    size_t tail = sizeof COOKIE_TAIL - 1u;
    size_t value_len = cookie_stripped(data, size, cookie_head + lead);
    size_t total = lead + value_len + tail;
    webhead_asked asked = {.reading = true};
    uint16_t status;
    memcpy(cookie_head, COOKIE_LEAD, lead);
    memcpy(cookie_head + lead + value_len, COOKIE_TAIL, tail);
    if (webhead_scan(cookie_head, total, &cookie_fields) != 0) return;
    status = webhead_session_kit_ask(world, &cookie_fields, &asked, sizeof world->email);
    check_cookie_answer(status, world, cookie_head + lead, value_len);
    if (value_len == 12u + strlen(webhead_kit_ana_signs) && memcmp(cookie_head + lead, "__Host-door=", 12u) == 0 &&
        memcmp(cookie_head + lead + 12u, webhead_kit_ana_signs, strlen(webhead_kit_ana_signs)) == 0) {
        webhead_require(status == 0);
    }
}

static void webhead_fuzz_seed(void) {
    static const unsigned char good[] = "__Host-door=AAECAwQFBgcICQoLDA0ODxAREhMUFRYXGBkaGxwdHh8";
    if (fuzz_seeded) return;
    fuzz_seeded = true;
    webhead_fuzz_cookie(good, sizeof good - 1u);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t len = size < sizeof fuzzed ? size : sizeof fuzzed;
    size_t end = 0;
    webhead_fuzz_seed();
    if (len > 0) {
        memcpy(fuzzed, data, len);
        if (webhead_end(fuzzed, len, &end) == WEBHEAD_END_FOUND) {
            webhead_require(end <= len && end <= WEBHEAD_BYTES_MAX);
            if (webhead_scan(fuzzed, end, &fields) == 0) {
                webhead_fuzz_length();
                webhead_fuzz_person(false);
                webhead_fuzz_person(true);
                webhead_fuzz_with_sessions(false);
                webhead_fuzz_with_sessions(true);
            }
        }
    }
    webhead_fuzz_cookie(data, size);
    return 0;
}
