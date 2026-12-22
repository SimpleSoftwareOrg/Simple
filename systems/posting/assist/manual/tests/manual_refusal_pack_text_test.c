#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/assist/manual/tests/manual_helpers.h"

static const char manual_refusal_pack_text_base[] = "https://media.sample.example/events/one";

static void manual_refusal_pack_text_accept_portrait(manual_fx_pack_box *box) {
    static core_str_t variants[1];
    variants[0] = core_str_from_cstr("portrait");
    box->req.accepted_variants = variants;
    box->req.accepted_count = 1;
}

static void t_pack_refuses_null_text_buffer(ctest_t *test) {
    manual_fx_pack_box *box = manual_fx_pack_slot();
    manual_fx_pack_begin(box, 21, 0, 1500);
    box->buf.text_buf = NULL;
    CHECK(test, !manual_pack(&box->state.value, &box->req, &box->buf, &box->view));
    CHECK(test, manual_fx_pack_failed(box, ASSIST_REJECTED_BAD_FIELD, POST_ERR_SPACE));
    CHECK(test, manual_fx_pack_guard_same(box));
}

static void t_pack_refuses_title_error_arg(ctest_t *test) {
    manual_fx_pack_box *box = manual_fx_pack_slot();
    manual_fx_pack_begin(box, 22, 58, 1500);
    box->req.language = 0;
    CHECK(test, !manual_pack(&box->state.value, &box->req, &box->buf, &box->view));
    CHECK(test, manual_fx_pack_failed(box, ASSIST_REJECTED_BAD_FIELD, POST_ERR_ARG));
    CHECK(test, manual_fx_pack_guard_same(box));
}

static void t_pack_refuses_title_error_space(ctest_t *test) {
    manual_fx_pack_box *box = manual_fx_pack_slot();
    manual_fx_pack_begin(box, 23, 58, 1500);
    box->buf.text_cap = 1;
    CHECK(test, !manual_pack(&box->state.value, &box->req, &box->buf, &box->view));
    CHECK(test, manual_fx_pack_failed(box, ASSIST_REJECTED_BAD_FIELD, POST_ERR_SPACE));
    CHECK(test, memchr(box->text, 0x5A, sizeof box->text) == box->text);
    CHECK(test, manual_fx_pack_guard_same(box));
}

static void t_pack_refuses_body_error_arg(ctest_t *test) {
    manual_fx_pack_box *box = manual_fx_pack_slot();
    manual_fx_pack_begin(box, 24, 0, 1500);
    box->req.language = 0;
    CHECK(test, !manual_pack(&box->state.value, &box->req, &box->buf, &box->view));
    CHECK(test, manual_fx_pack_failed(box, ASSIST_REJECTED_BAD_FIELD, POST_ERR_ARG));
    CHECK(test, manual_fx_pack_guard_same(box));
}

static void t_pack_refuses_body_error_space(ctest_t *test) {
    manual_fx_pack_box *box = manual_fx_pack_slot();
    manual_fx_pack_begin(box, 25, 0, 1500);
    box->buf.text_cap = 1;
    CHECK(test, !manual_pack(&box->state.value, &box->req, &box->buf, &box->view));
    CHECK(test, manual_fx_pack_failed(box, ASSIST_REJECTED_BAD_FIELD, POST_ERR_SPACE));
    CHECK(test, memchr(box->text, 0x5A, sizeof box->text) == box->text);
    CHECK(test, manual_fx_pack_guard_same(box));
}

static void t_pack_refuses_null_checklist(ctest_t *test) {
    manual_fx_pack_box *box = manual_fx_pack_slot();
    manual_fx_pack_begin(box, 26, 0, 1500);
    box->buf.checklist = NULL;
    CHECK(test, !manual_pack(&box->state.value, &box->req, &box->buf, &box->view));
    CHECK(test, manual_fx_pack_failed(box, ASSIST_REJECTED_BAD_FIELD, POST_ERR_SPACE));
    CHECK(test, memchr(box->checklist, 0x5A, sizeof box->checklist) == box->checklist);
    CHECK(test, manual_fx_pack_guard_same(box));
}

static void t_pack_refuses_checklist_too_small_without_images(ctest_t *test) {
    manual_fx_pack_box *box = manual_fx_pack_slot();
    manual_fx_pack_begin(box, 27, 0, 1500);
    box->buf.checklist_cap = 2;
    CHECK(test, !manual_pack(&box->state.value, &box->req, &box->buf, &box->view));
    CHECK(test, manual_fx_pack_failed(box, ASSIST_REJECTED_BAD_FIELD, POST_ERR_SPACE));
    CHECK(test, memchr(box->checklist, 0x5A, sizeof box->checklist) == box->checklist);
    CHECK(test, manual_fx_pack_guard_same(box));
}

static void t_pack_refuses_checklist_too_small_with_images(ctest_t *test) {
    manual_fx_pack_box *box = manual_fx_pack_slot();
    manual_fx_pack_begin(box, 28, 0, 0);
    manual_refusal_pack_text_accept_portrait(box);
    CHECK(test, manual_set_image_base(&box->state.value, manual_refusal_pack_text_base,
                                     manual_fx_short(strlen(manual_refusal_pack_text_base))));
    manual_fx_state_mark(&box->state);
    box->buf.checklist_cap = 3;
    CHECK(test, !manual_pack(&box->state.value, &box->req, &box->buf, &box->view));
    CHECK(test, manual_fx_pack_failed(box, ASSIST_REJECTED_BAD_FIELD, POST_ERR_SPACE));
    CHECK(test, memchr(box->checklist, 0x5A, sizeof box->checklist) == box->checklist);
    CHECK(test, manual_fx_pack_guard_same(box));
}

CTEST_SUITE("manual_refusal_pack_text",
            {"pack_refuses_null_text_buffer", t_pack_refuses_null_text_buffer},
            {"pack_refuses_title_error_arg", t_pack_refuses_title_error_arg},
            {"pack_refuses_title_error_space", t_pack_refuses_title_error_space},
            {"pack_refuses_body_error_arg", t_pack_refuses_body_error_arg},
            {"pack_refuses_body_error_space", t_pack_refuses_body_error_space},
            {"pack_refuses_null_checklist", t_pack_refuses_null_checklist},
            {"pack_refuses_checklist_too_small_without_images",
             t_pack_refuses_checklist_too_small_without_images},
            {"pack_refuses_checklist_too_small_with_images",
             t_pack_refuses_checklist_too_small_with_images})
