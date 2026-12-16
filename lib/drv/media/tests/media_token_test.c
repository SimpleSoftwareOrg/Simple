#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/media/tests/mediakit.h"

static unsigned char built[MEDIAKIT_HEAD_ROOM];
static char edited[MEDIAKIT_HEAD_ROOM];
static media_work work;

static uint16_t at_time(int64_t now_utc) {
    mediakit_head spec = mediakit_get("/media/12");
    media_request request;
    size_t len = mediakit_build(&spec, built, sizeof built);
    if (mediakit_check_bytes(built, len, now_utc, &request) == MEDIA_HEAD_NEED_MORE) return 0;
    return request.status;
}

static uint16_t with_token(const char *token) {
    mediakit_head spec = mediakit_get("/media/12");
    spec.token = token;
    return mediakit_status(&spec);
}

static uint16_t with_origin(const char *origin, const char *fetch_site) {
    mediakit_head spec = mediakit_get("/media/12");
    spec.origin = origin;
    spec.fetch_site = fetch_site;
    return mediakit_status(&spec);
}

static media_head_rc check_with(const media_site *site, const signin_store *keys, media_request *request) {
    mediakit_head spec = mediakit_get("/media");
    media_head head = {.bytes = built, .len = mediakit_build(&spec, built, sizeof built), .keys = keys, .now_utc = MEDIAKIT_NOW};
    return media_head_check(site, &head, &work, request);
}

static void t_a_verified_email_is_returned(ctest_t *test) {
    mediakit_head spec = mediakit_get("/media/12");
    media_request request;
    CHECK_EQ_U64(test, mediakit_check(&spec, &request), MEDIA_HEAD_ADMITTED);
    CHECK_EQ_U64(test, request.email_len, 15);
    CHECK_EQ_STR(test, request.email, mediakit_email);
}

static void t_a_service_token_is_403(ctest_t *test) {
    CHECK_EQ_U64(test, with_token(mediakit_service_token), 403);
}

static void t_a_missing_or_empty_token_is_401(ctest_t *test) {
    CHECK_EQ_U64(test, with_token(NULL), 401);
    CHECK_EQ_U64(test, with_token(""), 401);
    CHECK_EQ_U64(test, with_token("not.a.token"), 401);
}

static void t_a_changed_token_byte_is_401(ctest_t *test) {
    size_t len = strlen(mediakit_email_token);
    size_t places[] = {0, 20, len / 2, len - 2, len - 1};
    for (size_t index = 0; index < sizeof places / sizeof places[0]; index++) {
        strcpy(edited, mediakit_email_token);
        edited[places[index]] = edited[places[index]] == 'A' ? 'B' : 'A';
        CHECK_EQ_U64(test, with_token(edited), 401);
    }
}

static void t_token_times_are_enforced_with_their_allowance(ctest_t *test) {
    CHECK_EQ_U64(test, at_time(MEDIAKIT_NOW), 200);
    CHECK_EQ_U64(test, at_time(MEDIAKIT_EXP + 59), 200);
    CHECK_EQ_U64(test, at_time(MEDIAKIT_EXP + 60), 401);
    CHECK_EQ_U64(test, at_time(MEDIAKIT_NBF - 60), 200);
    CHECK_EQ_U64(test, at_time(MEDIAKIT_NBF - 61), 401);
}

static void t_an_unknown_clock_is_401(ctest_t *test) {
    CHECK_EQ_U64(test, at_time(0), 401);
    CHECK_EQ_U64(test, at_time(-1), 401);
}

static void t_missing_or_stale_keys_are_401(ctest_t *test) {
    static signin_store stale;
    media_request request;
    CHECK_EQ_U64(test, check_with(mediakit_site(), NULL, &request), MEDIA_HEAD_REFUSED);
    CHECK_EQ_U64(test, request.status, 401);
    stale = *mediakit_keys();
    stale.age_s = 86400;
    CHECK_EQ_U64(test, check_with(mediakit_site(), &stale, &request), MEDIA_HEAD_REFUSED);
    CHECK_EQ_U64(test, request.status, 401);
    stale.age_s = 86399;
    CHECK_EQ_U64(test, check_with(mediakit_site(), &stale, &request), MEDIA_HEAD_ADMITTED);
    stale.age_known = 0;
    CHECK_EQ_U64(test, check_with(mediakit_site(), &stale, &request), MEDIA_HEAD_REFUSED);
    CHECK_EQ_U64(test, request.status, 401);
}

static uint16_t write_with(mediakit_head spec, const char *origin, const char *fetch_site) {
    spec.origin = origin;
    spec.fetch_site = fetch_site;
    return mediakit_status(&spec);
}

