#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/instagram/tests/instagram_bench.h"

static posting_content_view view;
static bench_request_buf req;
static char fill_room[BENCH_CRED_OUT_CAP];

static bench_secrets default_secrets(void) {
    return (bench_secrets){
        .token = bench_fake_token,
        .user_id = bench_fake_user_id,
        .has_token = true,
        .has_user_id = true,
    };
}

static bench_fill_dest make_dest(void) {
    return (bench_fill_dest){.room = fill_room, .room_cap = sizeof fill_room};
}

static void t_step_one_builds_container_post(ctest_t *test) {
    outcall_go event = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    bench_secrets secrets = default_secrets();
    bench_fill_dest dest = make_dest();
    bench_init_view(&view, bench_fake_image_url, "Hello venue");
    CHECK_EQ_I64(test, bench_build(&view, &event, &req), INSTAGRAM_REFUSE_NONE);
    CHECK(test, core_str_eq(req.parts.method, core_str_from_cstr("POST")));
    CHECK(test, core_str_eq(req.parts.host, core_str_from_cstr("graph.instagram.com")));
    CHECK(test, core_str_eq(req.parts.type, core_str_from_cstr("application/x-www-form-urlencoded")));
    CHECK_EQ_U64(test, req.fixed.go_seq, 42);
    CHECK_EQ_U64(test, req.fixed.capture_bytes, 0);
    CHECK_EQ_I64(test, bench_fill_tpl(req.parts.path_tpl, CRED_PATH_MAX, &secrets, &dest), CRED_OK);
    CHECK(test, core_str_eq(dest.text, core_str_from_cstr("/v26.0/17840000000000001/media")));
    CHECK_EQ_I64(test, bench_fill_tpl(req.parts.body_tpl, CRED_BODY_MAX, &secrets, &dest), CRED_OK);
    CHECK(test, core_str_eq(dest.text, core_str_from_cstr(
        "image_url=https%3A%2F%2Fcdn.example.invalid%2Fevents%2Fposter-01.jpg&caption=Hello%20venue")));
}

static void t_step_one_encodes_specials_and_cyrillic(ctest_t *test) {
    static const char raw_caption[] = "a&b=c%d\"e\\f\n\x01\xD0\x9F\xD1\x80\xD0\xB8\xD0\xB2\xD0\xB5\xD1\x82";
    outcall_go event = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    bench_secrets secrets = default_secrets();
    bench_fill_dest dest = make_dest();
    bench_init_view(&view, bench_fake_image_url, raw_caption);
    CHECK_EQ_I64(test, bench_build(&view, &event, &req), INSTAGRAM_REFUSE_NONE);
    CHECK_EQ_I64(test, bench_fill_tpl(req.parts.body_tpl, CRED_BODY_MAX, &secrets, &dest), CRED_OK);
    CHECK(test, core_str_find(dest.text, core_str_from_cstr(
        "&caption=a%26b%3Dc%25d%22e%5Cf%0A%01%D0%9F%D1%80%D0%B8%D0%B2%D0%B5%D1%82")) != CORE_NPOS);
}

static void t_container_state_builds_get(ctest_t *test) {
    outcall_go event = bench_make_go(CHANNELS_OP_CHECK, CHANNELS_STEP_CONTAINER, "ctr_123456");
    bench_secrets secrets = default_secrets();
    bench_fill_dest dest = make_dest();
    CHECK_EQ_I64(test, bench_build(NULL, &event, &req), INSTAGRAM_REFUSE_NONE);
    CHECK(test, core_str_eq(req.parts.method, core_str_from_cstr("GET")));
    CHECK(test, core_str_eq(req.parts.host, core_str_from_cstr("graph.instagram.com")));
    CHECK_EQ_U64(test, req.fixed.type_bytes, 0);
    CHECK_EQ_U64(test, req.fixed.body_bytes, 0);
    CHECK_EQ_I64(test, bench_fill_tpl(req.parts.path_tpl, CRED_PATH_MAX, &secrets, &dest), CRED_OK);
    CHECK(test, core_str_eq(dest.text, core_str_from_cstr("/v26.0/ctr_123456?fields=status_code")));
}

