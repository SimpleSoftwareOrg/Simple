#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/assist/manual/tests/manual_helpers.h"

static void t_pack_refuses_null_view(ctest_t *test) {
    manual_fx_pack_box *box = manual_fx_pack_slot();
    manual_fx_pack_begin(box, 1, 0, 1500);
    CHECK(test, !manual_pack(&box->state.value, &box->req, &box->buf, NULL));
    CHECK(test, manual_fx_pack_guard_same(box));
}

static void t_pack_refuses_null_state(ctest_t *test) {
    manual_fx_pack_box *box = manual_fx_pack_slot();
    manual_fx_pack_begin(box, 2, 0, 1500);
    CHECK(test, !manual_pack(NULL, &box->req, &box->buf, &box->view));
    CHECK(test, manual_fx_pack_failed(box, ASSIST_REJECTED_BAD_FIELD, POST_ERR_ARG));
    CHECK(test, manual_fx_pack_guard_same(box));
}

static void t_pack_refuses_null_request(ctest_t *test) {
    manual_fx_pack_box *box = manual_fx_pack_slot();
    manual_fx_pack_begin(box, 3, 0, 1500);
    CHECK(test, !manual_pack(&box->state.value, NULL, &box->buf, &box->view));
    CHECK(test, manual_fx_pack_failed(box, ASSIST_REJECTED_BAD_FIELD, POST_ERR_ARG));
    CHECK(test, manual_fx_pack_guard_same(box));
}

static void t_pack_refuses_null_buf(ctest_t *test) {
    manual_fx_pack_box *box = manual_fx_pack_slot();
    manual_fx_pack_begin(box, 4, 0, 1500);
    CHECK(test, !manual_pack(&box->state.value, &box->req, NULL, &box->view));
    CHECK(test, manual_fx_pack_failed(box, ASSIST_REJECTED_BAD_FIELD, POST_ERR_ARG));
    CHECK(test, manual_fx_pack_guard_same(box));
}

static void t_pack_refuses_null_event(ctest_t *test) {
    manual_fx_pack_box *box = manual_fx_pack_slot();
    manual_fx_pack_begin(box, 5, 0, 1500);
    box->req.event = NULL;
    CHECK(test, !manual_pack(&box->state.value, &box->req, &box->buf, &box->view));
    CHECK(test, manual_fx_pack_failed(box, ASSIST_REJECTED_BAD_FIELD, POST_ERR_ARG));
    CHECK(test, manual_fx_pack_guard_same(box));
}

static void t_pack_refuses_null_desc(ctest_t *test) {
    manual_fx_pack_box *box = manual_fx_pack_slot();
    manual_fx_pack_begin(box, 6, 0, 1500);
    box->req.desc = NULL;
    CHECK(test, !manual_pack(&box->state.value, &box->req, &box->buf, &box->view));
    CHECK(test, manual_fx_pack_failed(box, ASSIST_REJECTED_BAD_FIELD, POST_ERR_ARG));
    CHECK(test, manual_fx_pack_guard_same(box));
}

static void t_pack_refuses_desc_bad_channel(ctest_t *test) {
    manual_fx_pack_box *box = manual_fx_pack_slot();
    manual_fx_pack_begin(box, 7, 0, 1500);
    box->desc.channel = 0;
    CHECK(test, !manual_pack(&box->state.value, &box->req, &box->buf, &box->view));
    CHECK(test, manual_fx_pack_failed(box, ASSIST_REJECTED_BAD_CHANNEL, POST_OK));
    box->desc.channel = 17;
    CHECK(test, !manual_pack(&box->state.value, &box->req, &box->buf, &box->view));
    CHECK(test, manual_fx_pack_failed(box, ASSIST_REJECTED_BAD_CHANNEL, POST_OK));
    box->desc.channel = 7;
    CHECK(test, !manual_pack(&box->state.value, &box->req, &box->buf, &box->view));
    CHECK(test, manual_fx_pack_failed(box, ASSIST_REJECTED_BAD_CHANNEL, POST_OK));
    CHECK(test, manual_fx_pack_guard_same(box));
}

static void t_pack_refuses_desc_disabled(ctest_t *test) {
    manual_fx_pack_box *box = manual_fx_pack_slot();
    manual_fx_pack_begin(box, 8, 0, 1500);
    box->desc.enabled = 0;
    CHECK(test, !manual_pack(&box->state.value, &box->req, &box->buf, &box->view));
    CHECK(test, manual_fx_pack_failed(box, ASSIST_REJECTED_BAD_STATE, POST_OK));
    box->desc.enabled = 2;
    CHECK(test, !manual_pack(&box->state.value, &box->req, &box->buf, &box->view));
    CHECK(test, manual_fx_pack_failed(box, ASSIST_REJECTED_BAD_STATE, POST_OK));
    CHECK(test, manual_fx_pack_guard_same(box));
}

static void t_pack_refuses_accepted_count_above_16(ctest_t *test) {
    manual_fx_pack_box *box = manual_fx_pack_slot();
    core_str_t variants[POST_ACCEPTED_VARIANTS_MAX];
    manual_fx_pack_begin(box, 9, 0, 1500);
    memset(variants, 0, sizeof variants);
    box->req.accepted_variants = variants;
    box->req.accepted_count = 17;
    CHECK(test, !manual_pack(&box->state.value, &box->req, &box->buf, &box->view));
    CHECK(test, manual_fx_pack_failed(box, ASSIST_REJECTED_BAD_FIELD, POST_ERR_BOUND));
    CHECK(test, manual_fx_pack_guard_same(box));
}

static void t_pack_refuses_missing_accepted_variants(ctest_t *test) {
    manual_fx_pack_box *box = manual_fx_pack_slot();
    manual_fx_pack_begin(box, 10, 0, 1500);
    box->req.accepted_variants = NULL;
    box->req.accepted_count = 1;
    CHECK(test, !manual_pack(&box->state.value, &box->req, &box->buf, &box->view));
    CHECK(test, manual_fx_pack_failed(box, ASSIST_REJECTED_BAD_FIELD, POST_ERR_BOUND));
    CHECK(test, manual_fx_pack_guard_same(box));
}

CTEST_SUITE("manual_refusal_pack_input",
            {"pack_refuses_null_view", t_pack_refuses_null_view},
            {"pack_refuses_null_state", t_pack_refuses_null_state},
            {"pack_refuses_null_request", t_pack_refuses_null_request},
            {"pack_refuses_null_buf", t_pack_refuses_null_buf},
            {"pack_refuses_null_event", t_pack_refuses_null_event},
            {"pack_refuses_null_desc", t_pack_refuses_null_desc},
            {"pack_refuses_desc_bad_channel", t_pack_refuses_desc_bad_channel},
            {"pack_refuses_desc_disabled", t_pack_refuses_desc_disabled},
            {"pack_refuses_accepted_count_above_16", t_pack_refuses_accepted_count_above_16},
            {"pack_refuses_missing_accepted_variants", t_pack_refuses_missing_accepted_variants})
