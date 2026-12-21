#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/viber/tests/viber_bench.h"

static posting_content_view image_view;
static viber_capture_out image_cap;
static char image_long_url[2002];

static void viber_image_setup(const char *text, const char *url) {
    viber_bench_init_view(&image_view, 50, 1, text);
    viber_bench_set_desc(&image_view, true);
    viber_bench_set_member(&image_view, "admin-member-01=");
    viber_bench_set_pic(&image_view, url);
}

static void viber_image_check_refused_result(ctest_t *test, const outcall_result *result,
                                             const channels_done_arg *done, uint32_t expected_code) {
    CHECK_EQ_U64(test, result->outcome, 1);
    CHECK_EQ_U64(test, result->exchanged, 0);
    CHECK_EQ_U64(test, result->http_status, 0);
    CHECK_EQ_U64(test, done->flags, 2);
    CHECK_EQ_U64(test, done->error_code, expected_code);
}

static void viber_image_run_refused(ctest_t *test, const char *url, uint32_t expected_code) {
    outcall_go request;
    outcall_result result;
    channels_done_arg done;
    viber_image_setup("Poster caption", url);
    viber_bench_init_go(&request, 50, 2, 1);
    viber_bench_run_request(&image_view, &request, &image_cap);
    CHECK_EQ_U64(test, image_cap.count, 1);
    CHECK_EQ_U64(test, image_cap.first_kind, CHANNELS_OUTCALL_RESULT);
    CHECK_EQ_U64(test, image_cap.kind, CHANNELS_OUTCALL_RESULT);
    memcpy(&result, image_cap.bytes, sizeof result);
    memcpy(&done, result.done_arg, sizeof done);
    viber_image_check_refused_result(test, &result, &done, expected_code);
}

static void t_non_jpeg_reference_is_refused_before_any_call(ctest_t *test) {
    viber_image_run_refused(test, "https://media.example.test/poster.png", 2);
    viber_image_setup("Poster caption", "https://media.example.test/poster.png");
    CHECK_EQ_U64(test, viber_request_check_image(&image_view, &image_view.desc), VIBER_IMAGE_NOT_JPEG);
    CHECK_EQ_U64(test, viber_request_image_refusal(VIBER_IMAGE_NOT_JPEG), 2);
}

static void t_oversize_reference_is_refused_before_any_call(ctest_t *test) {
    viber_bench_init_view(&image_view, 51, 1, "Poster caption");
    viber_bench_set_desc(&image_view, true);
    viber_bench_set_member(&image_view, "admin-member-01=");
    image_view.image_count = 1u;
    image_view.images[0].has_url = 1u;
    image_view.images[0].url_len = 2001u;
    CHECK_EQ_U64(test, viber_request_check_image(&image_view, &image_view.desc),
                 VIBER_IMAGE_REFERENCE_OVER_LIMIT);
    CHECK_EQ_U64(test, viber_request_image_refusal(VIBER_IMAGE_REFERENCE_OVER_LIMIT), 3);
}

static void t_picture_reference_url_limit_is_2000_bytes(ctest_t *test) {
    static const char prefix[] = "https://media.example.test/";
    size_t prefix_len = sizeof prefix - 1u;
    memset(image_long_url, 'a', sizeof image_long_url);
    memcpy(image_long_url, prefix, prefix_len);
    memcpy(image_long_url + 1996, ".jpg", 4u);
    image_long_url[2000] = '\0';
    CHECK(test, viber_request_valid_picture_url(core_str_from_cstr(image_long_url), 2000));
    image_long_url[1996] = 'a';
    memcpy(image_long_url + 1997, ".jpg", 4u);
    image_long_url[2001] = '\0';
    CHECK(test, !viber_request_valid_picture_url(core_str_from_cstr(image_long_url), 2000));
}

static void t_more_references_than_descriptor_allows_are_refused_before_call(ctest_t *test) {
    outcall_go request;
    outcall_result result;
    channels_done_arg done;
    viber_image_setup("Poster caption", "https://media.example.test/poster.jpg");
    image_view.image_count = 2u;
    viber_bench_init_go(&request, 50, 2, 1);
    viber_bench_run_request(&image_view, &request, &image_cap);
    CHECK_EQ_U64(test, image_cap.count, 1);
    CHECK_EQ_U64(test, image_cap.kind, CHANNELS_OUTCALL_RESULT);
    memcpy(&result, image_cap.bytes, sizeof result);
    memcpy(&done, result.done_arg, sizeof done);
    viber_image_check_refused_result(test, &result, &done, 3);
}

static void t_descriptor_without_jpeg_refuses_picture_before_any_call(ctest_t *test) {
    outcall_go request;
    outcall_result result;
    channels_done_arg done;
    viber_image_setup("Poster caption", "https://media.example.test/poster.jpg");
    image_view.desc.media_formats = EDITORIAL_MEDIA_PNG;
    CHECK_EQ_U64(test, viber_request_check_image(&image_view, &image_view.desc),
                 VIBER_IMAGE_FORMAT_NOT_ACCEPTED);
    CHECK_EQ_U64(test, viber_request_image_refusal(VIBER_IMAGE_FORMAT_NOT_ACCEPTED), 2);
    viber_bench_init_go(&request, 50, 2, 1);
    viber_bench_run_request(&image_view, &request, &image_cap);
    CHECK_EQ_U64(test, image_cap.count, 1);
    CHECK_EQ_U64(test, image_cap.kind, CHANNELS_OUTCALL_RESULT);
    memcpy(&result, image_cap.bytes, sizeof result);
    memcpy(&done, result.done_arg, sizeof done);
    viber_image_check_refused_result(test, &result, &done, 2);
}

static void t_good_jpeg_reference_is_sent_as_before(ctest_t *test) {
    outcall_go request;
    viber_image_setup("Poster caption", "https://media.example.test/poster.jpg");
    CHECK_EQ_U64(test, viber_request_check_image(&image_view, &image_view.desc), VIBER_IMAGE_OK);
    viber_bench_init_go(&request, 50, 2, 1);
    viber_bench_run_request(&image_view, &request, &image_cap);
    CHECK_EQ_U64(test, image_cap.count, 1);
    CHECK_EQ_U64(test, image_cap.kind, CHANNELS_OUTCALL_REQUEST_HEADERS);
}

CTEST_SUITE("viber_request_image",
            {"non_jpeg_reference_is_refused_before_any_call",
             t_non_jpeg_reference_is_refused_before_any_call},
            {"oversize_reference_is_refused_before_any_call",
             t_oversize_reference_is_refused_before_any_call},
            {"picture_reference_url_limit_is_2000_bytes",
             t_picture_reference_url_limit_is_2000_bytes},
            {"more_references_than_descriptor_allows_are_refused_before_call",
             t_more_references_than_descriptor_allows_are_refused_before_call},
            {"descriptor_without_jpeg_refuses_picture_before_any_call",
             t_descriptor_without_jpeg_refuses_picture_before_any_call},
            {"good_jpeg_reference_is_sent_as_before", t_good_jpeg_reference_is_sent_as_before})