static void t_step_two_builds_publish_post(ctest_t *test) {
    outcall_go event = bench_make_go(CHANNELS_OP_PUBLISH_STEP, CHANNELS_STEP_PUBLISH, "ctr_998877");
    bench_secrets secrets = default_secrets();
    bench_fill_dest dest = make_dest();
    bench_init_view(&view, bench_fake_image_url, "Hello venue");
    CHECK_EQ_I64(test, bench_build(&view, &event, &req), INSTAGRAM_REFUSE_NONE);
    CHECK(test, core_str_eq(req.parts.method, core_str_from_cstr("POST")));
    CHECK(test, core_str_eq(req.parts.type, core_str_from_cstr("application/x-www-form-urlencoded")));
    CHECK_EQ_I64(test, bench_fill_tpl(req.parts.path_tpl, CRED_PATH_MAX, &secrets, &dest), CRED_OK);
    CHECK(test, core_str_eq(dest.text, core_str_from_cstr("/v26.0/17840000000000001/media_publish")));
    CHECK_EQ_I64(test, bench_fill_tpl(req.parts.body_tpl, CRED_BODY_MAX, &secrets, &dest), CRED_OK);
    CHECK(test, core_str_eq(dest.text, core_str_from_cstr("creation_id=ctr_998877")));
}

static void t_step_two_needs_the_approved_post(ctest_t *test) {
    outcall_go event = bench_make_go(CHANNELS_OP_PUBLISH_STEP, CHANNELS_STEP_PUBLISH, "ctr_998877");
    CHECK_EQ_I64(test, bench_build(NULL, &event, &req), INSTAGRAM_REFUSE_BAD_CONTENT);
    bench_init_view(&view, bench_fake_image_url, "Hello venue");
    view.approved = 0;
    CHECK_EQ_I64(test, bench_build(&view, &event, &req), INSTAGRAM_REFUSE_BAD_CONTENT);
    bench_init_view(&view, bench_fake_image_url, "Hello venue");
    view.revision += 1u;
    CHECK_EQ_I64(test, bench_build(&view, &event, &req), INSTAGRAM_REFUSE_BAD_CONTENT);
    bench_init_view(&view, bench_fake_image_url, "Hello venue");
    view.pub_id[0] ^= 1u;
    CHECK_EQ_I64(test, bench_build(&view, &event, &req), INSTAGRAM_REFUSE_BAD_CONTENT);
}

static void t_check_by_listing_builds_get(ctest_t *test) {
    outcall_go event = bench_make_go(CHANNELS_OP_CHECK, CHANNELS_STEP_PUBLISH, NULL);
    bench_secrets secrets = default_secrets();
    bench_fill_dest dest = make_dest();
    CHECK_EQ_I64(test, bench_build(NULL, &event, &req), INSTAGRAM_REFUSE_NONE);
    CHECK(test, core_str_eq(req.parts.method, core_str_from_cstr("GET")));
    CHECK_EQ_U64(test, req.fixed.body_bytes, 0);
    CHECK_EQ_I64(test, bench_fill_tpl(req.parts.path_tpl, CRED_PATH_MAX, &secrets, &dest), CRED_OK);
    CHECK(test, core_str_eq(dest.text, core_str_from_cstr(
        "/v26.0/17840000000000001/media?fields=id,caption,timestamp,permalink&limit=10")));
}

static void t_unsupported_and_bad_ops_are_refused(ctest_t *test) {
    outcall_go event = bench_make_go(CHANNELS_OP_EDIT, CHANNELS_STEP_SINGLE, "med_1");
    CHECK_EQ_I64(test, bench_build(NULL, &event, &req), INSTAGRAM_REFUSE_UNSUPPORTED_OP);
    event = bench_make_go(CHANNELS_OP_DELETE, CHANNELS_STEP_SINGLE, "med_1");
    CHECK_EQ_I64(test, bench_build(NULL, &event, &req), INSTAGRAM_REFUSE_UNSUPPORTED_OP);
    event = bench_make_go(CHANNELS_OP_TOKEN_REFRESH, CHANNELS_STEP_SINGLE, NULL);
    CHECK_EQ_I64(test, bench_build(NULL, &event, &req), INSTAGRAM_REFUSE_UNSUPPORTED_OP);
    event = bench_make_go(CHANNELS_OP_NONE, CHANNELS_STEP_SINGLE, NULL);
    CHECK_EQ_I64(test, bench_build(NULL, &event, &req), INSTAGRAM_REFUSE_UNSUPPORTED_OP);
    event = bench_make_go(CHANNELS_OP_CHECK, CHANNELS_STEP_PUBLISH, NULL);
    event.service = 4;
    CHECK_EQ_I64(test, bench_build(NULL, &event, &req), INSTAGRAM_REFUSE_BAD_SERVICE);
}

