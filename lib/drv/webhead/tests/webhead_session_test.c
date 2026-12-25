#include <limits.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/webhead/tests/webhead_session_kit.h"
#include "lib/drv/webhead/webhead.h"

static const webhead_asked WRITE = {.reading = false};
static const webhead_asked READ = {.reading = true};

static char head[WEBHEAD_KIT_HEAD_ROOM];
static size_t head_len;
static webhead_fields fields;

static bool build_head(const char *origin, const char *fetch_site, const char *token, const char *extra) {
    const char *prefix = token == NULL ? "" : "Cf-Access-Jwt-Assertion: ";
    const char *ending = token == NULL ? "" : "\r\n";
    const char *value = token == NULL ? "" : token;
    int32_t len = snprintf(head, sizeof head, "GET / HTTP/1.1\r\n%s%s%s%s%s%s\r\n", origin, fetch_site, prefix, value, ending, extra);
    if (len <= 0 || len >= WEBHEAD_KIT_HEAD_ROOM) return false;
    head_len = (size_t)len;
    return webhead_scan(mediakit_bytes(head), head_len, &fields) == 0;
}

static bool build_read(const char *token, const char *extra) {
    return build_head("", webhead_kit_same_site, token, extra);
}

static bool build_write(const char *token, const char *extra) {
    return build_head(webhead_kit_own_origin, webhead_kit_same_site, token, extra);
}

static uint16_t ask_plain(webhead_session_world *world, const webhead_asked *asked, int64_t now_utc, bool with_sessions) {
    webhead_signer signer = webhead_session_kit_signer(world, now_utc, with_sessions);
    webhead_session_kit_prepare(world, sizeof world->email);
    return webhead_person_check(&fields, &signer, asked, &world->person);
}

static bool is_empty_person(const webhead_session_world *world) {
    return world->person.email_len == 0 && !world->person.viewer && world->email[0] == '\0';
}

static void t_webhead_a_session_opens_without_an_outside_token(ctest_t *test) {
    webhead_session_world *world = webhead_session_kit_fresh();
    CHECK(test, build_read(NULL, webhead_kit_ana_cookie));
    CHECK_EQ_U64(test, webhead_session_kit_ask(world, &fields, &READ, sizeof world->email), 0);
    CHECK_EQ_STR(test, world->email, mediakit_email);
    CHECK_EQ_U64(test, world->person.email_len, 15);
    CHECK(test, !world->person.viewer);
    CHECK(test, build_write(NULL, webhead_kit_ana_cookie));
    CHECK_EQ_U64(test, webhead_session_kit_ask(world, &fields, &WRITE, sizeof world->email), 0);
    CHECK_EQ_STR(test, world->email, mediakit_email);
    CHECK_EQ_U64(test, world->person.email_len, 15);
    CHECK(test, !world->person.viewer);
}

static void t_webhead_without_sessions_nothing_changes(ctest_t *test) {
    webhead_session_world *world = webhead_session_kit_fresh();
    CHECK(test, build_read(NULL, webhead_kit_ana_cookie));
    CHECK_EQ_U64(test, ask_plain(world, &READ, MEDIAKIT_NOW, false), 401);
    CHECK(test, build_read(mediakit_email_token, webhead_kit_ana_cookie));
    CHECK_EQ_U64(test, ask_plain(world, &READ, MEDIAKIT_NOW, false), 0);
    CHECK(test, build_head(webhead_kit_own_origin, webhead_kit_same_site, mediakit_email_token,
                           "Cookie: a=1\r\nCookie: b=2\r\n"));
    CHECK_EQ_U64(test, ask_plain(world, &WRITE, MEDIAKIT_NOW, false), 0);
    CHECK_EQ_U64(test, webhead_single_check(&fields, true), 0);
    CHECK_EQ_U64(test, webhead_single_check(&fields, false), 0);
    CHECK_EQ_U64(test, world->used_calls, 0);
    CHECK_EQ_U64(test, world->address_calls, 0);
}

static void t_webhead_token_and_session_of_one_person_pass(ctest_t *test) {
    webhead_session_world *world = webhead_session_kit_fresh();
    CHECK(test, build_read(mediakit_email_token, webhead_kit_ana_cookie));
    CHECK_EQ_U64(test, webhead_session_kit_ask(world, &fields, &READ, sizeof world->email), 0);
    CHECK_EQ_STR(test, world->email, mediakit_email);
    world->ana_address = "ANA@Example.COM";
    CHECK_EQ_U64(test, webhead_session_kit_ask(world, &fields, &READ, sizeof world->email), 0);
    CHECK_EQ_STR(test, world->email, mediakit_email);
}

