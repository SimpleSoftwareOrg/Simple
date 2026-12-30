#include <stdint.h>
#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/assist/manual/tests/manual_helpers.h"

static manual_state pack_state;
static char pack_text[16384];
static char ref_text[8192];
static char ref_title[1024];
static char url_buf[2048];
static manual_pack_image img_out[8];
static post_image_choice picked_scratch[16];
static post_image_choice ref_imgs[16];
static uint8_t checklist[8];
static post_ticket_row fx_tickets[2];
static post_image_row fx_images[3];
static post_event fx_event;
static post_limits fx_limits;
static manual_pack_req fx_req;
static manual_pack_view fx_view;

static void open_one(uint8_t seed, uint8_t pub_id[ASSIST_ID_BYTES]) {
    manual_fx_spec spec = {.seed = seed, .channel = 6, .due_utc = 1700000000};
    (void)manual_fx_open_and_fold(&pack_state, &spec, pub_id);
}

static manual_pack_buf make_buf(void) {
    manual_pack_buf buf = {
        .text_buf = pack_text,
        .text_cap = sizeof pack_text,
        .url_buf = url_buf,
        .url_cap = sizeof url_buf,
        .images = img_out,
        .images_cap = 8,
        .picked = picked_scratch,
        .picked_cap = 16,
        .checklist = checklist,
        .checklist_cap = 8,
    };
    return buf;
}

static void init_pack_req(manual_pack_req *req, const uint8_t pub_id[ASSIST_ID_BYTES],
                          const editorial_channel_desc *desc) {
    memset(req, 0, sizeof *req);
    memcpy(req->pub_id, pub_id, ASSIST_ID_BYTES);
    req->event = &fx_event;
    req->desc = desc;
    req->language = POST_LANG_EN;
    req->show_prices = 1;
}

static void t_pack_one_field_matches_formatter(ctest_t *test) {
    uint8_t pub_id[ASSIST_ID_BYTES];
    static editorial_channel_desc desc;
    post_text_result ref_res;
    manual_pack_buf buf = make_buf();
    manual_init(&pack_state);
    open_one(1, pub_id);
    manual_fx_make_desc(&desc, 6, 0, 0);
    manual_fx_make_event(&fx_event, fx_tickets, fx_images);
    init_pack_req(&fx_req, pub_id, &desc);
    CHECK(test, manual_pack(&pack_state, &fx_req, &buf, &fx_view));
    CHECK_EQ_U64(test, fx_view.field_count, 1);
    CHECK_EQ_U64(test, fx_view.image_count, 0);
    CHECK_EQ_U64(test, fx_view.checklist_count, 3);
    CHECK_EQ_U64(test, checklist[0], 1);
    CHECK_EQ_U64(test, checklist[1], 3);
    CHECK_EQ_U64(test, checklist[2], 4);
    memset(&fx_limits, 0, sizeof fx_limits);
    fx_limits.language = POST_LANG_EN;
    fx_limits.show_prices = 1;
    fx_limits.text_max_bytes = 8192;
    ref_res = post_format_text(&fx_event, &fx_limits, ref_text, sizeof ref_text);
    CHECK_EQ_I64(test, ref_res.status, POST_OK);
    CHECK_EQ_U64(test, fx_view.body.length, ref_res.length);
    CHECK_EQ_U64(test, memcmp(pack_text + fx_view.body.offset, ref_text, ref_res.length), 0);
}

static void t_pack_two_fields_match_formatter(ctest_t *test) {
    uint8_t pub_id[ASSIST_ID_BYTES];
    static editorial_channel_desc desc;
    post_text_result ref_title_res;
    post_text_result ref_body_res;
    manual_pack_buf buf = make_buf();
    manual_init(&pack_state);
    open_one(2, pub_id);
    manual_fx_make_desc(&desc, 6, 58, 1500);
    manual_fx_make_event(&fx_event, fx_tickets, fx_images);
    init_pack_req(&fx_req, pub_id, &desc);
    CHECK(test, manual_pack(&pack_state, &fx_req, &buf, &fx_view));
    CHECK_EQ_U64(test, fx_view.field_count, 2);
    memset(&fx_limits, 0, sizeof fx_limits);
    fx_limits.language = POST_LANG_EN;
    fx_limits.show_prices = 1;
    fx_limits.title_max_bytes = 58;
    fx_limits.text_max_bytes = 1500;
    ref_title_res = post_format_title(&fx_event, &fx_limits, ref_title, sizeof ref_title);
    ref_body_res = post_format_text(&fx_event, &fx_limits, ref_text, sizeof ref_text);
    CHECK_EQ_U64(test, fx_view.title.length, ref_title_res.length);
    CHECK_EQ_U64(test, fx_view.body.length, ref_body_res.length);
    CHECK_EQ_U64(test, memcmp(pack_text + fx_view.title.offset, ref_title, ref_title_res.length), 0);
    CHECK_EQ_U64(test, memcmp(pack_text + fx_view.body.offset, ref_text, ref_body_res.length), 0);
}

static void check_images_match_ref(ctest_t *test, const core_str_t variants[2]) {
    post_image_result ref_img_res;
    memset(&fx_limits, 0, sizeof fx_limits);
    fx_limits.image_max = 16;
    fx_limits.accepted_count = 2;
    fx_limits.accepted_variants[0] = variants[0];
    fx_limits.accepted_variants[1] = variants[1];
    ref_img_res = post_pick_images(&fx_event, &fx_limits, ref_imgs, 16);
    CHECK_EQ_U64(test, ref_img_res.count, 3);
    for (uint8_t idx = 0; idx < 3; idx++) {
        CHECK_EQ_U64(test, img_out[idx].order, ref_imgs[idx].order);
        CHECK_EQ_U64(test, img_out[idx].url_len, ref_imgs[idx].url_len);
        CHECK_EQ_U64(test, memcmp(url_buf + img_out[idx].url_offset, ref_imgs[idx].url, ref_imgs[idx].url_len), 0);
    }
}