static void t_bad_container_id_is_refused(ctest_t *test) {
    outcall_go empty = bench_make_go(CHANNELS_OP_PUBLISH_STEP, CHANNELS_STEP_PUBLISH, NULL);
    outcall_go slash = bench_make_go(CHANNELS_OP_PUBLISH_STEP, CHANNELS_STEP_PUBLISH, "abc/def");
    outcall_go query = bench_make_go(CHANNELS_OP_CHECK, CHANNELS_STEP_CONTAINER, "abc?x=1");
    bench_init_view(&view, bench_fake_image_url, "Hello venue");
    CHECK_EQ_I64(test, bench_build(&view, &empty, &req), INSTAGRAM_REFUSE_BAD_CONTAINER_ID);
    CHECK_EQ_I64(test, bench_build(&view, &slash, &req), INSTAGRAM_REFUSE_BAD_CONTAINER_ID);
    CHECK_EQ_I64(test, bench_build(NULL, &query, &req), INSTAGRAM_REFUSE_BAD_CONTAINER_ID);
}

static void t_api_version_and_budget_cap(ctest_t *test) {
    outcall_go event = bench_make_go(CHANNELS_OP_CHECK, CHANNELS_STEP_PUBLISH, NULL);
    event.budget_ms = 99999;
    CHECK_EQ_I64(test, bench_build(NULL, &event, &req), INSTAGRAM_REFUSE_NONE);
    CHECK_EQ_U64(test, req.fixed.budget_ms, 15000);
    CHECK(test, core_str_eq(instagram_api_version(), core_str_from_cstr("/v26.0")));
    CHECK_EQ_U64(test, INSTAGRAM_SERVICE, 5);
    CHECK_EQ_U64(test, INSTAGRAM_LIST_LIMIT, 10);
    CHECK_EQ_U64(test, INSTAGRAM_CHECK_PREFIX_BYTES, 64);
}

static void t_story_uses_stories_media_type_without_caption(ctest_t *test) {
    outcall_go event = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    bench_secrets secrets = default_secrets();
    bench_fill_dest dest = make_dest();
    bench_init_view(&view, bench_fake_image_url, "Caption not sent for stories");
    view.story = 1u;
    CHECK_EQ_I64(test, bench_build(&view, &event, &req), INSTAGRAM_REFUSE_NONE);
    CHECK(test, core_str_eq(req.parts.method, core_str_from_cstr("POST")));
    CHECK_EQ_I64(test, bench_fill_tpl(req.parts.body_tpl, CRED_BODY_MAX, &secrets, &dest), CRED_OK);
    CHECK(test, core_str_eq(dest.text, core_str_from_cstr(
        "media_type=STORIES&image_url=https%3A%2F%2Fcdn.example.invalid%2Fevents%2Fposter-01.jpg")));
    CHECK(test, !ig_bench_contains((const unsigned char *)dest.text.ptr, dest.text.len, "caption"));
}

static void t_story_requires_exactly_one_valid_image(ctest_t *test) {
    outcall_go event = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    bench_init_view(&view, NULL, "Story with no image");
    view.story = 1u;
    CHECK_EQ_I64(test, bench_build(&view, &event, &req), INSTAGRAM_REFUSE_STORY_NO_IMAGE);
    bench_init_view(&view, bench_fake_image_url, "Story with two images");
    view.story = 1u;
    view.image_count = 2u;
    memcpy(view.images[1].url, view.images[0].url, view.images[0].url_len);
    view.images[1].url_len = view.images[0].url_len;
    view.images[1].has_url = 1u;
    CHECK_EQ_I64(test, bench_build(&view, &event, &req), INSTAGRAM_REFUSE_STORY_MANY_IMAGES);
    bench_init_view(&view, "http://cdn.example.invalid/events/poster-01.jpg", "Story bad url");
    view.story = 1u;
    CHECK_EQ_I64(test, bench_build(&view, &event, &req), INSTAGRAM_REFUSE_BAD_IMAGE_URL);
    bench_init_view(&view, bench_fake_image_url, "Story ref");
    view.story = 1u;
    event = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, "ctr_ref");
    CHECK_EQ_I64(test, bench_build(&view, &event, &req), INSTAGRAM_REFUSE_BAD_CONTENT);
}

CTEST_SUITE("instagram_request",
            {"step_one_builds_container_post", t_step_one_builds_container_post},
            {"step_one_encodes_specials_and_cyrillic", t_step_one_encodes_specials_and_cyrillic},
            {"container_state_builds_get", t_container_state_builds_get},
            {"step_two_builds_publish_post", t_step_two_builds_publish_post},
            {"step_two_needs_the_approved_post", t_step_two_needs_the_approved_post},
            {"check_by_listing_builds_get", t_check_by_listing_builds_get},
            {"unsupported_and_bad_ops_are_refused", t_unsupported_and_bad_ops_are_refused},
            {"bad_container_id_is_refused", t_bad_container_id_is_refused},
            {"api_version_and_budget_cap", t_api_version_and_budget_cap},
            {"story_uses_stories_media_type_without_caption",
             t_story_uses_stories_media_type_without_caption},
            {"story_requires_exactly_one_valid_image", t_story_requires_exactly_one_valid_image})