static void t_webhead_token_and_session_of_two_people_are_refused(ctest_t *test) {
    webhead_session_world *world = webhead_session_kit_fresh();
    CHECK(test, build_read(mediakit_email_token, webhead_kit_boris_cookie));
    CHECK_EQ_U64(test, webhead_session_kit_ask(world, &fields, &READ, sizeof world->email), 403);
    CHECK(test, is_empty_person(world));
    CHECK(test, webhead_session_kit_all_zero(world->email, strlen(mediakit_email) + 1u));
    CHECK(test, build_write(mediakit_email_token, webhead_kit_boris_cookie));
    CHECK_EQ_U64(test, webhead_session_kit_ask(world, &fields, &WRITE, sizeof world->email), 403);
    CHECK(test, is_empty_person(world));
    CHECK(test, webhead_session_kit_all_zero(world->email, strlen(mediakit_email) + 1u));
}

static void t_webhead_a_bad_token_beside_a_good_session_is_refused(ctest_t *test) {
    webhead_session_world *world = webhead_session_kit_fresh();
    CHECK(test, build_read("not.a.token", webhead_kit_ana_cookie));
    CHECK_EQ_U64(test, webhead_session_kit_ask(world, &fields, &READ, sizeof world->email), 401);
    CHECK(test, build_read(mediakit_email_token,
                           "Cf-Access-Jwt-Assertion: second\r\n"
                           "Cookie: __Host-door=AAECAwQFBgcICQoLDA0ODxAREhMUFRYXGBkaGxwdHh8\r\n"));
    CHECK_EQ_U64(test, webhead_session_kit_ask(world, &fields, &READ, sizeof world->email), 401);
    CHECK(test, build_read(mediakit_service_token, webhead_kit_ana_cookie));
    CHECK_EQ_U64(test, webhead_session_kit_ask(world, &fields, &READ, sizeof world->email), 403);
    CHECK_EQ_U64(test, world->address_calls, 0);
}

static void t_webhead_a_token_alone_stays_good(ctest_t *test) {
    webhead_session_world *world = webhead_session_kit_fresh();
    CHECK(test, build_read(mediakit_email_token, ""));
    CHECK_EQ_U64(test, webhead_session_kit_ask(world, &fields, &READ, sizeof world->email), 0);
    CHECK(test, build_read(mediakit_email_token, "Cookie: a=b\r\n"));
    CHECK_EQ_U64(test, webhead_session_kit_ask(world, &fields, &READ, sizeof world->email), 0);
    world->sessions.rows[0].until_us = INT64_C(1765000200999999);
    CHECK(test, build_read(mediakit_email_token, webhead_kit_ana_cookie));
    CHECK_EQ_U64(test, webhead_session_kit_ask(world, &fields, &READ, sizeof world->email), 0);
}

static void t_webhead_neither_gives_401(ctest_t *test) {
    webhead_session_world *world = webhead_session_kit_fresh();
    CHECK(test, build_read(NULL, ""));
    CHECK_EQ_U64(test, webhead_session_kit_ask(world, &fields, &READ, sizeof world->email), 401);
    CHECK(test, build_read(NULL, "Cookie: a=b\r\n"));
    CHECK_EQ_U64(test, webhead_session_kit_ask(world, &fields, &READ, sizeof world->email), 401);
    CHECK(test, build_read(NULL, "Cookie: __Host-door=AAECAwQFBgcICQoLDA0ODxAREhMUFRYXGBkaGxwdHh\r\n"));
    CHECK_EQ_U64(test, webhead_session_kit_ask(world, &fields, &READ, sizeof world->email), 401);
    CHECK(test, build_read(NULL, "Cookie: __Host-door=ZGVmZ2hpamtsbW5vcHFyc3R1dnd4eXp7fH1-f4CBgoM\r\n"));
    CHECK_EQ_U64(test, webhead_session_kit_ask(world, &fields, &READ, sizeof world->email), 401);
}

