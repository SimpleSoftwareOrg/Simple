#include <string.h>

#include "systems/posting/channels/gbp/src/gbp_parse_part.h"

static bool post_matches(const gbp_post_fields *post, const gbp_check_expect *expect) {
    core_str_t title = {post->title, post->title_bytes};
    if (post->seen_create == 0 || post->create_valid == 0 || post->seen_title == 0) return false;
    if (post->create_utc < expect->call_start_utc) return false;
    return core_str_eq(title, expect->title);
}

static bool item_ambiguous(const gbp_post_fields *post) {
    return post->seen_create == 0 || post->create_valid == 0;
}

static bool check_one_item(gbp_parse_work *work, const gbp_parse_input *input, gbp_post_fields *matched,
                           uint8_t *flags) {
    if (!gbp_json_parse_post_object(&work->parser, &work->post)) return false;
    if (input->has_expect == 0 || item_ambiguous(&work->post)) {
        *flags |= 1u;
        return true;
    }
    if ((*flags & 2u) == 0 && post_matches(&work->post, &input->expect)) {
        *matched = work->post;
        *flags |= 2u;
    }
    return true;
}

static bool walk_posts_array(gbp_parse_work *work, const gbp_parse_input *input, gbp_post_fields *matched,
                             uint8_t *flags) {
    jpull_tok_t tok;
    jpull_kind_t kind = jpull_next(&work->parser, &tok);
    if (kind != JP_BEGIN_ARR) return false;
    for (kind = jpull_next(&work->parser, &tok); kind != JP_END_ARR; kind = jpull_next(&work->parser, &tok)) {
        if (kind != JP_BEGIN_OBJ) return false;
        if (!check_one_item(work, input, matched, flags)) return false;
    }
    return true;
}

static uint8_t finish_check(uint8_t flags, const gbp_parse_input *input, const gbp_post_fields *matched) {
    if (input->has_expect == 0) return CHANNELS_CHECK_UNSURE;
    if ((flags & 2u) != 0) {
        core_str_t name = {matched->name, matched->name_bytes};
        if (matched->seen_name == 0 || !gbp_valid_post_name(name) || matched->post_state == GBP_POST_NONE) {
            return CHANNELS_CHECK_UNSURE;
        }
        return CHANNELS_CHECK_PRESENT;
    }
    if ((flags & 1u) != 0) return CHANNELS_CHECK_UNSURE;
    return CHANNELS_CHECK_ABSENT;
}

static bool take_list_member(gbp_parse_work *work, const gbp_parse_input *input, gbp_post_fields *matched,
                             uint8_t *state) {
    jpull_tok_t tok;
    jpull_kind_t kind;
    kind = jpull_next(&work->parser, &tok);
    if (kind == JP_END_OBJ) {
        *state |= 8u;
        return true;
    }
    if (kind != JP_KEY) return false;
    if (!tok.overlong && core_str_eq(tok.text, core_str_from_cstr("localPosts"))) {
        if ((*state & 4u) != 0 || !walk_posts_array(work, input, matched, state)) return false;
        *state |= 4u;
        return true;
    }
    kind = jpull_next(&work->parser, &tok);
    return gbp_json_skip_value(&work->parser, kind);
}

static bool walk_list_object(gbp_parse_work *work, const gbp_parse_input *input, gbp_post_fields *matched,
                             uint8_t *state) {
    while ((*state & 8u) == 0) {
        if (!take_list_member(work, input, matched, state)) return false;
    }
    return true;
}

uint8_t gbp_check_list(gbp_parse_work *work, const gbp_parse_input *input, gbp_post_fields *matched) {
    jpull_tok_t tok;
    uint8_t state = 0;
    memset(matched, 0, sizeof *matched);
    if (!gbp_json_open(work, input->body)) return CHANNELS_CHECK_NONE;
    if (jpull_next(&work->parser, &tok) != JP_BEGIN_OBJ) return CHANNELS_CHECK_NONE;
    if (!walk_list_object(work, input, matched, &state)) return CHANNELS_CHECK_NONE;
    if (!gbp_json_expect_end(&work->parser)) return CHANNELS_CHECK_NONE;
    return finish_check(state & 3u, input, matched);
}
