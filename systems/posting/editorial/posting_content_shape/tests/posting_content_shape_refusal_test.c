#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "posting_content_shape_support.h"

static void t_pcshape_refuses_null_arguments(ctest_t *test) {
    pcshape_test_seed_base();
    memset(&pcshape_test_out, 0x5Au, sizeof pcshape_test_out);
    CHECK(test, !posting_content_shape(NULL, pcshape_test_pub_id, &pcshape_test_req, &pcshape_test_out));
    CHECK_EQ_U64(test, pcshape_test_out.has_text, 0x5Au);
    CHECK(test, !posting_content_shape(&pcshape_test_state, NULL, &pcshape_test_req, &pcshape_test_out));
    CHECK_EQ_U64(test, pcshape_test_out.has_text, 0x5Au);
    CHECK(test, !posting_content_shape(&pcshape_test_state, pcshape_test_pub_id, NULL, &pcshape_test_out));
    CHECK_EQ_U64(test, pcshape_test_out.has_text, 0x5Au);
    CHECK(test, !posting_content_shape(&pcshape_test_state, pcshape_test_pub_id, &pcshape_test_req, NULL));
    pcshape_test_req.event_work = NULL;
    CHECK(test, !posting_content_shape(&pcshape_test_state, pcshape_test_pub_id, &pcshape_test_req,
                                       &pcshape_test_out));
    CHECK_EQ_U64(test, pcshape_test_out.has_text, 0x5Au);
    pcshape_test_req.event_work = &pcshape_test_event;
    pcshape_test_req.limits_work = NULL;
    CHECK(test, !posting_content_shape(&pcshape_test_state, pcshape_test_pub_id, &pcshape_test_req,
                                       &pcshape_test_out));
    CHECK_EQ_U64(test, pcshape_test_out.has_text, 0x5Au);
}

static void t_pcshape_refuses_missing_lookup_and_zeroes_output(ctest_t *test) {
    pcshape_test_seed_base();
    pcshape_test_pub_id[0] ^= 0x80u;
    pcshape_test_check_refused_zeroed(test);
    pcshape_test_seed_base();
    pcshape_test_state.posts[0].used = 0;
    pcshape_test_check_refused_zeroed(test);
    pcshape_test_seed_base();
    pcshape_test_state.pubs[0].revision = 2;
    pcshape_test_check_refused_zeroed(test);
    pcshape_test_seed_base();
    pcshape_test_state.events[0].used = 0;
    pcshape_test_check_refused_zeroed(test);
}

static void t_pcshape_short_description_at_bound_and_one_over(ctest_t *test) {
    pcshape_test_seed_base();
    memset(pcshape_test_state.events[0].short_description_en, 'a', 512);
    pcshape_test_state.events[0].short_description_en_bytes = 512;
    pcshape_test_state.channels[0].desc.text_max_chars = 8192;
    CHECK(test, pcshape_test_run());
    CHECK_EQ_U64(test, pcshape_test_out.text_result.status, POST_OK);
    CHECK_EQ_U64(test, pcshape_test_out.title_result.status, POST_OK);
    pcshape_test_seed_base();
    pcshape_test_state.events[0].short_description_en_bytes = 513;
    CHECK(test, pcshape_test_run());
    CHECK_EQ_U64(test, pcshape_test_out.text_result.status, POST_ERR_BOUND);
    CHECK_EQ_U64(test, pcshape_test_out.title_result.status, POST_ERR_BOUND);
    CHECK_EQ_U64(test, pcshape_test_out.image_result.status, POST_ERR_BOUND);
}

static void t_pcshape_invalid_utf8_is_refused(ctest_t *test) {
    pcshape_test_seed_base();
    pcshape_test_state.events[0].short_description_en[0] = (char)0xFF;
    pcshape_test_state.events[0].short_description_en_bytes = 1;
    CHECK(test, pcshape_test_run());
    CHECK_EQ_U64(test, pcshape_test_out.text_result.status, POST_ERR_UTF8);
    CHECK_EQ_U64(test, pcshape_test_out.title_result.status, POST_ERR_UTF8);
    CHECK_EQ_U64(test, pcshape_test_out.image_result.status, POST_ERR_UTF8);
}

static void t_pcshape_missing_or_out_of_range_core_is_refused(ctest_t *test) {
    pcshape_test_seed_base();
    pcshape_test_state.events[0].has_core = 0;
    CHECK(test, pcshape_test_run());
    CHECK_EQ_U64(test, pcshape_test_out.text_result.status, POST_ERR_DATE);
    CHECK_EQ_U64(test, pcshape_test_out.title_result.status, POST_ERR_DATE);
    CHECK_EQ_U64(test, pcshape_test_out.image_result.status, POST_ERR_DATE);
    pcshape_test_seed_base();
    pcshape_test_state.events[0].start_utc = -1;
    CHECK(test, pcshape_test_run());
    CHECK_EQ_U64(test, pcshape_test_out.text_result.status, POST_ERR_DATE);
}

