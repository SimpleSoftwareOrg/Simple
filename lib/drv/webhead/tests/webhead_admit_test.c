#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/media/tests/mediakit.h"
#include "lib/drv/webhead/webhead.h"

enum { WEBHEAD_HEAD_ROOM = 4096 };

static const char OWN[] = "Origin: https://media.example.com\r\n";
static const char SAME[] = "Sec-Fetch-Site: same-origin\r\n";
static const webhead_asked WRITE = {.reading = false};
static const webhead_asked READ = {.reading = true};

static char head[WEBHEAD_HEAD_ROOM];
static unsigned char scratch[EDGETOKEN_SCRATCH_BYTES];
static edgetoken_result_t result;
static webhead_fields fields;
static char email[EDGETOKEN_EMAIL_BYTES];
static webhead_person person;
static webhead_site site;

static bool webhead_sent(const char *origin, const char *fetch_site, const char *token, const char *extra) {
    int32_t len = snprintf(head, sizeof head, "GET / HTTP/1.1\r\n%s%s%s%s%s%s\r\n", origin, fetch_site,
                           token == NULL ? "" : "Cf-Access-Jwt-Assertion: ", token == NULL ? "" : token, token == NULL ? "" : "\r\n", extra);
    site = (webhead_site){.origin = core_str_from_cstr(mediakit_origin), .token = mediakit_site()->token};
    return len > 0 && len < WEBHEAD_HEAD_ROOM && webhead_scan(mediakit_bytes(head), (size_t)len, &fields) == 0;
}

static uint16_t webhead_asks(const webhead_asked *asked, size_t email_cap) {
    webhead_signer signer = {.site = &site, .keys = mediakit_keys(), .now_utc = MEDIAKIT_NOW, .scratch = scratch,
                             .scratch_cap = sizeof scratch, .result = &result};
    person = (webhead_person){.email = email, .email_cap = email_cap, .email_len = 99};
    memset(email, 'x', sizeof email);
    memset(&result, 7, sizeof result);
    memset(scratch, 7, sizeof scratch);
    return webhead_person_check(&fields, &signer, asked, &person);
}

static uint16_t webhead_status(const webhead_asked *asked, const char *origin, const char *fetch_site, const char *extra) {
    if (!webhead_sent(origin, fetch_site, mediakit_email_token, extra)) return 1;
    return webhead_asks(asked, sizeof email);
}

static bool webhead_token_zeroed(void) {
    const unsigned char *bytes = NULL;
    const edgetoken_result_t *place = &result;
    memcpy(&bytes, &place, sizeof bytes);
    for (size_t index = 0; index < sizeof result; index++) {
        if (bytes[index] != 0) return false;
    }
    for (size_t index = 0; index < sizeof scratch; index++) {
        if (scratch[index] != 0) return false;
    }
    return true;
}

static void t_webhead_writing_needs_origin_and_same_origin_fetch(ctest_t *test) {
    CHECK_EQ_U64(test, webhead_status(&WRITE, OWN, SAME, ""), 0);
    CHECK_EQ_U64(test, webhead_status(&WRITE, OWN, "Sec-Fetch-Site: none\r\n", ""), 403);
    CHECK_EQ_U64(test, webhead_status(&WRITE, OWN, "Sec-Fetch-Site: same-site\r\n", ""), 403);
    CHECK_EQ_U64(test, webhead_status(&WRITE, OWN, "Sec-Fetch-Site: cross-site\r\n", ""), 403);
    CHECK_EQ_U64(test, webhead_status(&WRITE, OWN, "", ""), 403);
    CHECK_EQ_U64(test, webhead_status(&WRITE, "", SAME, ""), 403);
    CHECK_EQ_U64(test, webhead_status(&WRITE, "Origin: https://other.example.org\r\n", SAME, ""), 403);
    CHECK_EQ_U64(test, webhead_status(&WRITE, "Origin: https://media.example.com/\r\n", SAME, ""), 403);
}

static void t_webhead_reading_takes_same_origin_or_typed(ctest_t *test) {
    CHECK_EQ_U64(test, webhead_status(&READ, "", SAME, ""), 0);
    CHECK_EQ_U64(test, webhead_status(&READ, OWN, "Sec-Fetch-Site: none\r\n", ""), 0);
    CHECK_EQ_U64(test, webhead_status(&READ, OWN, "Sec-Fetch-Site: elsewhere\r\n", ""), 403);
    CHECK_EQ_U64(test, webhead_status(&READ, "Origin: https://other.example.org\r\n", SAME, ""), 403);
}

