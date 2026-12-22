#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/assist/manual/tests/manual_helpers.h"

static const char manual_refusal_pack_images_base[] = "https://media.sample.example/events/one";
static const char manual_refusal_pack_images_long_base[] =
    "https://media.sample.example/events/one/extra-long-segment";

static void manual_refusal_pack_images_accept_portrait(manual_fx_pack_box *box) {
    static core_str_t variants[1];
    variants[0] = core_str_from_cstr("portrait");
    box->req.accepted_variants = variants;
    box->req.accepted_count = 1;
}

static void manual_refusal_pack_images_seed_base(ctest_t *test, manual_fx_pack_box *box) {
    CHECK(test, manual_set_image_base(&box->state.value, manual_refusal_pack_images_base,
                                      manual_fx_short(strlen(manual_refusal_pack_images_base))));
    manual_fx_state_mark(&box->state);
}

static void t_pack_refuses_pick_images_arg_error(ctest_t *test) {
    manual_fx_pack_box *box = manual_fx_pack_slot();
    manual_fx_pack_begin(box, 11, 0, 1500);
    box->req.require_variant = 2;
    CHECK(test, !manual_pack(&box->state.value, &box->req, &box->buf, &box->view));
    CHECK(test, manual_fx_pack_failed(box, ASSIST_REJECTED_BAD_FIELD, POST_ERR_ARG));
    CHECK(test, manual_fx_pack_guard_same(box));
}

static void t_pack_refuses_pick_images_bound_error(ctest_t *test) {
    manual_fx_pack_box *box = manual_fx_pack_slot();
    manual_fx_pack_begin(box, 12, 0, 1500);
    box->desc.image_min = 17;
    CHECK(test, !manual_pack(&box->state.value, &box->req, &box->buf, &box->view));
    CHECK(test, manual_fx_pack_failed(box, ASSIST_REJECTED_BAD_FIELD, POST_ERR_BOUND));
    CHECK(test, manual_fx_pack_guard_same(box));
}

static void t_pack_refuses_pick_images_utf8_error(ctest_t *test) {
    manual_fx_pack_box *box = manual_fx_pack_slot();
    manual_fx_pack_begin(box, 13, 0, 1500);
    box->event.short_description_en = core_str_from_cstr("\xFF");
    CHECK(test, !manual_pack(&box->state.value, &box->req, &box->buf, &box->view));
    CHECK(test, manual_fx_pack_failed(box, ASSIST_REJECTED_BAD_FIELD, POST_ERR_UTF8));
    CHECK(test, manual_fx_pack_guard_same(box));
}

static void t_pack_refuses_pick_images_date_error(ctest_t *test) {
    manual_fx_pack_box *box = manual_fx_pack_slot();
    manual_fx_pack_begin(box, 14, 0, 1500);
    box->event.start_local.month = 0;
    CHECK(test, !manual_pack(&box->state.value, &box->req, &box->buf, &box->view));
    CHECK(test, manual_fx_pack_failed(box, ASSIST_REJECTED_BAD_FIELD, POST_ERR_DATE));
    CHECK(test, manual_fx_pack_guard_same(box));
}

static void t_pack_refuses_pick_images_image_error(ctest_t *test) {
    manual_fx_pack_box *box = manual_fx_pack_slot();
    manual_fx_pack_begin(box, 15, 0, 1500);
    box->images[0].variant_len = 0;
    CHECK(test, !manual_pack(&box->state.value, &box->req, &box->buf, &box->view));
    CHECK(test, manual_fx_pack_failed(box, ASSIST_REJECTED_BAD_FIELD, POST_ERR_IMAGE));
    CHECK(test, manual_fx_pack_guard_same(box));
}

static void t_pack_refuses_pick_images_space_error(ctest_t *test) {
    manual_fx_pack_box *box = manual_fx_pack_slot();
    manual_fx_pack_begin(box, 16, 0, 0);
    box->buf.picked_cap = 15;
    CHECK(test, !manual_pack(&box->state.value, &box->req, &box->buf, &box->view));
    CHECK(test, manual_fx_pack_failed(box, ASSIST_REJECTED_BAD_FIELD, POST_ERR_SPACE));
    CHECK(test, manual_fx_pack_guard_same(box));
}

static void t_pack_refuses_missing_image_base(ctest_t *test) {
    manual_fx_pack_box *box = manual_fx_pack_slot();
    manual_fx_pack_begin(box, 17, 0, 0);
    manual_refusal_pack_images_accept_portrait(box);
    CHECK(test, !manual_pack(&box->state.value, &box->req, &box->buf, &box->view));
    CHECK(test, manual_fx_pack_failed(box, ASSIST_REJECTED_BAD_FIELD, POST_ERR_IMAGE));
    CHECK(test, manual_fx_pack_guard_same(box));
}

