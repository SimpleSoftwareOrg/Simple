#include "systems/posting/channels/facebook/src/facebook_parse_priv.h"

#include <string.h>

typedef struct send_fields {
    bool seen_id;
    bool seen_post_id;
    uint8_t remote_len;
    uint8_t pad;
    char remote_id[FACEBOOK_DONE_REMOTE_ID_MAX];
} send_fields;

typedef struct check_row {
    bool seen_id;
    bool seen_msg;
    bool seen_time;
    bool unusable;
    bool has_time;
    uint8_t id_len;
    uint8_t msg_len;
    uint8_t pad;
    int64_t created_utc;
    char row_id[FACEBOOK_DONE_REMOTE_ID_MAX];
    uint8_t msg_prefix[FACEBOOK_CHECK_PREFIX_BYTES];
} check_row;

typedef struct check_state {
    bool is_own;
    bool saw_unusable;
    uint8_t matched_len;
    uint8_t fits;
    uint32_t rows;
    char matched_id[FACEBOOK_DONE_REMOTE_ID_MAX];
} check_state;

static bool key_is(core_str_t key, const char *word) {
    size_t word_len = strlen(word);
    return key.len == word_len && memcmp(key.ptr, word, word_len) == 0;
}

static bool copy_remote_id(core_str_t value, char dst[FACEBOOK_DONE_REMOTE_ID_MAX], uint8_t *out_len) {
    uint8_t len_u8 = 0u;
    if (value.len == 0 || value.len > FACEBOOK_DONE_REMOTE_ID_MAX) return false;
    memcpy(dst, value.ptr, value.len);
    memcpy(&len_u8, &value.len, 1);
    *out_len = len_u8;
    return true;
}

static bool take_send_id(const jpull_tok_t *tok, bool is_photo, send_fields *fields) {
    if (fields->seen_id || tok->kind != JP_STRING || tok->overlong) return false;
    fields->seen_id = true;
    if (is_photo) return facebook_is_digits(tok->text);
    return facebook_is_compound_post_id(tok->text) && copy_remote_id(tok->text, fields->remote_id, &fields->remote_len);
}

static bool take_send_post_id(const jpull_tok_t *tok, send_fields *fields) {
    if (fields->seen_post_id || tok->kind != JP_STRING || tok->overlong) return false;
    fields->seen_post_id = true;
    return facebook_is_compound_post_id(tok->text) && copy_remote_id(tok->text, fields->remote_id, &fields->remote_len);
}

static bool read_send_field(facebook_parse_work *work, core_str_t key, bool is_photo, send_fields *fields) {
    bool is_id = key_is(key, "id");
    bool is_post_id = key_is(key, "post_id");
    jpull_tok_t tok;
    if (jpull_next(&work->pull, &tok) == JP_ERROR) return false;
    if (is_id) return take_send_id(&tok, is_photo, fields);
    if (is_post_id) return take_send_post_id(&tok, fields);
    return facebook_pull_skip_value(&work->pull, &tok);
}

static bool finish_send(const send_fields *fields, bool is_photo, channels_done_arg *done) {
    if (!fields->seen_id || fields->remote_len == 0) return false;
    if (is_photo && !fields->seen_post_id) return false;
    done->remote_id_bytes = fields->remote_len;
    memcpy(done->remote_id, fields->remote_id, fields->remote_len);
    return true;
}

bool facebook_parse_send_ok(facebook_parse_work *work, core_str_t body, bool is_photo, channels_done_arg *done) {
    jpull_tok_t tok;
    send_fields fields;
    memset(&fields, 0, sizeof fields);
    if (!facebook_pull_open(work, body) || jpull_next(&work->pull, &tok) != JP_BEGIN_OBJ) return false;
    for (;;) {
        jpull_kind_t kind = jpull_next(&work->pull, &tok);
        if (kind == JP_END_OBJ) break;
        if (kind != JP_KEY || !read_send_field(work, tok.text, is_photo, &fields)) return false;
    }
    if (jpull_next(&work->pull, &tok) != JP_END) return false;
    return finish_send(&fields, is_photo, done);
}

static bool read_success_member(facebook_parse_work *work, core_str_t key, bool *seen, bool *is_true) {
    bool is_success = key_is(key, "success");
    jpull_tok_t tok;
    if (jpull_next(&work->pull, &tok) == JP_ERROR) return false;
    if (!is_success) return facebook_pull_skip_value(&work->pull, &tok);
    if (*seen || (tok.kind != JP_TRUE && tok.kind != JP_FALSE)) return false;
    *seen = true;
    *is_true = tok.kind == JP_TRUE;
    return true;
}