static uint16_t get_with_extra(const char *fetch_site, const char *extra) {
    mediakit_head spec = mediakit_get("/media");
    spec.fetch_site = fetch_site;
    spec.extra = extra;
    return mediakit_status(&spec);
}

static void t_a_get_takes_same_origin_or_a_typed_address(ctest_t *test) {
    CHECK_EQ_U64(test, with_origin(mediakit_origin, "same-origin"), 200);
    CHECK_EQ_U64(test, with_origin(mediakit_origin, "none"), 200);
    CHECK_EQ_U64(test, with_origin(NULL, "same-origin"), 200);
    CHECK_EQ_U64(test, with_origin(NULL, "none"), 200);
    CHECK_EQ_U64(test, get_with_extra("none", NULL), 200);
}

static void t_a_get_refuses_any_other_fetch_site(ctest_t *test) {
    CHECK_EQ_U64(test, with_origin(NULL, "cross-site"), 403);
    CHECK_EQ_U64(test, with_origin(mediakit_origin, "cross-site"), 403);
    CHECK_EQ_U64(test, with_origin(NULL, "same-site"), 403);
    CHECK_EQ_U64(test, with_origin(NULL, "Same-Origin"), 403);
    CHECK_EQ_U64(test, with_origin(NULL, "None"), 403);
    CHECK_EQ_U64(test, with_origin(NULL, "none "), 200);
    CHECK_EQ_U64(test, with_origin(NULL, "nonesuch"), 403);
    CHECK_EQ_U64(test, with_origin(NULL, ""), 403);
}

static uint16_t reading(const char *target, const char *origin, const char *fetch_site) {
    mediakit_head spec = mediakit_get(target);
    spec.origin = origin;
    spec.fetch_site = fetch_site;
    return mediakit_status(&spec);
}

static void t_a_media_file_is_read_without_a_fetch_site(ctest_t *test) {
    CHECK_EQ_U64(test, reading("/media/5", NULL, NULL), 200);
    CHECK_EQ_U64(test, reading("/media/5", mediakit_origin, NULL), 200);
    CHECK_EQ_U64(test, reading("/media/5", NULL, "same-origin"), 200);
    CHECK_EQ_U64(test, reading("/media/5", NULL, "none"), 200);
    CHECK_EQ_U64(test, reading("/media/5", NULL, "same-site"), 403);
    CHECK_EQ_U64(test, reading("/media/5", NULL, "cross-site"), 403);
    CHECK_EQ_U64(test, reading("/media/5", NULL, ""), 403);
    CHECK_EQ_U64(test, reading("/media/5", "https://evil.example.org", NULL), 403);
}

static void t_only_a_media_file_may_leave_the_fetch_site_out(ctest_t *test) {
    const char *const targets[] = {"/media", "/media/app.js", "/media/export/5", "/media/5/original", "/media/open", "/media/5/1", "/media/0", "/media/x"};
    for (size_t index = 0; index < sizeof targets / sizeof targets[0]; index++) {
        CHECK_EQ_U64(test, reading(targets[index], NULL, NULL), 403);
    }
}

static void t_only_the_page_is_opened_from_another_site(ctest_t *test) {
    const char *const strict[] = {"/media/app.js", "/media/5", "/media/export/5", "/media/5/original", "/media/open", "/media/5/1"};
    CHECK_EQ_U64(test, reading("/media", NULL, "cross-site"), 200);
    CHECK_EQ_U64(test, reading("/media", NULL, "same-site"), 200);
    CHECK_EQ_U64(test, reading("/media", "https://evil.example.org", "cross-site"), 403);
    CHECK_EQ_U64(test, reading("/media", NULL, "elsewhere"), 403);
    for (size_t index = 0; index < sizeof strict / sizeof strict[0]; index++) {
        CHECK_EQ_U64(test, reading(strict[index], NULL, "cross-site"), 403);
        CHECK_EQ_U64(test, reading(strict[index], NULL, "same-site"), 403);
    }
}

static void t_the_page_from_another_site_needs_its_token(ctest_t *test) {
    mediakit_head spec = mediakit_get("/media");
    spec.origin = NULL;
    spec.fetch_site = "cross-site";
    spec.token = NULL;
    CHECK_EQ_U64(test, mediakit_status(&spec), 401);
    spec.token = mediakit_email_token;
    spec.method = "POST";
    CHECK_EQ_U64(test, mediakit_status(&spec), 403);
}

