#include <string.h>

#include "ctest/ctest.h"
#include "systems/inbox/sources/reviews_shared/reviews_shared_token.h"

static reviews_shared_token token;
static char filled_room[CRED_BODY_MAX];

static core_str_t secret_of(const void *context, core_str_t name, bool taken) {
    (void)context;
    if (taken) return (core_str_t){NULL, 0};
    if (core_str_eq(name, core_str_from_cstr("GBP_CLIENT_ID"))) return core_str_from_cstr("client one");
    if (core_str_eq(name, core_str_from_cstr("GBP_CLIENT_SECRET"))) return core_str_from_cstr("secret&two");
    if (core_str_eq(name, core_str_from_cstr("GBP_REFRESH_TOKEN"))) return core_str_from_cstr("refresh/three");
    return (core_str_t){NULL, 0};
}

static core_str_t filled(core_str_t template_bytes) {
    core_buf_t room;
    cred_source source = {.lookup = secret_of};
    cred_filled result = {.out = &room, .most = sizeof filled_room};
    if (!core_buf_init(&room, filled_room, sizeof filled_room)) return (core_str_t){NULL, 0};
    if (cred_fill(template_bytes, &source, &result) != CRED_OK) return (core_str_t){NULL, 0};
    return core_buf_str(&room);
}

static core_str_t next_part(uint32_t *place, uint32_t bytes) {
    core_str_t part = {token.tail + *place, bytes};
    *place += bytes;
    return part;
}

static bool built(uint32_t budget_ms) {
    outcall_go going = {.call = 7U, .start_by_us = 100, .deadline_us = 200, .budget_ms = budget_ms, .starts = 3U};
    return reviews_shared_token_build(&going, 41U, &token);
}

static void t_the_request_asks_google_with_the_keys_of_the_posts(ctest_t *test) {
    uint32_t place = 0U;
    CHECK(test, built(5000U));
    CHECK(test, core_str_eq(next_part(&place, token.fixed.method_bytes), core_str_from_cstr("POST")));
    CHECK(test, core_str_eq(next_part(&place, token.fixed.host_bytes), core_str_from_cstr("oauth2.googleapis.com")));
    CHECK(test, core_str_eq(filled(next_part(&place, token.fixed.path_bytes)), core_str_from_cstr("/token")));
    CHECK(test, core_str_eq(next_part(&place, token.fixed.type_bytes),
                            core_str_from_cstr("application/x-www-form-urlencoded")));
    place += token.fixed.capture_bytes;
    CHECK(test, core_str_eq(filled(next_part(&place, token.fixed.body_bytes)),
                            core_str_from_cstr("grant_type=refresh_token&client_id=client%20one"
                                               "&client_secret=secret%26two&refresh_token=refresh%2Fthree")));
    CHECK_EQ_U64(test, place, token.tail_bytes);
}

static void t_the_request_keeps_the_times_and_its_budget_has_a_limit(ctest_t *test) {
    CHECK(test, built(UINT32_MAX));
    CHECK_EQ_U64(test, token.fixed.go_seq, 41U);
    CHECK_EQ_U64(test, token.fixed.starts, 3U);
    CHECK_EQ_I64(test, token.fixed.start_by_us, 100);
    CHECK_EQ_I64(test, token.fixed.deadline_us, 200);
    CHECK_EQ_U64(test, token.fixed.budget_ms, OUTCALL_BUDGET_MAX_MS);
}

static void t_only_the_new_key_leaves_the_answer(ctest_t *test) {
    static const char body[] = "{\"access_token\":\"fake-new-key\",\"expires_in\":3599,\"error\":\"none\"}";
    cred_captured captured;
    uint32_t place = 0U;
    core_str_t rules;
    CHECK(test, built(5000U));
    place = (uint32_t)token.fixed.method_bytes + token.fixed.host_bytes + token.fixed.path_bytes + token.fixed.type_bytes;
    rules = next_part(&place, token.fixed.capture_bytes);
    CHECK_EQ_I64(test, cred_capture(rules, core_str_from_cstr(body), &captured), CRED_OK);
    CHECK_EQ_U64(test, captured.count, 1U);
    CHECK(test, core_str_eq(captured.names[0], core_str_from_cstr("access_token")));
    CHECK(test, core_str_eq(captured.values[0], core_str_from_cstr("fake-new-key")));
    CHECK_EQ_U64(test, captured.plain_count, 2U);
}

static bool path_of(const char *account, const char *location, core_str_t *path) {
    static char room[CRED_PATH_MAX];
    core_buf_t buf;
    static cred_writer writer;
    writer = (cred_writer){.out = &buf};
    reviews_shared_target target = {core_str_from_cstr(account), core_str_from_cstr(location)};
    if (!core_buf_init(&buf, room, sizeof room)) return false;
    if (!reviews_shared_put_target(&writer, target)) return false;
    *path = filled(core_buf_str(&buf));
    return true;
}

static void t_a_path_is_made_of_numbers_only(ctest_t *test) {
    core_str_t path = {NULL, 0};
    CHECK(test, path_of("100001", "200002", &path));
    CHECK(test, core_str_eq(path, core_str_from_cstr("/v4/accounts/100001/locations/200002")));
    CHECK(test, !path_of("", "200002", &path));
    CHECK(test, !path_of("100001", "", &path));
    CHECK(test, !path_of("100001/x", "200002", &path));
    CHECK(test, !path_of("100001", "2000a2", &path));
}

static void t_a_number_has_one_to_32_digits(ctest_t *test) {
    CHECK(test, reviews_shared_number_ok(core_str_from_cstr("7")));
    CHECK(test, reviews_shared_number_ok(core_str_from_cstr("12345678901234567890123456789012")));
    CHECK(test, !reviews_shared_number_ok(core_str_from_cstr("123456789012345678901234567890123")));
    CHECK(test, !reviews_shared_number_ok(core_str_from_cstr("")));
    CHECK(test, !reviews_shared_number_ok(core_str_from_cstr("-7")));
    CHECK(test, !reviews_shared_number_ok(core_str_from_cstr("7 ")));
    CHECK(test, !reviews_shared_number_ok((core_str_t){NULL, 3}));
}

CTEST_SUITE("reviews_shared_token",
            {"the_request_asks_google_with_the_keys_of_the_posts", t_the_request_asks_google_with_the_keys_of_the_posts},
            {"the_request_keeps_the_times_and_its_budget_has_a_limit",
             t_the_request_keeps_the_times_and_its_budget_has_a_limit},
            {"only_the_new_key_leaves_the_answer", t_only_the_new_key_leaves_the_answer},
            {"a_path_is_made_of_numbers_only", t_a_path_is_made_of_numbers_only},
            {"a_number_has_one_to_32_digits", t_a_number_has_one_to_32_digits})