static void t_webhead_a_foreign_origin_with_a_good_session_changes_nothing(ctest_t *test) {
    webhead_session_world *world = webhead_session_kit_fresh();
    const char *other = "Origin: https://other.example.org\r\n";
    CHECK(test, build_head(other, webhead_kit_same_site, NULL, webhead_kit_ana_cookie));
    CHECK_EQ_U64(test, webhead_session_kit_ask(world, &fields, &READ, sizeof world->email), 403);
    CHECK_EQ_U64(test, webhead_session_kit_ask(world, &fields, &WRITE, sizeof world->email), 403);
    CHECK(test, build_head("", webhead_kit_same_site, NULL, webhead_kit_ana_cookie));
    CHECK_EQ_U64(test, webhead_session_kit_ask(world, &fields, &WRITE, sizeof world->email), 403);
    CHECK(test, build_head(webhead_kit_own_origin, "Sec-Fetch-Site: cross-site\r\n", NULL, webhead_kit_ana_cookie));
    CHECK_EQ_U64(test, webhead_session_kit_ask(world, &fields, &WRITE, sizeof world->email), 403);
    CHECK_EQ_U64(test, world->used_calls, 0);
    CHECK_EQ_U64(test, world->address_calls, 0);
    CHECK(test, is_empty_person(world));
}

static void t_webhead_the_cookie_twice_opens_nothing(ctest_t *test) {
    webhead_session_world *world = webhead_session_kit_fresh();
    CHECK(test, build_read(NULL,
                           "Cookie: __Host-door=AAECAwQFBgcICQoLDA0ODxAREhMUFRYXGBkaGxwdHh8\r\n"
                           "Cookie: __Host-door=AAECAwQFBgcICQoLDA0ODxAREhMUFRYXGBkaGxwdHh8\r\n"));
    CHECK_EQ_U64(test, webhead_session_kit_ask(world, &fields, &READ, sizeof world->email), 401);
    CHECK(test, build_read(NULL,
                           "Cookie: __Host-door=AAECAwQFBgcICQoLDA0ODxAREhMUFRYXGBkaGxwdHh8; "
                           "__Host-door=AAECAwQFBgcICQoLDA0ODxAREhMUFRYXGBkaGxwdHh8\r\n"));
    CHECK_EQ_U64(test, webhead_session_kit_ask(world, &fields, &READ, sizeof world->email), 401);
}

static void t_webhead_a_session_ends_in_time(ctest_t *test) {
    webhead_session_world *world = webhead_session_kit_fresh();
    CHECK(test, build_read(NULL, webhead_kit_ana_cookie));
    world->sessions.rows[0].until_us = INT64_C(1765000200999999);
    CHECK_EQ_U64(test, webhead_session_kit_ask(world, &fields, &READ, sizeof world->email), 401);
    world->sessions.rows[0].until_us = INT64_C(1765000201000000);
    CHECK_EQ_U64(test, webhead_session_kit_ask(world, &fields, &READ, sizeof world->email), 0);
}

static void t_webhead_without_a_time_nobody_is_known(ctest_t *test) {
    webhead_session_world *world = webhead_session_kit_fresh();
    CHECK(test, build_read(NULL, webhead_kit_ana_cookie));
    CHECK_EQ_U64(test, ask_plain(world, &READ, 0, true), 401);
    CHECK_EQ_U64(test, ask_plain(world, &READ, -1, true), 401);
    CHECK_EQ_U64(test, ask_plain(world, &READ, INT64_C(9223372036854), true), 401);
    world->sessions.rows[0].until_us = INT64_MAX;
    CHECK_EQ_U64(test, ask_plain(world, &READ, INT64_C(9223372036853), true), 0);
}

static void t_webhead_a_session_in_use_is_told(ctest_t *test) {
    webhead_session_world *world = webhead_session_kit_fresh();
    CHECK(test, build_read(NULL, webhead_kit_ana_cookie));
    CHECK_EQ_U64(test, webhead_session_kit_ask(world, &fields, &READ, sizeof world->email), 0);
    CHECK_EQ_U64(test, world->used_calls, 0);
    world->sessions.rows[0].until_us = webhead_kit_kept_end_us;
    CHECK_EQ_U64(test, webhead_session_kit_ask(world, &fields, &READ, sizeof world->email), 0);
    CHECK_EQ_U64(test, world->used_calls, 1);
    CHECK_EQ_U64(test, world->used_session, WEBHEAD_KIT_ANA_SESSION);
}