bool facebook_parse_bool_success(facebook_parse_work *work, core_str_t body) {
    jpull_tok_t tok;
    bool seen = false;
    bool is_true = false;
    if (!facebook_pull_open(work, body) || jpull_next(&work->pull, &tok) != JP_BEGIN_OBJ) return false;
    for (;;) {
        jpull_kind_t kind = jpull_next(&work->pull, &tok);
        if (kind == JP_END_OBJ) break;
        if (kind != JP_KEY || !read_success_member(work, tok.text, &seen, &is_true)) return false;
    }
    return jpull_next(&work->pull, &tok) == JP_END && seen && is_true;
}

static bool read_row_message(core_str_t body, const jpull_tok_t *tok, check_row *row) {
    size_t copy;
    if (row->seen_msg) return false;
    row->seen_msg = true;
    if (tok->kind != JP_STRING) { row->unusable = true; return true; }
    if (tok->overlong) {
        if (!facebook_decode_prefix(body, tok->offset, row->msg_prefix, &row->msg_len)) row->unusable = true;
        return true;
    }
    copy = tok->text.len <= FACEBOOK_CHECK_PREFIX_BYTES ? tok->text.len : FACEBOOK_CHECK_PREFIX_BYTES;
    if (copy > 0) memcpy(row->msg_prefix, tok->text.ptr, copy);
    if (copy <= FACEBOOK_CHECK_PREFIX_BYTES) memcpy(&row->msg_len, &copy, 1);
    return true;
}

static bool read_row_id(const jpull_tok_t *tok, check_row *row) {
    if (row->seen_id) return false;
    row->seen_id = true;
    if (tok->kind != JP_STRING || tok->overlong) { row->unusable = true; return true; }
    if (!facebook_is_compound_post_id(tok->text) || !copy_remote_id(tok->text, row->row_id, &row->id_len)) {
        row->unusable = true;
    }
    return true;
}

static bool read_row_time(const jpull_tok_t *tok, check_row *row) {
    if (row->seen_time) return false;
    row->seen_time = true;
    if (tok->kind != JP_STRING || tok->overlong) {
        row->unusable = true;
    } else if (facebook_parse_iso_utc(tok->text, &row->created_utc)) {
        row->has_time = true;
    } else {
        row->unusable = true;
    }
    return true;
}

static bool read_row_field(facebook_parse_work *work, core_str_t body, core_str_t key, check_row *row) {
    bool is_id = key_is(key, "id");
    bool is_msg = key_is(key, "message");
    bool is_time = key_is(key, "created_time");
    jpull_tok_t tok;
    if (jpull_next(&work->pull, &tok) == JP_ERROR) return false;
    if (is_id) return read_row_id(&tok, row);
    if (is_msg) return read_row_message(body, &tok, row);
    if (is_time) return read_row_time(&tok, row);
    return facebook_pull_skip_value(&work->pull, &tok);
}

static bool row_is_usable(const check_row *row) {
    return !row->unusable && row->seen_id && row->seen_msg && row->has_time && row->id_len > 0;
}

static bool text_expected(const facebook_parse_input *input) {
    return input->prefix_bytes > 0 && input->prefix_bytes <= FACEBOOK_CHECK_PREFIX_BYTES && input->call_start_us >= 0;
}

static bool row_text_matches(const facebook_parse_input *input, const check_row *row) {
    if (row->has_time && row->created_utc < input->call_start_us / 1000000) return false;
    if (!row->seen_msg || row->msg_len < input->prefix_bytes) return false;
    return memcmp(row->msg_prefix, input->prefix, input->prefix_bytes) == 0;
}

static void keep_match(const check_row *row, check_state *state) {
    state->matched_len = row->id_len;
    memcpy(state->matched_id, row->row_id, row->id_len);
}

static void judge_text(const facebook_parse_input *input, const check_row *row, check_state *state) {
    const bool is_usable = row_is_usable(row);
    if (!is_usable || !text_expected(input)) state->saw_unusable = true;
    if (!text_expected(input) || !row_text_matches(input, row)) return;
    if (state->fits < 2u) state->fits += 1u;
    if (is_usable) keep_match(row, state);
}

