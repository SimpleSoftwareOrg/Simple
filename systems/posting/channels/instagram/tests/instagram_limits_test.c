#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/instagram/tests/instagram_bench.h"

static posting_content_view view;
static char cap_buf[INSTAGRAM_CAPTION_BYTES_MAX];
static bench_request_buf req;
static char fill_room[BENCH_CRED_OUT_CAP];

static size_t append_repeated(char *dst, size_t cap, const char *piece, size_t count) {
    size_t plen = strlen(piece);
    size_t pos = 0;
    for (size_t idx = 0; idx < count; idx++) {
        if (pos + plen > cap) return pos;
        memcpy(dst + pos, piece, plen);
        pos += plen;
    }
    return pos;
}

static void t_text_only_and_bad_image_urls_are_refused(ctest_t *test) {
    outcall_go event = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    bench_init_view(&view, NULL, "Just text");
    CHECK_EQ_I64(test, bench_build(&view, &event, &req), INSTAGRAM_REFUSE_NO_IMAGE);
    bench_init_view(&view, "", "Empty image");
    CHECK_EQ_I64(test, bench_build(&view, &event, &req), INSTAGRAM_REFUSE_NO_IMAGE);
    bench_init_view(&view, "http://cdn.example.invalid/a.jpg", "Plain http");
    CHECK_EQ_I64(test, bench_build(&view, &event, &req), INSTAGRAM_REFUSE_BAD_IMAGE_URL);
    bench_init_view(&view, "https://user:pass@cdn.example.invalid/a.jpg", "Userinfo");
    CHECK_EQ_I64(test, bench_build(&view, &event, &req), INSTAGRAM_REFUSE_BAD_IMAGE_URL);
    bench_init_view(&view, "https://cdn.example.invalid/a b.jpg", "Space");
    CHECK_EQ_I64(test, bench_build(&view, &event, &req), INSTAGRAM_REFUSE_BAD_IMAGE_URL);
}

static void t_cyrillic_caption_at_exact_limit_passes_and_over_fails(ctest_t *test) {
    outcall_go event = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    bench_secrets secrets = {.token = bench_fake_token, .user_id = bench_fake_user_id,
                             .has_token = true, .has_user_id = true};
    bench_fill_dest dest = {.room = fill_room, .room_cap = sizeof fill_room};
    size_t len;
    bench_init_view(&view, bench_fake_image_url, NULL);
    len = ig_bench_fill_cyrillic(cap_buf, sizeof cap_buf, 2200);
    view.text = (core_str_t){cap_buf, len};
    CHECK_EQ_U64(test, len, 4400);
    CHECK_EQ_I64(test, bench_build(&view, &event, &req), INSTAGRAM_REFUSE_NONE);
    CHECK_EQ_I64(test, bench_fill_tpl(req.parts.body_tpl, CRED_BODY_MAX, &secrets, &dest), CRED_OK);
    len = ig_bench_fill_cyrillic(cap_buf, sizeof cap_buf, 2201);
    view.text = (core_str_t){cap_buf, len};
    CHECK_EQ_I64(test, bench_build(&view, &event, &req), INSTAGRAM_REFUSE_CAPTION_TOO_LONG);
}

static void t_invalid_utf8_in_caption_is_refused(ctest_t *test) {
    outcall_go event = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    bench_init_view(&view, bench_fake_image_url, NULL);
    cap_buf[0] = (char)0xD0;
    view.text = (core_str_t){cap_buf, 1};
    CHECK_EQ_I64(test, bench_build(&view, &event, &req), INSTAGRAM_REFUSE_BAD_UTF8);
}

static void t_hashtag_limit_at_30_and_31(ctest_t *test) {
    outcall_go event = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    bench_init_view(&view, bench_fake_image_url, NULL);
    view.text = (core_str_t){cap_buf, append_repeated(cap_buf, sizeof cap_buf, "#\xD0\xB0 ", 30)};
    CHECK_EQ_I64(test, bench_build(&view, &event, &req), INSTAGRAM_REFUSE_NONE);
    view.text = (core_str_t){cap_buf, append_repeated(cap_buf, sizeof cap_buf, "#\xD0\xB0 ", 31)};
    CHECK_EQ_I64(test, bench_build(&view, &event, &req), INSTAGRAM_REFUSE_TOO_MANY_HASHTAGS);
}

static void t_mention_limit_at_20_and_21_and_email_ignored(ctest_t *test) {
    outcall_go event = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    size_t pos;
    bench_init_view(&view, bench_fake_image_url, NULL);
    pos = append_repeated(cap_buf, sizeof cap_buf, "@user ", 20);
    memcpy(cap_buf + pos, "mail@example.invalid foo#bar # @!", 33);
    view.text = (core_str_t){cap_buf, pos + 33};
    CHECK_EQ_I64(test, bench_build(&view, &event, &req), INSTAGRAM_REFUSE_NONE);
    view.text = (core_str_t){cap_buf, append_repeated(cap_buf, sizeof cap_buf, "@user ", 21)};
    CHECK_EQ_I64(test, bench_build(&view, &event, &req), INSTAGRAM_REFUSE_TOO_MANY_MENTIONS);
}