static void t_a_media_file_without_a_fetch_site_needs_its_token(ctest_t *test) {
    mediakit_head spec = mediakit_get("/media/5");
    spec.origin = NULL;
    spec.fetch_site = NULL;
    spec.token = NULL;
    CHECK_EQ_U64(test, mediakit_status(&spec), 401);
    spec.token = mediakit_service_token;
    CHECK_EQ_U64(test, mediakit_status(&spec), 403);
    spec.token = mediakit_email_token;
    spec.method = "HEAD";
    CHECK_EQ_U64(test, mediakit_status(&spec), 403);
}

static void t_a_get_refuses_a_repeated_fetch_site(ctest_t *test) {
    CHECK_EQ_U64(test, get_with_extra("same-origin", "Sec-Fetch-Site: same-origin\r\n"), 403);
    CHECK_EQ_U64(test, get_with_extra("none", "Sec-Fetch-Site: none\r\n"), 403);
    CHECK_EQ_U64(test, get_with_extra("none", "sec-fetch-site: cross-site\r\n"), 403);
}

static void t_a_get_origin_when_present_must_equal_the_configured_one(ctest_t *test) {
    const char *const origins[] = {"http://media.example.com", "https://media.example.com/", "https://MEDIA.example.com",
                                   "https://media.example.com.evil.example.org", "null", ""};
    for (size_t index = 0; index < sizeof origins / sizeof origins[0]; index++) {
        CHECK_EQ_U64(test, with_origin(origins[index], "same-origin"), 403);
        CHECK_EQ_U64(test, with_origin(origins[index], "none"), 403);
    }
}

static void t_every_get_route_follows_the_get_rule(ctest_t *test) {
    mediakit_head spec = mediakit_get("/media/app.js");
    spec.origin = NULL;
    spec.fetch_site = "none";
    CHECK_EQ_U64(test, mediakit_status(&spec), 200);
    spec.fetch_site = "cross-site";
    CHECK_EQ_U64(test, mediakit_status(&spec), 403);
    spec.target = "/media";
    spec.fetch_site = "none";
    CHECK_EQ_U64(test, mediakit_status(&spec), 200);
    spec.target = "/media/open";
    CHECK_EQ_U64(test, mediakit_status(&spec), 405);
}

static void t_a_post_or_put_needs_the_origin_and_same_origin(ctest_t *test) {
    const mediakit_head methods[] = {mediakit_post("/media/open", "10"), mediakit_put("/media/4/0", "10")};
    for (size_t index = 0; index < sizeof methods / sizeof methods[0]; index++) {
        CHECK_EQ_U64(test, write_with(methods[index], mediakit_origin, "same-origin"), 200);
        CHECK_EQ_U64(test, write_with(methods[index], NULL, "same-origin"), 403);
        CHECK_EQ_U64(test, write_with(methods[index], "https://media.example.com/", "same-origin"), 403);
        CHECK_EQ_U64(test, write_with(methods[index], mediakit_origin, "none"), 403);
        CHECK_EQ_U64(test, write_with(methods[index], mediakit_origin, "cross-site"), 403);
        CHECK_EQ_U64(test, write_with(methods[index], mediakit_origin, "same-site"), 403);
        CHECK_EQ_U64(test, write_with(methods[index], mediakit_origin, "Same-Origin"), 403);
        CHECK_EQ_U64(test, write_with(methods[index], mediakit_origin, NULL), 403);
    }
}

static void t_another_method_keeps_the_strict_rule(ctest_t *test) {
    mediakit_head spec = mediakit_get("/media");
    spec.method = "HEAD";
    CHECK_EQ_U64(test, mediakit_status(&spec), 405);
    spec.origin = NULL;
    CHECK_EQ_U64(test, mediakit_status(&spec), 403);
    spec.origin = mediakit_origin;
    spec.fetch_site = "none";
    CHECK_EQ_U64(test, mediakit_status(&spec), 403);
}

static void t_the_head_and_the_result_are_wiped(ctest_t *test) {
    mediakit_head spec = mediakit_get("/media");
    media_request request;
    media_head head = {.bytes = built, .len = mediakit_build(&spec, built, sizeof built), .keys = mediakit_keys(), .now_utc = MEDIAKIT_NOW};
    static const unsigned char zero[MEDIAKIT_HEAD_ROOM] = {0};
    CHECK_EQ_U64(test, media_head_check(mediakit_site(), &head, &work, &request), MEDIA_HEAD_ADMITTED);
    CHECK_EQ_MEM(test, built, head.len, zero, head.len);
    CHECK_EQ_MEM(test, &work.result, sizeof work.result, zero, sizeof work.result);
    spec.fetch_site = NULL;
    head.len = mediakit_build(&spec, built, sizeof built);
    CHECK_EQ_U64(test, media_head_check(mediakit_site(), &head, &work, &request), MEDIA_HEAD_REFUSED);
    CHECK_EQ_MEM(test, built, head.len, zero, head.len);
}