static void judge_row(const facebook_parse_input *input, const check_row *row, check_state *state) {
    core_str_t row_id = {row->row_id, row->id_len};
    chan_whose_kind whose = row->id_len > 0 ? chan_whose_of(&input->look, row_id) : CHAN_WHOSE_OPEN;
    if (whose == CHAN_WHOSE_OTHER || state->is_own) return;
    if (whose == CHAN_WHOSE_OPEN) {
        judge_text(input, row, state);
        return;
    }
    state->is_own = true;
    keep_match(row, state);
}

static bool read_data_row(facebook_parse_work *work, const facebook_parse_input *input, jpull_tok_t *first,
                          check_state *state) {
    check_row row;
    memset(&row, 0, sizeof row);
    state->rows += 1u;
    if (first->kind != JP_BEGIN_OBJ) {
        state->saw_unusable = true;
        return facebook_pull_skip_value(&work->pull, first);
    }
    for (;;) {
        jpull_tok_t tok;
        jpull_kind_t kind = jpull_next(&work->pull, &tok);
        if (kind == JP_END_OBJ) break;
        if (kind != JP_KEY || !read_row_field(work, input->body, tok.text, &row)) return false;
    }
    judge_row(input, &row, state);
    return true;
}

static bool read_data_array(facebook_parse_work *work, const facebook_parse_input *input, check_state *state) {
    jpull_tok_t tok;
    if (jpull_next(&work->pull, &tok) != JP_BEGIN_ARR) return false;
    for (;;) {
        jpull_kind_t kind = jpull_next(&work->pull, &tok);
        if (kind == JP_END_ARR) return true;
        if (kind == JP_ERROR || kind == JP_END || kind == JP_NEED_MORE) return false;
        if (!read_data_row(work, input, &tok, state)) return false;
    }
}

static uint8_t doubt_of(const check_state *state) {
    if (state->is_own || state->fits == 0) return 0;
    if (state->fits > 1u) return CHANNELS_DONE_FLAG_TWO_FIT;
    return state->rows >= FACEBOOK_CHECK_ROWS ? CHANNELS_DONE_FLAG_LIST_GOES_ON : 0;
}

static void store_check_verdict(const facebook_parse_input *input, const check_state *state, channels_done_arg *done) {
    const uint8_t doubt = doubt_of(state);
    bool unread = state->saw_unusable || state->rows >= FACEBOOK_CHECK_ROWS || (!input->by_name && !text_expected(input));
    done->flags |= doubt;
    if (doubt != 0) {
        done->check_verdict = CHANNELS_CHECK_UNSURE;
    } else if (state->matched_len > 0) {
        done->check_verdict = CHANNELS_CHECK_PRESENT;
        done->remote_id_bytes = state->matched_len;
        memcpy(done->remote_id, state->matched_id, state->matched_len);
    } else {
        done->check_verdict = unread ? CHANNELS_CHECK_UNSURE : CHANNELS_CHECK_ABSENT;
    }
}

static bool read_check_entry(facebook_parse_work *work, const facebook_parse_input *input, core_str_t key,
                             check_state *state) {
    if (key_is(key, "data")) return read_data_array(work, input, state);
    jpull_tok_t tok;
    if (jpull_next(&work->pull, &tok) == JP_ERROR) return false;
    return facebook_pull_skip_value(&work->pull, &tok);
}

static bool read_check_top(facebook_parse_work *work, const facebook_parse_input *input, bool *seen_data,
                           check_state *state) {
    jpull_tok_t tok;
    for (;;) {
        jpull_kind_t kind = jpull_next(&work->pull, &tok);
        if (kind == JP_END_OBJ) return true;
        if (kind != JP_KEY) return false;
        if (key_is(tok.text, "data")) {
            if (*seen_data) return false;
            *seen_data = true;
        }
        if (!read_check_entry(work, input, tok.text, state)) return false;
    }
}

bool facebook_parse_check_ok(facebook_parse_work *work, const facebook_parse_input *input, channels_done_arg *done) {
    jpull_tok_t tok;
    check_state state;
    bool seen_data = false;
    memset(&state, 0, sizeof state);
    if (!facebook_pull_open(work, input->body) || jpull_next(&work->pull, &tok) != JP_BEGIN_OBJ) return false;
    if (!read_check_top(work, input, &seen_data, &state)) return false;
    if (jpull_next(&work->pull, &tok) != JP_END || !seen_data) return false;
    store_check_verdict(input, &state, done);
    return true;
}
