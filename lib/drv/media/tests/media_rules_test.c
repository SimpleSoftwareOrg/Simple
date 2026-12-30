#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/media/tests/mediakit.h"

static uint16_t status_of(const char *method, const char *target) {
    mediakit_head spec = mediakit_get(target);
    spec.method = method;
    return mediakit_status(&spec);
}

static uint16_t open_with_length(const char *length) {
    mediakit_head spec = mediakit_post("/media/open", length);
    return mediakit_status(&spec);
}

static uint16_t part_with_length(const char *length) {
    mediakit_head spec = mediakit_put("/media/7/2", length);
    return mediakit_status(&spec);
}

static uint16_t open_with_type(const char *type) {
    mediakit_head spec = mediakit_post("/media/open", "40");
    spec.type = type;
    return mediakit_status(&spec);
}

static media_method allowed(const mediakit_head *spec) {
    media_request request;
    if (mediakit_check(spec, &request) != MEDIA_HEAD_REFUSED) return MEDIA_METHOD_OTHER;
    return request.status == 405 ? request.allow : MEDIA_METHOD_OTHER;
}

static void t_each_route_admits_its_method(ctest_t *test) {
    static mediakit_head post;
    static mediakit_head put;
    media_request request;
    post = mediakit_post("/media/3/done", "2");
    put = mediakit_put("/media/3/63", "1048576");
    CHECK_EQ_U64(test, status_of("GET", "/media"), 200);
    CHECK_EQ_U64(test, status_of("GET", "/media/app.js"), 200);
    CHECK_EQ_U64(test, status_of("GET", "/media/4294967295"), 200);
    CHECK_EQ_U64(test, status_of("GET", "/media/export/12"), 200);
    CHECK_EQ_U64(test, status_of("GET", "/media/12/original"), 200);
    CHECK_EQ_U64(test, open_with_length("512"), 200);
    CHECK_EQ_U64(test, mediakit_check(&post, &request), MEDIA_HEAD_ADMITTED);
    CHECK_EQ_U64(test, request.path.route, MEDIA_ROUTE_DONE);
    CHECK_EQ_U64(test, request.method, MEDIA_METHOD_POST);
    CHECK_EQ_U64(test, request.body_bytes, 2);
    CHECK_EQ_U64(test, mediakit_check(&put, &request), MEDIA_HEAD_ADMITTED);
    CHECK_EQ_U64(test, request.path.route, MEDIA_ROUTE_PART);
    CHECK_EQ_U64(test, request.path.number, 3);
    CHECK_EQ_U64(test, request.path.part, 63);
    CHECK_EQ_U64(test, request.method, MEDIA_METHOD_PUT);
    CHECK_EQ_U64(test, request.body_bytes, 1048576);
}

static void t_another_method_is_405_naming_the_allowed_one(ctest_t *test) {
    mediakit_head spec = mediakit_get("/media/open");
    CHECK_EQ_U64(test, status_of("POST", "/media"), 405);
    CHECK_EQ_U64(test, status_of("PUT", "/media/app.js"), 405);
    CHECK_EQ_U64(test, status_of("HEAD", "/media/5"), 405);
    CHECK_EQ_U64(test, status_of("DELETE", "/media/5"), 405);
    CHECK_EQ_U64(test, status_of("DELETE", "/media/export/5"), 405);
    CHECK_EQ_U64(test, status_of("POST", "/media/5/original"), 405);
    CHECK_EQ_U64(test, status_of("get", "/media"), 405);
    CHECK_EQ_U64(test, allowed(&spec), MEDIA_METHOD_POST);
    spec = mediakit_get("/media/5/1");
    CHECK_EQ_U64(test, allowed(&spec), MEDIA_METHOD_PUT);
    spec = mediakit_post("/media/5", "3");
    CHECK_EQ_U64(test, allowed(&spec), MEDIA_METHOD_GET);
    spec = mediakit_put("/media/5/done", "3");
    CHECK_EQ_U64(test, allowed(&spec), MEDIA_METHOD_POST);
    spec = mediakit_post("/media/5/0", "3");
    CHECK_EQ_U64(test, allowed(&spec), MEDIA_METHOD_PUT);
}