static void t_bytes_waiting_for_more_are_untouched(ctest_t *test) {
    mediakit_head spec = mediakit_get("/media");
    media_request request;
    size_t len = mediakit_build(&spec, built, sizeof built);
    media_head head = {.bytes = built, .len = len - 1, .keys = mediakit_keys(), .now_utc = MEDIAKIT_NOW};
    CHECK_EQ_U64(test, media_head_check(mediakit_site(), &head, &work, &request), MEDIA_HEAD_NEED_MORE);
    CHECK_EQ_U64(test, built[0], 'G');
    CHECK_EQ_U64(test, built[len - 2], '\r');
}

static void t_bad_arguments_are_500(ctest_t *test) {
    static media_site site;
    static media_request request;
    site = *mediakit_site();
    media_head head = {.bytes = NULL, .len = 4, .keys = mediakit_keys(), .now_utc = MEDIAKIT_NOW};
    CHECK_EQ_U64(test, media_head_check(&site, &head, &work, &request), MEDIA_HEAD_REFUSED);
    CHECK_EQ_U64(test, request.status, 500);
    CHECK_EQ_U64(test, media_head_check(NULL, &head, &work, &request), MEDIA_HEAD_REFUSED);
    CHECK_EQ_U64(test, media_head_check(&site, NULL, &work, &request), MEDIA_HEAD_REFUSED);
    CHECK_EQ_U64(test, request.status, 500);
    CHECK_EQ_U64(test, media_head_check(&site, &head, &work, NULL), MEDIA_HEAD_REFUSED);
    site.origin = (core_str_t){.ptr = NULL, .len = 0};
    CHECK_EQ_U64(test, check_with(&site, mediakit_keys(), &request), MEDIA_HEAD_REFUSED);
    CHECK_EQ_U64(test, request.status, 500);
    site = *mediakit_site();
    site.token.issuer = core_str_from_cstr("http://media-team.example.com");
    CHECK_EQ_U64(test, check_with(&site, mediakit_keys(), &request), MEDIA_HEAD_REFUSED);
    CHECK_EQ_U64(test, request.status, 500);
    head.bytes = built;
    CHECK_EQ_U64(test, media_head_check(mediakit_site(), &head, NULL, &request), MEDIA_HEAD_REFUSED);
    CHECK_EQ_U64(test, request.status, 500);
}

CTEST_SUITE("media_token",
            {"a_verified_email_is_returned", t_a_verified_email_is_returned},
            {"a_service_token_is_403", t_a_service_token_is_403},
            {"a_missing_or_empty_token_is_401", t_a_missing_or_empty_token_is_401},
            {"a_changed_token_byte_is_401", t_a_changed_token_byte_is_401},
            {"token_times_are_enforced_with_their_allowance", t_token_times_are_enforced_with_their_allowance},
            {"an_unknown_clock_is_401", t_an_unknown_clock_is_401},
            {"missing_or_stale_keys_are_401", t_missing_or_stale_keys_are_401},
            {"a_get_takes_same_origin_or_a_typed_address", t_a_get_takes_same_origin_or_a_typed_address},
            {"a_get_refuses_any_other_fetch_site", t_a_get_refuses_any_other_fetch_site},
            {"a_media_file_is_read_without_a_fetch_site", t_a_media_file_is_read_without_a_fetch_site},
            {"only_a_media_file_may_leave_the_fetch_site_out", t_only_a_media_file_may_leave_the_fetch_site_out},
            {"only_the_page_is_opened_from_another_site", t_only_the_page_is_opened_from_another_site},
            {"the_page_from_another_site_needs_its_token", t_the_page_from_another_site_needs_its_token},
            {"a_media_file_without_a_fetch_site_needs_its_token", t_a_media_file_without_a_fetch_site_needs_its_token},
            {"a_get_refuses_a_repeated_fetch_site", t_a_get_refuses_a_repeated_fetch_site},
            {"a_get_origin_when_present_must_equal_the_configured_one", t_a_get_origin_when_present_must_equal_the_configured_one},
            {"every_get_route_follows_the_get_rule", t_every_get_route_follows_the_get_rule},
            {"a_post_or_put_needs_the_origin_and_same_origin", t_a_post_or_put_needs_the_origin_and_same_origin},
            {"another_method_keeps_the_strict_rule", t_another_method_keeps_the_strict_rule},
            {"the_head_and_the_result_are_wiped", t_the_head_and_the_result_are_wiped},
            {"bytes_waiting_for_more_are_untouched", t_bytes_waiting_for_more_are_untouched},
            {"bad_arguments_are_500", t_bad_arguments_are_500})
