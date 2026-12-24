#include <string.h>

#include "systems/posting/channels/gbp/src/gbp_parse_part.h"

enum {
    LIST_UNSURE = 1,
    LIST_FOUND = 2,
    LIST_SEEN = 4,
    LIST_ENDED = 8,
    LIST_BAD = 16,
    LIST_TWICE = 32,
    LIST_MORE = 64,
    LIST_MAYBE = 128
};

static bool belongs_to_other(const gbp_post_fields *post, const gbp_check_expect *expect) {
    channels_done_arg done;
    memset(&done, 0, sizeof done);
    if (!gbp_pack_remote_id((core_str_t){post->name, post->name_bytes}, &done)) return false;
    return chan_whose_of(&expect->look, (core_str_t){done.remote_id, done.remote_id_bytes}) == CHAN_WHOSE_OTHER;
}

static bool start_differs(const gbp_post_start *start, const gbp_civil *local) {
    if (local->year < 0 || start->year != (uint32_t)local->year) return true;
    if (start->month != local->month || start->day != local->day) return true;
    return start->hours != local->hours || start->minutes != local->minutes;
}

static uint8_t judge_event(const gbp_post_fields *post, const gbp_check_expect *expect) {
    core_str_t title = {post->title, post->title_bytes};
    if (post->seen_title == 0 || !core_str_eq(title, expect->title)) return 0;
    if (expect->has_start == 0) return LIST_FOUND;
    if (post->seen_date == 0) return LIST_UNSURE | LIST_MAYBE;
    return start_differs(&post->start, &expect->start_local) ? 0 : LIST_FOUND;
}

static uint8_t judge_own(const gbp_post_fields *post, core_str_t own_id) {
    channels_done_arg done;
    memset(&done, 0, sizeof done);
    if (!gbp_pack_remote_id((core_str_t){post->name, post->name_bytes}, &done)) return LIST_UNSURE;
    return core_str_eq(own_id, (core_str_t){done.remote_id, done.remote_id_bytes}) ? LIST_FOUND : 0;
}

static uint8_t judge_post(const gbp_post_fields *post, const gbp_parse_input *input) {
    const gbp_check_expect *expect = &input->expect;
    if (post->bad_shape != 0) return LIST_BAD;
    if (input->has_expect == 0) return LIST_UNSURE;
    if (expect->own_id.len > 0) return judge_own(post, expect->own_id);
    if (belongs_to_other(post, expect)) return 0;
    if (post->create_valid == 0) return judge_event(post, expect) == 0 ? LIST_UNSURE : LIST_UNSURE | LIST_MAYBE;
    if (post->create_utc < expect->call_start_utc) return 0;
    return judge_event(post, expect);
}

static bool check_one_item(gbp_parse_work *work, const gbp_parse_input *input, gbp_post_fields *matched,
                           uint8_t *flags) {
    uint8_t found;
    if (!gbp_json_parse_post_object(&work->parser, &work->post)) return false;
    found = judge_post(&work->post, input);
    if (found == LIST_FOUND && (*flags & LIST_FOUND) == 0) *matched = work->post;
    else if (found == LIST_FOUND) *flags |= LIST_TWICE;
    *flags |= found;
    return true;
}

static bool walk_posts_array(gbp_parse_work *work, const gbp_parse_input *input, gbp_post_fields *matched,
                             uint8_t *flags) {
    jpull_tok_t tok;
    jpull_kind_t kind = jpull_next(&work->parser, &tok);
    if (kind != JP_BEGIN_ARR || (*flags & LIST_SEEN) != 0) return false;
    *flags |= LIST_SEEN;
    for (kind = jpull_next(&work->parser, &tok); kind != JP_END_ARR; kind = jpull_next(&work->parser, &tok)) {
        if (kind == JP_BEGIN_OBJ) {
            if (!check_one_item(work, input, matched, flags)) return false;
            continue;
        }
        *flags |= LIST_BAD;
        if (!gbp_json_skip_value(&work->parser, kind)) return false;
    }
    return true;
}