static void t_pcshape_invalid_image_row_is_refused(ctest_t *test) {
    pcshape_test_seed_base();
    pcshape_test_add_post_variant(0, "portrait");
    pcshape_test_add_image_row(0, 1, "portrait", "http://bad.example.test/p.jpg");
    CHECK(test, pcshape_test_run());
    CHECK_EQ_U64(test, pcshape_test_out.image_result.status, POST_ERR_IMAGE);
    CHECK_EQ_U64(test, pcshape_test_out.text_result.status, POST_ERR_IMAGE);
    pcshape_test_seed_base();
    pcshape_test_add_post_variant(0, "portrait");
    pcshape_test_add_image_row(0, 1, "PORTRAIT", "https://ok.example.test/p.jpg");
    CHECK(test, pcshape_test_run());
    CHECK_EQ_U64(test, pcshape_test_out.image_result.status, POST_ERR_IMAGE);
}

static void t_pcshape_small_buffers_return_space_error(ctest_t *test) {
    pcshape_test_seed_base();
    pcshape_test_req.title_cap = 39;
    CHECK(test, pcshape_test_run());
    CHECK_EQ_U64(test, pcshape_test_out.has_title, 1);
    CHECK_EQ_U64(test, pcshape_test_out.title_result.status, POST_ERR_SPACE);
    CHECK_EQ_U64(test, pcshape_test_out.text_result.status, POST_OK);
    pcshape_test_seed_base();
    pcshape_test_req.text_cap = 199;
    CHECK(test, pcshape_test_run());
    CHECK_EQ_U64(test, pcshape_test_out.has_text, 1);
    CHECK_EQ_U64(test, pcshape_test_out.text_result.status, POST_ERR_SPACE);
    CHECK_EQ_U64(test, pcshape_test_out.title_result.status, POST_OK);
    pcshape_test_seed_base();
    pcshape_test_req.images_cap = 3;
    CHECK(test, pcshape_test_run());
    CHECK_EQ_U64(test, pcshape_test_out.has_images, 0);
}

static void t_pcshape_bad_limits_return_arg_error(ctest_t *test) {
    pcshape_test_seed_base();
    pcshape_test_req.require_variant = 1;
    CHECK(test, pcshape_test_run());
    CHECK_EQ_U64(test, pcshape_test_out.image_result.status, POST_ERR_ARG);
    pcshape_test_seed_base();
    pcshape_test_req.require_variant = 2;
    CHECK(test, pcshape_test_run());
    CHECK_EQ_U64(test, pcshape_test_out.image_result.status, POST_ERR_ARG);
    pcshape_test_seed_base();
    pcshape_test_req.show_prices = 2;
    CHECK(test, pcshape_test_run());
    CHECK_EQ_U64(test, pcshape_test_out.text_result.status, POST_ERR_ARG);
    CHECK_EQ_U64(test, pcshape_test_out.title_result.status, POST_ERR_ARG);
    CHECK_EQ_U64(test, pcshape_test_out.image_result.status, POST_OK);
    pcshape_test_seed_base();
    pcshape_test_state.channels[0].desc.image_min = 2;
    pcshape_test_state.channels[0].desc.image_max = 1;
    CHECK(test, pcshape_test_run());
    CHECK_EQ_U64(test, pcshape_test_out.image_result.status, POST_ERR_ARG);
}

static void t_pcshape_missing_variant_and_image_min_unapprovable(ctest_t *test) {
    pcshape_test_seed_base();
    pcshape_test_add_post_variant(0, "portrait");
    pcshape_test_req.require_variant = 1;
    CHECK(test, pcshape_test_run());
    CHECK_EQ_U64(test, pcshape_test_out.image_result.status, POST_UNAPPROVABLE);
    CHECK_EQ_U64(test, pcshape_test_out.image_result.reason, POST_REASON_MISSING_VARIANT);
    CHECK_EQ_U64(test, pcshape_test_out.image_result.missing_variant, 1);
    CHECK_EQ_U64(test, pcshape_test_out.image_result.approvable, 0);
    CHECK_EQ_U64(test, pcshape_test_out.image_result.count, 0);
    pcshape_test_seed_base();
    pcshape_test_add_post_variant(0, "portrait");
    pcshape_test_state.channels[0].desc.image_min = 1;
    CHECK(test, pcshape_test_run());
    CHECK_EQ_U64(test, pcshape_test_out.image_result.status, POST_UNAPPROVABLE);
    CHECK_EQ_U64(test, pcshape_test_out.image_result.reason, POST_REASON_MISSING_VARIANT);
    CHECK_EQ_U64(test, pcshape_test_out.image_result.missing_variant, 1);
}

