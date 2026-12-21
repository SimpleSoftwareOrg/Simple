#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/instagram/tests/instagram_bench.h"

static posting_content_view view;
static bench_request_buf req;
static char fill_room[BENCH_CRED_OUT_CAP];
static instagram_carousel_table carousel;

static bench_secrets carousel_default_secrets(void) {
    return (bench_secrets){
        .token = bench_fake_token,
        .user_id = bench_fake_user_id,
        .has_token = true,
        .has_user_id = true,
    };
}

static void carousel_seed(const char *first, const char *second, const char *third) {
    const char *ids[3];
    ids[0] = first;
    ids[1] = second;
    ids[2] = third;
    memset(&carousel, 0, sizeof carousel);
    carousel.slots[0].used = 1u;
    carousel.slots[0].pub_id[0] = 0xAAu;
    carousel.slots[0].total = 3u;
    for (uint8_t index = 0; index < 3u; index++) {
        size_t len = strlen(ids[index]);
        carousel.slots[0].id_lens[index] = (uint8_t)len;
        memcpy(carousel.slots[0].ids[index], ids[index], len);
    }
    req.carousel = &carousel;
}

static void t_instagram_carousel_first_item_post_body(ctest_t *test) {
    outcall_go event = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    bench_secrets secrets = carousel_default_secrets();
    bench_fill_dest dest = {.room = fill_room, .room_cap = sizeof fill_room};
    bench_init_carousel_view(&view, "Carousel caption");
    req.carousel = NULL;
    CHECK_EQ_I64(test, bench_build(&view, &event, &req), INSTAGRAM_REFUSE_NONE);
    CHECK(test, core_str_eq(req.parts.method, core_str_from_cstr("POST")));
    CHECK_EQ_I64(test, bench_fill_tpl(req.parts.path_tpl, CRED_PATH_MAX, &secrets, &dest), CRED_OK);
    CHECK(test, core_str_eq(dest.text, core_str_from_cstr("/v21.0/17840000000000001/media")));
    CHECK_EQ_I64(test, bench_fill_tpl(req.parts.body_tpl, CRED_BODY_MAX, &secrets, &dest), CRED_OK);
    CHECK(test, core_str_eq(dest.text, core_str_from_cstr(
        "image_url=https%3A%2F%2Fcdn.example.invalid%2Fevents%2Fposter-01.jpg&is_carousel_item=true")));
}

static void t_instagram_carousel_next_item_post_body(ctest_t *test) {
    outcall_go event = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, "1");
    bench_secrets secrets = carousel_default_secrets();
    bench_fill_dest dest = {.room = fill_room, .room_cap = sizeof fill_room};
    bench_init_carousel_view(&view, "Carousel caption");
    req.carousel = NULL;
    CHECK_EQ_I64(test, bench_build(&view, &event, &req), INSTAGRAM_REFUSE_NONE);
    CHECK_EQ_I64(test, bench_fill_tpl(req.parts.body_tpl, CRED_BODY_MAX, &secrets, &dest), CRED_OK);
    CHECK(test, core_str_eq(dest.text, core_str_from_cstr(
        "image_url=https%3A%2F%2Fcdn.example.invalid%2Fevents%2Fposter-02.jpg&is_carousel_item=true")));
}

static void t_instagram_carousel_container_post_body(ctest_t *test) {
    outcall_go event = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, "carousel");
    bench_secrets secrets = carousel_default_secrets();
    bench_fill_dest dest = {.room = fill_room, .room_cap = sizeof fill_room};
    bench_init_carousel_view(&view, "Carousel caption");
    carousel_seed("ctr_1", "ctr_2", "ctr_3");
    CHECK_EQ_I64(test, bench_build(&view, &event, &req), INSTAGRAM_REFUSE_NONE);
    CHECK_EQ_I64(test, bench_fill_tpl(req.parts.path_tpl, CRED_PATH_MAX, &secrets, &dest), CRED_OK);
    CHECK(test, core_str_eq(dest.text, core_str_from_cstr("/v21.0/17840000000000001/media")));
    CHECK_EQ_I64(test, bench_fill_tpl(req.parts.body_tpl, CRED_BODY_MAX, &secrets, &dest), CRED_OK);
    CHECK(test, core_str_eq(dest.text, core_str_from_cstr(
        "media_type=CAROUSEL&children=ctr_1%2Cctr_2%2Cctr_3&caption=Carousel%20caption")));
}