uint8_t gbp_state_verdict(const gbp_post_fields *post, const gbp_parse_input *input) {
    if (post->post_state == GBP_POST_LIVE) return CHANNELS_CHECK_PRESENT;
    if (post->post_state == GBP_POST_REJECTED) return CHANNELS_CHECK_REJECTED_AFTER;
    if (post->post_state == GBP_POST_PROCESSING && input->is_live == 0) return CHANNELS_CHECK_PRESENT;
    return CHANNELS_CHECK_UNSURE;
}

static uint8_t doubt_of(uint8_t flags, const gbp_parse_input *input) {
    if ((flags & LIST_FOUND) == 0 || input->expect.own_id.len > 0) return 0;
    if ((flags & (LIST_TWICE | LIST_MAYBE)) != 0) return CHANNELS_DONE_FLAG_TWO_FIT;
    return (flags & LIST_MORE) != 0 ? CHANNELS_DONE_FLAG_LIST_GOES_ON : 0;
}

static uint8_t found_verdict(uint8_t flags, const gbp_parse_input *input, const gbp_post_fields *matched) {
    core_str_t name = {matched->name, matched->name_bytes};
    bool whole = matched->seen_state != 0 && gbp_valid_post_name(name) && doubt_of(flags, input) == 0;
    if (input->expect.own_id.len > 0) {
        return matched->post_state == GBP_POST_REJECTED ? CHANNELS_CHECK_REJECTED_AFTER : CHANNELS_CHECK_PRESENT;
    }
    return whole ? gbp_state_verdict(matched, input) : CHANNELS_CHECK_UNSURE;
}

static uint8_t finish_check(uint8_t flags, const gbp_parse_input *input, const gbp_post_fields *matched) {
    if ((flags & LIST_FOUND) != 0) return found_verdict(flags, input, matched);
    if ((flags & LIST_BAD) != 0) return CHANNELS_CHECK_NONE;
    if (input->has_expect == 0 || input->expect.is_changed != 0 || (flags & LIST_UNSURE) != 0) return CHANNELS_CHECK_UNSURE;
    return CHANNELS_CHECK_ABSENT;
}

static bool take_list_member(gbp_parse_work *work, const gbp_parse_input *input, gbp_post_fields *matched,
                             uint8_t *flags) {
    jpull_tok_t tok;
    jpull_kind_t kind = jpull_next(&work->parser, &tok);
    bool more = false;
    if (kind == JP_END_OBJ) {
        *flags |= LIST_ENDED;
        return true;
    }
    if (kind != JP_KEY) return false;
    if (!tok.overlong && core_str_eq(tok.text, core_str_from_cstr("localPosts"))) {
        return walk_posts_array(work, input, matched, flags);
    }
    more = !tok.overlong && core_str_eq(tok.text, core_str_from_cstr("nextPageToken"));
    kind = jpull_next(&work->parser, &tok);
    if (more && (kind != JP_STRING || tok.overlong || tok.text.len > 0)) *flags |= LIST_UNSURE | LIST_MORE;
    return gbp_json_skip_value(&work->parser, kind);
}

uint8_t gbp_check_list(gbp_parse_work *work, const gbp_parse_input *input, gbp_post_fields *matched,
                       uint8_t *doubt) {
    jpull_tok_t tok;
    uint8_t flags = 0;
    memset(matched, 0, sizeof *matched);
    if (!gbp_json_open(work, input->body)) return CHANNELS_CHECK_NONE;
    if (jpull_next(&work->parser, &tok) != JP_BEGIN_OBJ) return CHANNELS_CHECK_NONE;
    while ((flags & LIST_ENDED) == 0) {
        if (!take_list_member(work, input, matched, &flags)) return CHANNELS_CHECK_NONE;
    }
    if (!gbp_json_expect_end(&work->parser)) return CHANNELS_CHECK_NONE;
    *doubt = doubt_of(flags, input);
    return finish_check(flags, input, matched);
}