static void t_descriptor_overrides_default_limits(ctest_t *test) {
    outcall_go event = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    bench_init_view(&view, bench_fake_image_url, NULL);
    view.has_desc = 1;
    view.desc.caption_max_chars = 10;
    view.desc.hashtag_max = 2;
    view.text = (core_str_t){cap_buf, ig_bench_fill_cyrillic(cap_buf, sizeof cap_buf, 10)};
    CHECK_EQ_I64(test, bench_build(&view, &event, &req), INSTAGRAM_REFUSE_NONE);
    view.text = (core_str_t){cap_buf, ig_bench_fill_cyrillic(cap_buf, sizeof cap_buf, 11)};
    CHECK_EQ_I64(test, bench_build(&view, &event, &req), INSTAGRAM_REFUSE_CAPTION_TOO_LONG);
    bench_init_view(&view, bench_fake_image_url, "#a #b #c");
    view.has_desc = 1;
    view.desc.caption_max_chars = 100;
    view.desc.hashtag_max = 2;
    CHECK_EQ_I64(test, bench_build(&view, &event, &req), INSTAGRAM_REFUSE_TOO_MANY_HASHTAGS);
}

static void t_default_limit_constants_match_literals(ctest_t *test) {
    instagram_limits lim = instagram_limits_from_desc(NULL);
    CHECK_EQ_U64(test, lim.caption_max_chars, 2200);
    CHECK_EQ_U64(test, lim.hashtag_max, 30);
    CHECK_EQ_U64(test, lim.mention_max, 20);
    CHECK_EQ_U64(test, INSTAGRAM_CONTAINER_ID_MAX, 31);
    CHECK_EQ_U64(test, INSTAGRAM_MEDIA_ID_MAX, 36);
}

static void t_encoded_body_over_cred_cap_is_refused(ctest_t *test) {
    outcall_go event = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    static char long_url[CALENDAR_IMAGE_URL_MAX];
    size_t pos = 28;
    bench_init_view(&view, NULL, NULL);
    memcpy(long_url, "https://cdn.example.invalid/", 28);
    while (pos < CALENDAR_IMAGE_URL_MAX) {
        long_url[pos] = (pos % 2 == 0) ? '/' : 'a';
        pos++;
    }
    view.image_count = 1u;
    view.images[0].has_url = 1u;
    view.images[0].url_len = CALENDAR_IMAGE_URL_MAX;
    memcpy(view.images[0].url, long_url, CALENDAR_IMAGE_URL_MAX);
    view.text = (core_str_t){cap_buf, ig_bench_fill_cyrillic(cap_buf, sizeof cap_buf, 2200)};
    CHECK_EQ_I64(test, bench_build(&view, &event, &req), INSTAGRAM_REFUSE_NONE);
    memset(view.images[0].url + 28, 'a', CALENDAR_IMAGE_URL_MAX - 28);
    CHECK_EQ_I64(test, bench_build(&view, &event, &req), INSTAGRAM_REFUSE_NONE);
    memset(cap_buf, '%', 5500);
    view.text = (core_str_t){cap_buf, 5500};
    CHECK_EQ_I64(test, bench_build(&view, &event, &req), INSTAGRAM_REFUSE_CAPTION_TOO_LONG);
    memset(cap_buf, '%', 2200);
    view.text = (core_str_t){cap_buf, 2200};
    view.has_desc = 1;
    view.desc.caption_max_chars = 6000;
    view.text = (core_str_t){cap_buf, 5500};
    CHECK_EQ_I64(test, bench_build(&view, &event, &req), INSTAGRAM_REFUSE_BODY_TOO_LONG);
}

CTEST_SUITE("instagram_limits",
            {"text_only_and_bad_image_urls_are_refused", t_text_only_and_bad_image_urls_are_refused},
            {"cyrillic_caption_at_exact_limit_passes_and_over_fails",
             t_cyrillic_caption_at_exact_limit_passes_and_over_fails},
            {"invalid_utf8_in_caption_is_refused", t_invalid_utf8_in_caption_is_refused},
            {"hashtag_limit_at_30_and_31", t_hashtag_limit_at_30_and_31},
            {"mention_limit_at_20_and_21_and_email_ignored", t_mention_limit_at_20_and_21_and_email_ignored},
            {"descriptor_overrides_default_limits", t_descriptor_overrides_default_limits},
            {"default_limit_constants_match_literals", t_default_limit_constants_match_literals},
            {"encoded_body_over_cred_cap_is_refused", t_encoded_body_over_cred_cap_is_refused})