static void check_bad_address(ctest_t *test, webhead_session_world *world) {
    CHECK(test, build_read(NULL, webhead_kit_ana_cookie));
    CHECK_EQ_U64(test, webhead_session_kit_ask(world, &fields, &READ, sizeof world->email), 401);
    CHECK(test, build_read(mediakit_email_token, webhead_kit_ana_cookie));
    CHECK_EQ_U64(test, webhead_session_kit_ask(world, &fields, &READ, sizeof world->email), 0);
}

static void t_webhead_an_address_that_cannot_be_used_is_nobody(ctest_t *test) {
    webhead_session_world *world = webhead_session_kit_fresh();
    world->address_ok = false;
    check_bad_address(test, world);
    world->address_ok = true;
    world->use_len_override = true;
    world->len_override = 0;
    check_bad_address(test, world);
    world->len_override = 255;
    check_bad_address(test, world);
    world->use_len_override = false;
    world->ana_address = "anaexample.com";
    check_bad_address(test, world);
    world->ana_address = "ana@exam ple.com";
    check_bad_address(test, world);
}

static void t_webhead_the_address_fits_its_room(ctest_t *test) {
    webhead_session_world *world = webhead_session_kit_fresh();
    CHECK(test, build_read(NULL, webhead_kit_ana_cookie));
    CHECK_EQ_U64(test, webhead_session_kit_ask(world, &fields, &READ, 16), 0);
    CHECK_EQ_U64(test, webhead_session_kit_ask(world, &fields, &READ, 15), 403);
    CHECK_EQ_U64(test, webhead_session_kit_ask(world, &fields, &READ, 0), 403);
    CHECK(test, world->email[0] == 'x');
}

static void t_webhead_a_site_of_our_own_needs_no_outside(ctest_t *test) {
    webhead_session_world *world = webhead_session_kit_fresh();
    world->site.token = (edgetoken_config_t){0};
    CHECK(test, build_read(NULL, webhead_kit_ana_cookie));
    CHECK_EQ_U64(test, webhead_session_kit_ask(world, &fields, &READ, sizeof world->email), 0);
    CHECK(test, build_read("not.a.token", webhead_kit_ana_cookie));
    CHECK_EQ_U64(test, webhead_session_kit_ask(world, &fields, &READ, sizeof world->email), 0);
    CHECK(test, build_read(mediakit_email_token, ""));
    CHECK_EQ_U64(test, webhead_session_kit_ask(world, &fields, &READ, sizeof world->email), 401);
}

static void check_broken_sessions(ctest_t *test, webhead_session_world *world) {
    webhead_sessions no_address = world->wire;
    sessioncheck_setup no_used = world->setup;
    webhead_sessions wire_no_used = world->wire;
    webhead_sessions no_setup = world->wire;
    no_address.address = NULL;
    no_setup.setup = NULL;
    no_used.used = NULL;
    wire_no_used.setup = &no_used;
    CHECK(test, !webhead_site_sound(&world->site, &no_address));
    CHECK(test, !webhead_site_sound(&world->site, &no_setup));
    CHECK(test, !webhead_site_sound(&world->site, &wire_no_used));
}

static void t_webhead_a_setup_with_neither_is_refused(ctest_t *test) {
    webhead_session_world *world = webhead_session_kit_fresh();
    webhead_site own_site = {.origin = world->site.origin};
    webhead_site half_site = {.origin = world->site.origin, .token = {.issuer = world->site.token.issuer}};
    webhead_site no_origin = {.token = world->site.token};
    CHECK(test, webhead_site_sound(&world->site, NULL));
    CHECK(test, webhead_site_sound(&own_site, &world->wire));
    CHECK(test, webhead_site_sound(&world->site, &world->wire));
    CHECK(test, !webhead_site_sound(&own_site, NULL));
    CHECK(test, !webhead_site_sound(&half_site, &world->wire));
    check_broken_sessions(test, world);
    CHECK(test, !webhead_site_sound(&no_origin, &world->wire));
    world->site = own_site;
    CHECK(test, build_read(NULL, webhead_kit_ana_cookie));
    CHECK_EQ_U64(test, ask_plain(world, &READ, MEDIAKIT_NOW, false), 401);
}