static void t_pcshape_image_cut_wins_over_missing_variant(ctest_t *test) {
    pcshape_test_seed_base();
    pcshape_test_add_post_variant(0, "portrait");
    pcshape_test_req.require_variant = 1;
    pcshape_test_state.events[0].images_cut = 1;
    CHECK(test, pcshape_test_run());
    CHECK_EQ_U64(test, pcshape_test_out.image_result.status, POST_UNAPPROVABLE);
    CHECK_EQ_U64(test, pcshape_test_out.image_result.reason, POST_REASON_CUT_FIELD);
    CHECK_EQ_U64(test, pcshape_test_out.image_result.cut_fields_used, POST_CUT_IMAGES);
    CHECK_EQ_U64(test, pcshape_test_out.image_result.missing_variant, 1);
}

static void t_pcshape_cut_fields_block_used_fields_only(ctest_t *test) {
    pcshape_test_seed_base();
    pcshape_test_state.events[0].cut_fields = CALENDAR_CUT_DESCRIPTION_EN | CALENDAR_CUT_SHORT_DESCRIPTION_BG;
    CHECK(test, pcshape_test_run());
    CHECK_EQ_U64(test, pcshape_test_out.text_result.status, POST_OK);
    CHECK_EQ_U64(test, pcshape_test_out.text_result.cut_fields_used, 0);
    CHECK_EQ_U64(test, pcshape_test_out.title_result.status, POST_OK);
    pcshape_test_seed_base();
    pcshape_test_state.events[0].cut_fields =
        CALENDAR_CUT_DJS | CALENDAR_CUT_SHORT_DESCRIPTION_EN | CALENDAR_CUT_DRESS_CODE;
    CHECK(test, pcshape_test_run());
    CHECK_EQ_U64(test, pcshape_test_out.text_result.status, POST_UNAPPROVABLE);
    CHECK_EQ_U64(test, pcshape_test_out.text_result.reason, POST_REASON_CUT_FIELD);
    CHECK_EQ_U64(test, pcshape_test_out.text_result.cut_fields_used,
                 POST_CUT_DJS | POST_CUT_SHORT_EN | POST_CUT_DRESS_EN);
    CHECK_EQ_U64(test, pcshape_test_out.title_result.status, POST_OK);
}

static void t_pcshape_ticket_cut_used_only_with_prices(ctest_t *test) {
    pcshape_test_seed_base();
    pcshape_test_state.events[0].tickets_cut = 1;
    CHECK(test, pcshape_test_run());
    CHECK_EQ_U64(test, pcshape_test_out.text_result.cut_fields_used, 0);
    CHECK_EQ_U64(test, pcshape_test_out.text_result.status, POST_OK);
    pcshape_test_seed_base();
    pcshape_test_state.events[0].tickets_cut = 1;
    pcshape_test_req.show_prices = 1;
    CHECK(test, pcshape_test_run());
    CHECK_EQ_U64(test, pcshape_test_out.text_result.cut_fields_used, POST_CUT_TICKETS);
    CHECK_EQ_U64(test, pcshape_test_out.text_result.status, POST_UNAPPROVABLE);
    CHECK_EQ_U64(test, pcshape_test_out.text_result.reason, POST_REASON_CUT_FIELD);
}

static void t_pcshape_image_work_cap_too_small_hides_event_images(ctest_t *test) {
    pcshape_test_seed_base();
    pcshape_test_add_post_variant(0, "portrait");
    pcshape_test_add_image_row(0, 1, "portrait", "https://media.example.test/p.jpg");
    pcshape_test_req.image_work_cap = 0;
    pcshape_test_req.require_variant = 1;
    CHECK(test, pcshape_test_run());
    CHECK_EQ_U64(test, pcshape_test_out.image_result.status, POST_UNAPPROVABLE);
    CHECK_EQ_U64(test, pcshape_test_out.image_result.reason, POST_REASON_MISSING_VARIANT);
    CHECK_EQ_U64(test, pcshape_test_out.image_result.count, 0);
}

CTEST_SUITE("posting_content_shape_refusal",
            {"refuses_null_arguments", t_pcshape_refuses_null_arguments},
            {"refuses_missing_lookup_and_zeroes_output", t_pcshape_refuses_missing_lookup_and_zeroes_output},
            {"short_description_at_bound_and_one_over", t_pcshape_short_description_at_bound_and_one_over},
            {"invalid_utf8_is_refused", t_pcshape_invalid_utf8_is_refused},
            {"missing_or_out_of_range_core_is_refused", t_pcshape_missing_or_out_of_range_core_is_refused},
            {"invalid_image_row_is_refused", t_pcshape_invalid_image_row_is_refused},
            {"small_buffers_return_space_error", t_pcshape_small_buffers_return_space_error},
            {"bad_limits_return_arg_error", t_pcshape_bad_limits_return_arg_error},
            {"missing_variant_and_image_min_unapprovable", t_pcshape_missing_variant_and_image_min_unapprovable},
            {"image_cut_wins_over_missing_variant", t_pcshape_image_cut_wins_over_missing_variant},
            {"cut_fields_block_used_fields_only", t_pcshape_cut_fields_block_used_fields_only},
            {"ticket_cut_used_only_with_prices", t_pcshape_ticket_cut_used_only_with_prices},
            {"image_work_cap_too_small_hides_event_images", t_pcshape_image_work_cap_too_small_hides_event_images})
