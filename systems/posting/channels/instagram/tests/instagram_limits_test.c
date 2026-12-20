#include <string.h>

#include "ctest/ctest.h"
#include "systems/posting/channels/instagram/tests/instagram_bench.h"

static instagram_context ctx;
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
    bench_init_context(&ctx, NULL, "Just text");
    CHECK_EQ_I64(test, bench_build(&ctx, &event, &req), INSTAGRAM_REFUSE_NO_IMAGE);
    bench_init_context(&ctx, "", "Empty image");
    CHECK_EQ_I64(test, bench_build(&ctx, &event, &req), INSTAGRAM_REFUSE_NO_IMAGE);
    bench_init_context(&ctx, "http://cdn.example.invalid/a.jpg", "Plain http");
    CHECK_EQ_I64(test, bench_build(&ctx, &event, &req), INSTAGRAM_REFUSE_BAD_IMAGE_URL);
    bench_init_context(&ctx, "https://user:pass@cdn.example.invalid/a.jpg", "Userinfo");
    CHECK_EQ_I64(test, bench_build(&ctx, &event, &req), INSTAGRAM_REFUSE_BAD_IMAGE_URL);
    bench_init_context(&ctx, "https://cdn.example.invalid/a b.jpg", "Space");
    CHECK_EQ_I64(test, bench_build(&ctx, &event, &req), INSTAGRAM_REFUSE_BAD_IMAGE_URL);
}

static void t_cyrillic_caption_at_exact_limit_passes_and_over_fails(ctest_t *test) {
    outcall_go event = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    bench_secrets secrets = {.token = bench_fake_token, .user_id = bench_fake_user_id, .has_token = true, .has_user_id = true};
    bench_fill_dest dest = {.room = fill_room, .room_cap = sizeof fill_room};
    size_t len;
    bench_init_context(&ctx, bench_fake_image_url, NULL);
    len = bench_fill_cyrillic(ctx.caption, sizeof ctx.caption, 2200);
    ctx.caption_bytes = (uint16_t)len;
    CHECK_EQ_U64(test, len, 4400);
    CHECK_EQ_I64(test, bench_build(&ctx, &event, &req), INSTAGRAM_REFUSE_NONE);
    CHECK_EQ_I64(test, bench_fill_tpl(req.parts.body_tpl, CRED_BODY_MAX, &secrets, &dest), CRED_OK);
    len = bench_fill_cyrillic(ctx.caption, sizeof ctx.caption, 2201);
    ctx.caption_bytes = (uint16_t)len;
    CHECK_EQ_I64(test, bench_build(&ctx, &event, &req), INSTAGRAM_REFUSE_CAPTION_TOO_LONG);
}

static void t_invalid_utf8_in_caption_is_refused(ctest_t *test) {
    outcall_go event = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    bench_init_context(&ctx, bench_fake_image_url, NULL);
    ctx.caption[0] = (char)0xD0;
    ctx.caption_bytes = 1;
    CHECK_EQ_I64(test, bench_build(&ctx, &event, &req), INSTAGRAM_REFUSE_BAD_UTF8);
}

static void t_hashtag_limit_at_30_and_31(ctest_t *test) {
    outcall_go event = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    bench_init_context(&ctx, bench_fake_image_url, NULL);
    ctx.caption_bytes = (uint16_t)append_repeated(ctx.caption, sizeof ctx.caption, "#\xD0\xB0 ", 30);
    CHECK_EQ_I64(test, bench_build(&ctx, &event, &req), INSTAGRAM_REFUSE_NONE);
    ctx.caption_bytes = (uint16_t)append_repeated(ctx.caption, sizeof ctx.caption, "#\xD0\xB0 ", 31);
    CHECK_EQ_I64(test, bench_build(&ctx, &event, &req), INSTAGRAM_REFUSE_TOO_MANY_HASHTAGS);
}

static void t_mention_limit_at_20_and_21_and_email_ignored(ctest_t *test) {
    outcall_go event = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    size_t pos;
    bench_init_context(&ctx, bench_fake_image_url, NULL);
    pos = append_repeated(ctx.caption, sizeof ctx.caption, "@user ", 20);
    memcpy(ctx.caption + pos, "mail@example.invalid foo#bar # @!", 33);
    ctx.caption_bytes = (uint16_t)(pos + 33);
    CHECK_EQ_I64(test, bench_build(&ctx, &event, &req), INSTAGRAM_REFUSE_NONE);
    ctx.caption_bytes = (uint16_t)append_repeated(ctx.caption, sizeof ctx.caption, "@user ", 21);
    CHECK_EQ_I64(test, bench_build(&ctx, &event, &req), INSTAGRAM_REFUSE_TOO_MANY_MENTIONS);
}

static void t_descriptor_overrides_default_limits(ctest_t *test) {
    outcall_go event = bench_make_go(CHANNELS_OP_SEND, CHANNELS_STEP_CONTAINER, NULL);
    bench_init_context(&ctx, bench_fake_image_url, NULL);
    ctx.has_desc = 1;
    ctx.desc.caption_max_chars = 10;
    ctx.desc.hashtag_max = 2;
    ctx.caption_bytes = (uint16_t)bench_fill_cyrillic(ctx.caption, sizeof ctx.caption, 10);
    CHECK_EQ_I64(test, bench_build(&ctx, &event, &req), INSTAGRAM_REFUSE_NONE);
    ctx.caption_bytes = (uint16_t)bench_fill_cyrillic(ctx.caption, sizeof ctx.caption, 11);
    CHECK_EQ_I64(test, bench_build(&ctx, &event, &req), INSTAGRAM_REFUSE_CAPTION_TOO_LONG);
    bench_init_context(&ctx, bench_fake_image_url, "#a #b #c");
    ctx.has_desc = 1;
    ctx.desc.caption_max_chars = 100;
    ctx.desc.hashtag_max = 2;
    CHECK_EQ_I64(test, bench_build(&ctx, &event, &req), INSTAGRAM_REFUSE_TOO_MANY_HASHTAGS);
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
    size_t pos;
    bench_init_context(&ctx, NULL, NULL);
    memcpy(ctx.image_url, "https://cdn.example.invalid/", 28);
    pos = 28;
    while (pos + 1 < INSTAGRAM_IMAGE_URL_MAX) { ctx.image_url[pos++] = 'a'; }
    ctx.image_url_bytes = (uint16_t)pos;
    ctx.caption_bytes = (uint16_t)bench_fill_cyrillic(ctx.caption, sizeof ctx.caption, 2200);
    CHECK_EQ_I64(test, bench_build(&ctx, &event, &req), INSTAGRAM_REFUSE_NONE);
    ctx.image_url[pos - 1] = '%';
    CHECK_EQ_I64(test, bench_build(&ctx, &event, &req), INSTAGRAM_REFUSE_NONE);
    memset(ctx.image_url + 28, '~', 2000);
    ctx.image_url_bytes = 2028;
    CHECK_EQ_I64(test, bench_build(&ctx, &event, &req), INSTAGRAM_REFUSE_NONE);
    for (size_t idx = 28; idx < 2028; idx++) ctx.image_url[idx] = (idx % 2 == 0) ? '/' : 'a';
    CHECK_EQ_I64(test, bench_build(&ctx, &event, &req), INSTAGRAM_REFUSE_BODY_TOO_LONG);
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