static void t_method_numbers_are_pinned(ctest_t *test) {
    CHECK_EQ_U64(test, MEDIA_METHOD_OTHER, 0);
    CHECK_EQ_U64(test, MEDIA_METHOD_GET, 1);
    CHECK_EQ_U64(test, MEDIA_METHOD_POST, 2);
    CHECK_EQ_U64(test, MEDIA_METHOD_PUT, 3);
}

static void t_an_unknown_path_is_404_for_any_method(ctest_t *test) {
    CHECK_EQ_U64(test, status_of("GET", "/media/0"), 404);
    CHECK_EQ_U64(test, status_of("POST", "/media/x"), 404);
    CHECK_EQ_U64(test, status_of("GET", "/mcp"), 404);
    CHECK_EQ_U64(test, status_of("GET", "/media/5?x"), 404);
}

static void t_json_bodies_run_from_1_to_512_bytes(ctest_t *test) {
    CHECK_EQ_U64(test, open_with_length("1"), 200);
    CHECK_EQ_U64(test, open_with_length("512"), 200);
    CHECK_EQ_U64(test, open_with_length("513"), 413);
    CHECK_EQ_U64(test, open_with_length("0"), 400);
    CHECK_EQ_U64(test, open_with_length(NULL), 411);
    CHECK_EQ_U64(test, open_with_length("99999999999999999999999999"), 413);
}

static void t_parts_run_from_1_to_1048576_bytes(ctest_t *test) {
    CHECK_EQ_U64(test, part_with_length("1"), 200);
    CHECK_EQ_U64(test, part_with_length("1048576"), 200);
    CHECK_EQ_U64(test, part_with_length("1048577"), 413);
    CHECK_EQ_U64(test, part_with_length("0"), 400);
    CHECK_EQ_U64(test, part_with_length(NULL), 411);
}

static void t_a_length_that_is_not_plain_digits_is_400(ctest_t *test) {
    CHECK_EQ_U64(test, part_with_length("01"), 400);
    CHECK_EQ_U64(test, part_with_length("+5"), 400);
    CHECK_EQ_U64(test, part_with_length("5 5"), 400);
    CHECK_EQ_U64(test, part_with_length("0x10"), 400);
    CHECK_EQ_U64(test, part_with_length(""), 400);
    CHECK_EQ_U64(test, part_with_length("5,5"), 400);
    CHECK_EQ_U64(test, part_with_length("  77  "), 200);
}

static void t_open_and_done_need_a_json_type(ctest_t *test) {
    mediakit_head done = mediakit_post("/media/8/done", "2");
    CHECK_EQ_U64(test, open_with_type("application/json"), 200);
    CHECK_EQ_U64(test, open_with_type("Application/JSON"), 200);
    CHECK_EQ_U64(test, open_with_type(NULL), 415);
    CHECK_EQ_U64(test, open_with_type("text/plain"), 415);
    CHECK_EQ_U64(test, open_with_type("application/json; charset=utf-8"), 415);
    CHECK_EQ_U64(test, open_with_type("application/jsonx"), 415);
    CHECK_EQ_U64(test, open_with_type("multipart/form-data"), 415);
    done.type = "text/plain";
    CHECK_EQ_U64(test, mediakit_status(&done), 415);
}

static void t_a_part_takes_any_type(ctest_t *test) {
    mediakit_head spec = mediakit_put("/media/7/2", "9");
    spec.type = "text/html";
    CHECK_EQ_U64(test, mediakit_status(&spec), 200);
}

static void t_a_get_with_a_length_is_400(ctest_t *test) {
    mediakit_head spec = mediakit_get("/media/5");
    spec.length = "0";
    CHECK_EQ_U64(test, mediakit_status(&spec), 400);
    spec.length = "10";
    CHECK_EQ_U64(test, mediakit_status(&spec), 400);
}