static void t_webhead_only_the_page_is_read_from_another_site(ctest_t *test) {
    webhead_asked page = {.reading = true, .page_itself = true};
    webhead_asked file = {.reading = true, .site_optional = true};
    CHECK_EQ_U64(test, webhead_status(&page, "", "Sec-Fetch-Site: cross-site\r\n", ""), 0);
    CHECK_EQ_U64(test, webhead_status(&page, "", "Sec-Fetch-Site: same-site\r\n", ""), 0);
    CHECK_EQ_U64(test, webhead_status(&file, "", "Sec-Fetch-Site: cross-site\r\n", ""), 403);
    CHECK_EQ_U64(test, webhead_status(&file, "", "", ""), 0);
    CHECK_EQ_U64(test, webhead_status(&page, "", "", ""), 403);
}

static void t_webhead_a_repeated_header_never_passes(ctest_t *test) {
    const char *cross = "Sec-Fetch-Site: cross-site\r\n";
    const char *other = "Origin: https://other.example.org\r\n";
    CHECK_EQ_U64(test, webhead_status(&WRITE, OWN, SAME, cross), 403);
    CHECK_EQ_U64(test, webhead_status(&READ, OWN, SAME, cross), 403);
    CHECK_EQ_U64(test, webhead_status(&WRITE, OWN, SAME, other), 403);
    CHECK_EQ_U64(test, webhead_status(&READ, OWN, SAME, other), 403);
    CHECK_EQ_U64(test, webhead_status(&WRITE, OWN, SAME, "Cf-Access-Jwt-Assertion: x\r\n"), 401);
    CHECK_EQ_U64(test, person.email_len, 0);
}

static void t_webhead_the_email_fits_its_room_and_is_terminated(ctest_t *test) {
    size_t length = strlen(mediakit_email);
    CHECK(test, webhead_sent(OWN, SAME, mediakit_email_token, ""));
    CHECK_EQ_U64(test, webhead_asks(&WRITE, length + 1u), 0);
    CHECK_EQ_U64(test, person.email_len, length);
    CHECK_EQ_STR(test, email, mediakit_email);
    CHECK(test, webhead_token_zeroed());
    CHECK_EQ_U64(test, webhead_asks(&WRITE, length), 403);
    CHECK_EQ_U64(test, person.email_len, 0);
    CHECK(test, email[0] == '\0' && email[1] == 'x');
    CHECK_EQ_U64(test, webhead_asks(&WRITE, 0), 403);
    CHECK(test, email[0] == 'x');
}

static void t_webhead_every_refusal_clears_the_person(ctest_t *test) {
    CHECK_EQ_U64(test, webhead_status(&WRITE, "", SAME, ""), 403);
    CHECK_EQ_U64(test, person.email_len, 0);
    CHECK(test, email[0] == '\0');
    CHECK(test, webhead_sent(OWN, SAME, NULL, ""));
    CHECK_EQ_U64(test, webhead_asks(&WRITE, sizeof email), 401);
    CHECK_EQ_U64(test, person.email_len, 0);
    CHECK(test, webhead_sent(OWN, SAME, "not.a.token", ""));
    CHECK_EQ_U64(test, webhead_asks(&WRITE, sizeof email), 401);
    CHECK(test, webhead_token_zeroed());
    CHECK(test, webhead_sent(OWN, SAME, mediakit_service_token, ""));
    CHECK_EQ_U64(test, webhead_asks(&WRITE, sizeof email), 403);
    CHECK_EQ_U64(test, person.email_len, 0);
    CHECK(test, webhead_token_zeroed());
}

static void t_webhead_origin_and_audience_are_one_pair(ctest_t *test) {
    CHECK(test, webhead_sent(OWN, SAME, mediakit_email_token, ""));
    site.token.audience = core_str_from_cstr("another-audience");
    CHECK_EQ_U64(test, webhead_asks(&WRITE, sizeof email), 401);
    site = (webhead_site){.origin = core_str_from_cstr("https://other.example.org"), .token = mediakit_site()->token};
    CHECK_EQ_U64(test, webhead_asks(&WRITE, sizeof email), 403);
}

CTEST_SUITE("webhead_admit",
            {"writing_needs_origin_and_same_origin_fetch", t_webhead_writing_needs_origin_and_same_origin_fetch},
            {"reading_takes_same_origin_or_typed", t_webhead_reading_takes_same_origin_or_typed},
            {"only_the_page_is_read_from_another_site", t_webhead_only_the_page_is_read_from_another_site},
            {"a_repeated_header_never_passes", t_webhead_a_repeated_header_never_passes},
            {"the_email_fits_its_room_and_is_terminated", t_webhead_the_email_fits_its_room_and_is_terminated},
            {"every_refusal_clears_the_person", t_webhead_every_refusal_clears_the_person},
            {"origin_and_audience_are_one_pair", t_webhead_origin_and_audience_are_one_pair})