static void t_pack_refuses_images_scratch_missing(ctest_t *test) {
    manual_fx_pack_box *box = manual_fx_pack_slot();
    manual_fx_pack_begin(box, 18, 0, 0);
    manual_refusal_pack_images_accept_portrait(box);
    manual_refusal_pack_images_seed_base(test, box);
    box->buf.images = NULL;
    CHECK(test, !manual_pack(&box->state.value, &box->req, &box->buf, &box->view));
    CHECK(test, manual_fx_pack_failed(box, ASSIST_REJECTED_BAD_FIELD, POST_ERR_SPACE));
    box->buf.images = box->pack_images;
    box->buf.images_cap = 1;
    CHECK(test, !manual_pack(&box->state.value, &box->req, &box->buf, &box->view));
    CHECK(test, manual_fx_pack_failed(box, ASSIST_REJECTED_BAD_FIELD, POST_ERR_SPACE));
    box->buf.images_cap = 8;
    box->buf.url_buf = NULL;
    CHECK(test, !manual_pack(&box->state.value, &box->req, &box->buf, &box->view));
    CHECK(test, manual_fx_pack_failed(box, ASSIST_REJECTED_BAD_FIELD, POST_ERR_SPACE));
    CHECK(test, manual_fx_pack_guard_same(box));
}

static void t_pack_refuses_url_buffer_too_small_for_first(ctest_t *test) {
    manual_fx_pack_box *box = manual_fx_pack_slot();
    manual_fx_pack_begin(box, 19, 0, 0);
    manual_refusal_pack_images_accept_portrait(box);
    manual_refusal_pack_images_seed_base(test, box);
    box->buf.url_cap = 4;
    CHECK(test, !manual_pack(&box->state.value, &box->req, &box->buf, &box->view));
    CHECK(test, manual_fx_pack_failed(box, ASSIST_REJECTED_BAD_FIELD, POST_ERR_SPACE));
    CHECK(test, memchr(box->url, 0x5A, sizeof box->url) == box->url);
    CHECK(test, manual_fx_pack_guard_same(box));
}

static void t_pack_refuses_url_buffer_too_small_for_second(ctest_t *test) {
    manual_fx_pack_box *box = manual_fx_pack_slot();
    manual_fx_pack_begin(box, 20, 0, 0);
    manual_refusal_pack_images_accept_portrait(box);
    manual_refusal_pack_images_seed_base(test, box);
    box->buf.url_cap = 60;
    CHECK(test, !manual_pack(&box->state.value, &box->req, &box->buf, &box->view));
    CHECK(test, manual_fx_pack_failed(box, ASSIST_REJECTED_BAD_FIELD, POST_ERR_SPACE));
    CHECK_EQ_U64(test, box->view.image_count, 2);
    CHECK(test, memchr(&box->pack_images[1], 0x5A, sizeof box->pack_images[1]) == &box->pack_images[1]);
    CHECK(test, manual_fx_pack_guard_same(box));
}

static void t_pack_refuses_image_base_longer_than_url(ctest_t *test) {
    manual_fx_pack_box *box = manual_fx_pack_slot();
    manual_fx_pack_begin(box, 21, 0, 0);
    manual_refusal_pack_images_accept_portrait(box);
    CHECK(test, manual_set_image_base(&box->state.value, manual_refusal_pack_images_long_base,
                                     manual_fx_short(strlen(manual_refusal_pack_images_long_base))));
    manual_fx_state_mark(&box->state);
    CHECK(test, !manual_pack(&box->state.value, &box->req, &box->buf, &box->view));
    CHECK(test, manual_fx_pack_failed(box, ASSIST_REJECTED_BAD_FIELD, POST_ERR_IMAGE));
    CHECK(test, manual_fx_pack_guard_same(box));
}

CTEST_SUITE("manual_refusal_pack_images",
            {"pack_refuses_pick_images_arg_error", t_pack_refuses_pick_images_arg_error},
            {"pack_refuses_pick_images_bound_error", t_pack_refuses_pick_images_bound_error},
            {"pack_refuses_pick_images_utf8_error", t_pack_refuses_pick_images_utf8_error},
            {"pack_refuses_pick_images_date_error", t_pack_refuses_pick_images_date_error},
            {"pack_refuses_pick_images_image_error", t_pack_refuses_pick_images_image_error},
            {"pack_refuses_pick_images_space_error", t_pack_refuses_pick_images_space_error},
            {"pack_refuses_missing_image_base", t_pack_refuses_missing_image_base},
            {"pack_refuses_images_scratch_missing", t_pack_refuses_images_scratch_missing},
            {"pack_refuses_url_buffer_too_small_for_first",
             t_pack_refuses_url_buffer_too_small_for_first},
            {"pack_refuses_image_base_longer_than_url", t_pack_refuses_image_base_longer_than_url},
            {"pack_refuses_url_buffer_too_small_for_second",
             t_pack_refuses_url_buffer_too_small_for_second})