static void t_transfer_encoding_and_expect_are_400(ctest_t *test) {
    mediakit_head spec = mediakit_put("/media/7/2", "9");
    spec.extra = "Transfer-Encoding: chunked\r\n";
    CHECK_EQ_U64(test, mediakit_status(&spec), 400);
    spec.extra = "Transfer-Encoding: identity\r\n";
    CHECK_EQ_U64(test, mediakit_status(&spec), 400);
    spec.extra = "Expect: 100-continue\r\n";
    CHECK_EQ_U64(test, mediakit_status(&spec), 400);
    spec = mediakit_get("/media");
    spec.extra = "Expect:\r\n";
    CHECK_EQ_U64(test, mediakit_status(&spec), 400);
}

static void t_a_repeated_field_is_400(ctest_t *test) {
    mediakit_head spec = mediakit_put("/media/7/2", "9");
    spec.extra = "Content-Length: 9\r\n";
    CHECK_EQ_U64(test, mediakit_status(&spec), 400);
    spec = mediakit_get("/media");
    spec.extra = "Origin: https://media.example.com\r\n";
    CHECK_EQ_U64(test, mediakit_status(&spec), 400);
    spec.extra = "Cf-Access-Jwt-Assertion: x\r\n";
    CHECK_EQ_U64(test, mediakit_status(&spec), 400);
    spec = mediakit_post("/media/open", "4");
    spec.extra = "Content-Type: application/json\r\n";
    CHECK_EQ_U64(test, mediakit_status(&spec), 400);
    spec.extra = "Sec-Fetch-Site: same-origin\r\n";
    CHECK_EQ_U64(test, mediakit_status(&spec), 400);
    spec = mediakit_put("/media/7/2", "9");
    spec.extra = "Sec-Fetch-Site: same-origin\r\n";
    CHECK_EQ_U64(test, mediakit_status(&spec), 400);
}

static void t_checks_run_in_their_fixed_order(ctest_t *test) {
    mediakit_head spec = mediakit_post("/nowhere", NULL);
    spec.method = "BREW";
    spec.extra = "Expect: 100-continue\r\n";
    spec.origin = "https://elsewhere.example.org";
    spec.token = NULL;
    CHECK_EQ_U64(test, mediakit_status(&spec), 400);
    spec.extra = NULL;
    CHECK_EQ_U64(test, mediakit_status(&spec), 403);
    spec.origin = mediakit_origin;
    CHECK_EQ_U64(test, mediakit_status(&spec), 401);
    spec.token = mediakit_email_token;
    CHECK_EQ_U64(test, mediakit_status(&spec), 404);
    spec.target = "/media/open";
    CHECK_EQ_U64(test, mediakit_status(&spec), 405);
    spec.method = "POST";
    CHECK_EQ_U64(test, mediakit_status(&spec), 411);
    spec.length = "513";
    CHECK_EQ_U64(test, mediakit_status(&spec), 413);
    spec.length = "5";
    spec.type = "text/plain";
    CHECK_EQ_U64(test, mediakit_status(&spec), 415);
}

CTEST_SUITE("media_rules",
            {"each_route_admits_its_method", t_each_route_admits_its_method},
            {"another_method_is_405_naming_the_allowed_one", t_another_method_is_405_naming_the_allowed_one},
            {"method_numbers_are_pinned", t_method_numbers_are_pinned},
            {"an_unknown_path_is_404_for_any_method", t_an_unknown_path_is_404_for_any_method},
            {"json_bodies_run_from_1_to_512_bytes", t_json_bodies_run_from_1_to_512_bytes},
            {"parts_run_from_1_to_1048576_bytes", t_parts_run_from_1_to_1048576_bytes},
            {"a_length_that_is_not_plain_digits_is_400", t_a_length_that_is_not_plain_digits_is_400},
            {"open_and_done_need_a_json_type", t_open_and_done_need_a_json_type},
            {"a_part_takes_any_type", t_a_part_takes_any_type},
            {"a_get_with_a_length_is_400", t_a_get_with_a_length_is_400},
            {"transfer_encoding_and_expect_are_400", t_transfer_encoding_and_expect_are_400},
            {"a_repeated_field_is_400", t_a_repeated_field_is_400},
            {"checks_run_in_their_fixed_order", t_checks_run_in_their_fixed_order})