static void t_pack_orders_images_and_checks_base(ctest_t *test) {
    const char *base = "https://media.sample.example/events/one";
    uint8_t pub_id[ASSIST_ID_BYTES];
    static editorial_channel_desc desc;
    core_str_t variants[2] = {core_str_from_cstr("portrait"), core_str_from_cstr("square")};
    manual_pack_buf buf = make_buf();
    manual_init(&pack_state);
    CHECK(test, manual_set_image_base(&pack_state, base, (uint16_t)strlen(base)));
    open_one(3, pub_id);
    manual_fx_make_desc(&desc, 6, 0, 0);
    manual_fx_make_event(&fx_event, fx_tickets, fx_images);
    init_pack_req(&fx_req, pub_id, &desc);
    fx_req.accepted_variants = variants;
    fx_req.accepted_count = 2;
    CHECK(test, manual_pack(&pack_state, &fx_req, &buf, &fx_view));
    CHECK_EQ_U64(test, fx_view.image_count, 3);
    CHECK_EQ_U64(test, fx_view.checklist_count, 4);
    CHECK_EQ_U64(test, checklist[1], 2);
    check_images_match_ref(test, variants);
}

static void t_pack_refuses_missing_or_mismatched_base(ctest_t *test) {
    const char *wrong_base = "https://other.sample.example/events";
    uint8_t pub_id[ASSIST_ID_BYTES];
    editorial_channel_desc desc;
    core_str_t variants[1] = {core_str_from_cstr("portrait")};
    manual_pack_req req;
    manual_pack_buf buf = make_buf();
    manual_pack_view pack_view;
    manual_init(&pack_state);
    open_one(4, pub_id);
    manual_fx_make_desc(&desc, 6, 0, 0);
    manual_fx_make_event(&fx_event, fx_tickets, fx_images);
    init_pack_req(&req, pub_id, &desc);
    req.accepted_variants = variants;
    req.accepted_count = 1;
    CHECK(test, !manual_pack(&pack_state, &req, &buf, &pack_view));
    CHECK_EQ_U64(test, pack_view.refused_reason, 11);
    CHECK(test, manual_set_image_base(&pack_state, wrong_base, (uint16_t)strlen(wrong_base)));
    CHECK(test, !manual_pack(&pack_state, &req, &buf, &pack_view));
    CHECK_EQ_U64(test, pack_view.refused_reason, 11);
}

static void t_pack_refuses_base_domain_prefix_trick(ctest_t *test) {
    const char *trick_base = "https://media.sample";
    uint8_t pub_id[ASSIST_ID_BYTES];
    editorial_channel_desc desc;
    core_str_t variants[1] = {core_str_from_cstr("portrait")};
    manual_pack_req req;
    manual_pack_buf buf = make_buf();
    manual_pack_view pack_view;
    manual_init(&pack_state);
    CHECK(test, manual_set_image_base(&pack_state, trick_base, (uint16_t)strlen(trick_base)));
    open_one(5, pub_id);
    manual_fx_make_desc(&desc, 6, 0, 0);
    manual_fx_make_event(&fx_event, fx_tickets, fx_images);
    init_pack_req(&req, pub_id, &desc);
    req.accepted_variants = variants;
    req.accepted_count = 1;
    CHECK(test, !manual_pack(&pack_state, &req, &buf, &pack_view));
    CHECK_EQ_U64(test, pack_view.refused_reason, 11);
}

static void t_pack_refuses_closed_or_non_manual_desc(ctest_t *test) {
    uint8_t pub_id[ASSIST_ID_BYTES];
    editorial_channel_desc desc;
    manual_pack_req req;
    manual_pack_buf buf = make_buf();
    manual_pack_view pack_view;
    manual_init(&pack_state);
    manual_fx_make_desc(&desc, 6, 0, 0);
    manual_fx_make_event(&fx_event, fx_tickets, fx_images);
    manual_fx_fill_id(pub_id, 99);
    init_pack_req(&req, pub_id, &desc);
    CHECK(test, !manual_pack(&pack_state, &req, &buf, &pack_view));
    CHECK_EQ_U64(test, pack_view.refused_reason, 6);
    open_one(6, pub_id);
    memcpy(req.pub_id, pub_id, ASSIST_ID_BYTES);
    desc.mode = EDITORIAL_MODE_API;
    CHECK(test, !manual_pack(&pack_state, &req, &buf, &pack_view));
    CHECK_EQ_U64(test, pack_view.refused_reason, 3);
}

CTEST_SUITE("manual_pack",
            {"pack_one_field_matches_formatter", t_pack_one_field_matches_formatter},
            {"pack_two_fields_match_formatter", t_pack_two_fields_match_formatter},
            {"pack_orders_images_and_checks_base", t_pack_orders_images_and_checks_base},
            {"pack_refuses_missing_or_mismatched_base", t_pack_refuses_missing_or_mismatched_base},
            {"pack_refuses_base_domain_prefix_trick", t_pack_refuses_base_domain_prefix_trick},
            {"pack_refuses_closed_or_non_manual_desc", t_pack_refuses_closed_or_non_manual_desc})