static void t_webhead_the_viewer_is_no_person(ctest_t *test) {
    webhead_session_world *world = webhead_session_kit_fresh();
    CHECK(test, webhead_session_kit_viewer(world));
    CHECK(test, build_read(mediakit_service_token, ""));
    CHECK_EQ_U64(test, webhead_session_kit_ask(world, &fields, &READ, sizeof world->email), 0);
    CHECK(test, world->person.viewer);
    CHECK(test, build_read(mediakit_service_token, webhead_kit_ana_cookie));
    CHECK_EQ_U64(test, webhead_session_kit_ask(world, &fields, &READ, sizeof world->email), 403);
    CHECK(test, !world->person.viewer);
}

static void t_webhead_the_scratch_is_wiped(ctest_t *test) {
    webhead_session_world *world = webhead_session_kit_fresh();
    CHECK(test, build_read(NULL, webhead_kit_ana_cookie));
    CHECK_EQ_U64(test, webhead_session_kit_ask(world, &fields, &READ, sizeof world->email), 0);
    CHECK(test, webhead_session_kit_all_zero(world->scratch, sizeof world->scratch));
    CHECK(test, build_read(NULL, "Cookie: __Host-door=ZGVmZ2hpamtsbW5vcHFyc3R1dnd4eXp7fH1-f4CBgoM\r\n"));
    CHECK_EQ_U64(test, webhead_session_kit_ask(world, &fields, &READ, sizeof world->email), 401);
    CHECK(test, webhead_session_kit_all_zero(world->scratch, sizeof world->scratch));
    CHECK(test, build_read(mediakit_email_token, webhead_kit_boris_cookie));
    CHECK_EQ_U64(test, webhead_session_kit_ask(world, &fields, &READ, sizeof world->email), 403);
    CHECK(test, webhead_session_kit_all_zero(world->scratch, sizeof world->scratch));
    CHECK(test, webhead_session_kit_all_zero(&world->result, sizeof world->result));
}

static void t_webhead_the_wipe_takes_the_cookie(ctest_t *test) {
    static edgetoken_result_t result;
    static unsigned char raw[WEBHEAD_KIT_HEAD_ROOM];
    CHECK(test, build_read(NULL, webhead_kit_ana_cookie));
    memcpy(raw, head, head_len);
    memset(&result, 7, sizeof result);
    webhead_wipe(raw, head_len, &result);
    CHECK(test, webhead_session_kit_all_zero(raw, head_len));
}

CTEST_SUITE("webhead_session",
            {"a_session_opens_without_an_outside_token", t_webhead_a_session_opens_without_an_outside_token},
            {"without_sessions_nothing_changes", t_webhead_without_sessions_nothing_changes},
            {"token_and_session_of_one_person_pass", t_webhead_token_and_session_of_one_person_pass},
            {"token_and_session_of_two_people_are_refused", t_webhead_token_and_session_of_two_people_are_refused},
            {"a_bad_token_beside_a_good_session_is_refused", t_webhead_a_bad_token_beside_a_good_session_is_refused},
            {"a_token_alone_stays_good", t_webhead_a_token_alone_stays_good},
            {"neither_gives_401", t_webhead_neither_gives_401},
            {"a_foreign_origin_with_a_good_session_changes_nothing", t_webhead_a_foreign_origin_with_a_good_session_changes_nothing},
            {"the_cookie_twice_opens_nothing", t_webhead_the_cookie_twice_opens_nothing},
            {"a_session_ends_in_time", t_webhead_a_session_ends_in_time},
            {"without_a_time_nobody_is_known", t_webhead_without_a_time_nobody_is_known},
            {"a_session_in_use_is_told", t_webhead_a_session_in_use_is_told},
            {"an_address_that_cannot_be_used_is_nobody", t_webhead_an_address_that_cannot_be_used_is_nobody},
            {"the_address_fits_its_room", t_webhead_the_address_fits_its_room},
            {"a_site_of_our_own_needs_no_outside", t_webhead_a_site_of_our_own_needs_no_outside},
            {"a_setup_with_neither_is_refused", t_webhead_a_setup_with_neither_is_refused},
            {"the_viewer_is_no_person", t_webhead_the_viewer_is_no_person},
            {"the_scratch_is_wiped", t_webhead_the_scratch_is_wiped},
            {"the_wipe_takes_the_cookie", t_webhead_the_wipe_takes_the_cookie})