static void t_instagram_carousel_missing_children_refused(ctest_t *test) {
    outcall_go event = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, "carousel");
    bench_init_carousel_view(&view, "Carousel caption");
    req.carousel = NULL;
    CHECK_EQ_I64(test, bench_build(&view, &event, &req), INSTAGRAM_REFUSE_BAD_CAROUSEL);
    carousel_seed("ctr_1", "ctr_2", "ctr_3");
    carousel.slots[0].id_lens[2] = 0;
    CHECK_EQ_I64(test, bench_build(&view, &event, &req), INSTAGRAM_REFUSE_BAD_CAROUSEL);
    carousel.slots[0].total = 2;
    CHECK_EQ_I64(test, bench_build(&view, &event, &req), INSTAGRAM_REFUSE_BAD_CAROUSEL);
}

static void t_instagram_carousel_too_many_images_refused(ctest_t *test) {
    outcall_go event = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    bench_init_carousel_view(&view, "Carousel caption");
    view.image_count = 5u;
    req.carousel = NULL;
    CHECK_EQ_I64(test, bench_build(&view, &event, &req), INSTAGRAM_REFUSE_TOO_MANY_IMAGES);
}

static void t_instagram_quota_request_is_get(ctest_t *test) {
    outcall_go event = bench_make_go(CHANNELS_OP_CHECK, CHANNELS_STEP_SINGLE, "quota");
    bench_secrets secrets = carousel_default_secrets();
    bench_fill_dest dest = {.room = fill_room, .room_cap = sizeof fill_room};
    memset(&req, 0, sizeof req);
    CHECK_EQ_I64(test, bench_build(NULL, &event, &req), INSTAGRAM_REFUSE_NONE);
    CHECK(test, core_str_eq(req.parts.method, core_str_from_cstr("GET")));
    CHECK_EQ_U64(test, req.fixed.body_bytes, 0);
    CHECK_EQ_U64(test, req.fixed.type_bytes, 0);
    CHECK_EQ_I64(test, bench_fill_tpl(req.parts.path_tpl, CRED_PATH_MAX, &secrets, &dest), CRED_OK);
    CHECK(test, core_str_eq(dest.text, core_str_from_cstr(
        "/v21.0/17840000000000001/content_publishing_limit?fields=quota_usage,config")));
}

static void instagram_fold_carousel_ready(instagram_state *state, uint8_t slot, uint8_t total, const char *cid) {
    channels_carousel_item_ready ready;
    unsigned char buf[sizeof ready + INSTAGRAM_CONTAINER_ID_MAX];
    ev_head head = bench_make_head(CHANNELS_CAROUSEL_ITEM_READY, 70u + slot, 1769889600);
    size_t len = strlen(cid);
    memset(&ready, 0, sizeof ready);
    ready.pub_id[0] = 0xAAu;
    ready.channel = 5u;
    ready.slot = slot;
    ready.total = total;
    ready.container_id_bytes = (uint16_t)len;
    memcpy(buf, &ready, sizeof ready);
    memcpy(buf + sizeof ready, cid, len);
    head.len = (uint32_t)(sizeof ready + len);
    bench_host_fold(&instagram_2_module, state, &head, buf);
}

static void t_instagram_carousel_item_ready_fold_feeds_container(ctest_t *test) {
    static instagram_state state;
    outcall_go event = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, "carousel");
    bench_secrets secrets = carousel_default_secrets();
    bench_fill_dest dest = {.room = fill_room, .room_cap = sizeof fill_room};
    memset(&state, 0, sizeof state);
    instagram_fold_carousel_ready(&state, 1u, 3u, "ctr_a");
    instagram_fold_carousel_ready(&state, 2u, 3u, "ctr_b");
    instagram_fold_carousel_ready(&state, 3u, 3u, "ctr_c");
    instagram_fold_carousel_ready(&state, 4u, 3u, "ctr_bad");
    bench_init_carousel_view(&view, "Carousel caption");
    req.carousel = &state.calls.carousel;
    CHECK_EQ_I64(test, bench_build(&view, &event, &req), INSTAGRAM_REFUSE_NONE);
    CHECK_EQ_I64(test, bench_fill_tpl(req.parts.body_tpl, CRED_BODY_MAX, &secrets, &dest), CRED_OK);
    CHECK(test, core_str_eq(dest.text, core_str_from_cstr(
        "media_type=CAROUSEL&children=ctr_a%2Cctr_b%2Cctr_c&caption=Carousel%20caption")));
}

CTEST_SUITE("instagram_carousel",
            {"carousel_first_item_post_body", t_instagram_carousel_first_item_post_body},
            {"carousel_next_item_post_body", t_instagram_carousel_next_item_post_body},
            {"carousel_container_post_body", t_instagram_carousel_container_post_body},
            {"carousel_missing_children_refused", t_instagram_carousel_missing_children_refused},
            {"carousel_too_many_images_refused", t_instagram_carousel_too_many_images_refused},
            {"quota_request_is_get", t_instagram_quota_request_is_get},
            {"carousel_item_ready_fold_feeds_container",
             t_instagram_carousel_item_ready_fold_feeds_container})
