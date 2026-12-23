#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "systems/posting/channels/gbp/src/gbp_parse_part.h"

enum {
    LIST_UNSURE = 1,
    LIST_FOUND = 2,
    LIST_SEEN = 4,
    LIST_ENDED = 8,
    LIST_BAD = 16,
    LIST_TWICE = 32
};

static chan_whose_kind whose_post(const gbp_post_fields *post, const gbp_check_expect *expect) {
    channels_done_arg done;
    memset(&done, 0, sizeof done);
    if (!gbp_pack_remote_id((core_str_t){post->name, post->name_bytes}, &done)) return CHAN_WHOSE_OPEN;
    return chan_whose_of(&expect->look, (core_str_t){done.remote_id, done.remote_id_bytes});
}

static bool title_was_sent(core_str_t title, const gbp_check_expect *expect) {
    uint8_t hash[SHA256_BYTES];
    if (expect->title_hash == NULL) return core_str_eq(title, expect->title);
    return sha256_of(title.ptr, title.len, hash) && memcmp(hash, expect->title_hash, sizeof hash) == 0;
}

static bool start_differs(const gbp_post_start *start, const gbp_civil *local) {
    if (local->year < 0 || start->year != (uint32_t)local->year) return true;
    if (start->month != local->month || start->day != local->day) return true;
    return start->hours != local->hours || start->minutes != local->minutes;
}

static uint8_t judge_event(const gbp_post_fields *post, const gbp_check_expect *expect) {
    core_str_t title = {post->title, post->title_bytes};
    if (post->seen_title == 0 || !title_was_sent(title, expect)) return 0;
    if (expect->has_start == 0) return LIST_FOUND;
    if (post->seen_date == 0) return LIST_UNSURE;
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
    chan_whose_kind whose;
    uint8_t found;
    if (post->bad_shape != 0) return LIST_BAD;
    if (input->has_expect == 0) return LIST_UNSURE;
    if (expect->own_id.len > 0) return judge_own(post, expect->own_id);
    whose = whose_post(post, expect);
    if (whose == CHAN_WHOSE_OTHER) return 0;
    if (post->create_valid == 0) return LIST_UNSURE;
    if (post->create_utc < expect->call_start_utc) return 0;
    found = judge_event(post, expect);
    return found == LIST_FOUND && whose == CHAN_WHOSE_MAYBE ? LIST_TWICE : found;
}

static bool is_same_post(const gbp_post_fields *left, const gbp_post_fields *right) {
    return core_str_eq((core_str_t){left->name, left->name_bytes}, (core_str_t){right->name, right->name_bytes});
}

static bool check_one_item(gbp_parse_work *work, const gbp_parse_input *input, gbp_post_fields *matched,
                           uint8_t *flags) {
    uint8_t found;
    if (!gbp_json_parse_post_object(&work->parser, &work->post)) return false;
    found = judge_post(&work->post, input);
    if (found == LIST_FOUND && (*flags & LIST_FOUND) == 0) *matched = work->post;
    else if (found == LIST_FOUND && !is_same_post(matched, &work->post)) *flags |= LIST_TWICE;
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

static uint8_t found_verdict(uint8_t flags, const gbp_parse_input *input, const gbp_post_fields *matched) {
    core_str_t name = {matched->name, matched->name_bytes};
    bool whole = matched->seen_state != 0 && gbp_valid_post_name(name) && (flags & LIST_TWICE) == 0;
    if (input->expect.own_id.len > 0) {
        return matched->post_state == GBP_POST_REJECTED ? CHANNELS_CHECK_REJECTED_AFTER : CHANNELS_CHECK_PRESENT;
    }
    const uint8_t verdict = whole ? gbp_state_verdict(matched, input) : CHANNELS_CHECK_UNSURE;
    const bool partly_read = (flags & (LIST_UNSURE | LIST_BAD)) != 0;
    return partly_read && verdict == CHANNELS_CHECK_REJECTED_AFTER ? CHANNELS_CHECK_UNSURE : verdict;
}

static uint8_t finish_check(uint8_t flags, const gbp_parse_input *input, const gbp_post_fields *matched) {
    if ((flags & LIST_FOUND) != 0) return found_verdict(flags, input, matched);
    if ((flags & LIST_TWICE) != 0) return CHANNELS_CHECK_UNSURE;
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
    if (more && (kind != JP_STRING || tok.overlong || tok.text.len > 0)) *flags |= LIST_UNSURE;
    return gbp_json_skip_value(&work->parser, kind);
}

uint8_t gbp_check_list(gbp_parse_work *work, const gbp_parse_input *input, gbp_post_fields *matched) {
    jpull_tok_t tok;
    uint8_t flags = 0;
    memset(matched, 0, sizeof *matched);
    if (!gbp_json_open(work, input->body)) return CHANNELS_CHECK_NONE;
    if (jpull_next(&work->parser, &tok) != JP_BEGIN_OBJ) return CHANNELS_CHECK_NONE;
    while ((flags & LIST_ENDED) == 0) {
        if (!take_list_member(work, input, matched, &flags)) return CHANNELS_CHECK_NONE;
    }
    if (!gbp_json_expect_end(&work->parser)) return CHANNELS_CHECK_NONE;
    return finish_check(flags, input, matched);
}
