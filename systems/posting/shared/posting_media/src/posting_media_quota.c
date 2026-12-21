#include <string.h>

#include "lib/fmt/jpull/jpull.h"
#include "systems/posting/shared/posting_media/posting_media.h"

enum {
    QUOTA_EXPECT_NONE = 0,
    QUOTA_EXPECT_DATA = 1,
    QUOTA_EXPECT_USAGE = 2,
    QUOTA_EXPECT_CONFIG = 3,
    QUOTA_EXPECT_TOTAL = 4,
    QUOTA_TOKEN_CAP = 9000,
    QUOTA_MAX_DEPTH = 16
};

typedef enum quota_candidate {
    QUOTA_CANDIDATE_ROOT = 0,
    QUOTA_CANDIDATE_DATA = 1
} quota_candidate;

typedef struct quota_walk {
    posting_media_quota_verdict *dest;
    uint32_t depth;
    uint32_t config_depth;
    uint32_t usage;
    uint32_t total;
    uint8_t expect;
    uint8_t candidate;
    uint8_t seen_data;
    uint8_t in_data;
    uint8_t data_started;
    uint8_t in_first;
    uint8_t in_config;
    uint8_t root_usage;
    uint8_t root_total;
    uint8_t data_usage;
    uint8_t data_total;
    uint8_t reserved[3];
} quota_walk;

static bool parse_u32_digits(core_str_t text, uint32_t *value_out) {
    uint64_t total = 0;
    if (value_out == NULL || text.ptr == NULL || text.len == 0) return false;
    for (size_t pos = 0; pos < text.len; pos++) {
        unsigned char byte = (unsigned char)text.ptr[pos];
        if (byte < '0' || byte > '9') return false;
        total = total * 10u + (uint64_t)(byte - '0');
        if (total > UINT32_MAX) return false;
    }
    memcpy(value_out, &total, sizeof *value_out);
    return true;
}

static bool set_usage(quota_walk *walk, uint32_t value) {
    if (walk->candidate == QUOTA_CANDIDATE_DATA) {
        if (walk->data_usage != 0) { walk->dest->malformed = true; return false; }
        walk->data_usage = 1;
    } else {
        if (walk->root_usage != 0) { walk->dest->malformed = true; return false; }
        walk->root_usage = 1;
    }
    walk->usage = value;
    return true;
}

static bool set_total(quota_walk *walk, uint32_t value) {
    if (walk->candidate == QUOTA_CANDIDATE_DATA) {
        if (walk->data_total != 0) { walk->dest->malformed = true; return false; }
        walk->data_total = 1;
    } else {
        if (walk->root_total != 0) { walk->dest->malformed = true; return false; }
        walk->root_total = 1;
    }
    walk->total = value;
    return true;
}

static bool quota_key_root(quota_walk *walk, core_str_t key) {
    if (core_str_eq(key, core_str_from_cstr("data"))) {
        if (walk->seen_data != 0) { walk->dest->malformed = true; return false; }
        walk->seen_data = 1;
        walk->expect = QUOTA_EXPECT_DATA;
        return true;
    }
    if (walk->seen_data != 0) return true;
    if (core_str_eq(key, core_str_from_cstr("quota_usage"))) {
        walk->candidate = QUOTA_CANDIDATE_ROOT;
        walk->expect = QUOTA_EXPECT_USAGE;
        return true;
    }
    if (core_str_eq(key, core_str_from_cstr("config"))) {
        walk->candidate = QUOTA_CANDIDATE_ROOT;
        walk->expect = QUOTA_EXPECT_CONFIG;
        return true;
    }
    return true;
}

static bool quota_key_first(quota_walk *walk, core_str_t key) {
    if (core_str_eq(key, core_str_from_cstr("quota_usage"))) {
        walk->candidate = QUOTA_CANDIDATE_DATA;
        walk->expect = QUOTA_EXPECT_USAGE;
        return true;
    }
    if (core_str_eq(key, core_str_from_cstr("config"))) {
        walk->candidate = QUOTA_CANDIDATE_DATA;
        walk->expect = QUOTA_EXPECT_CONFIG;
        return true;
    }
    return true;
}

static bool quota_key_config(quota_walk *walk, core_str_t key) {
    if (!core_str_eq(key, core_str_from_cstr("quota_total"))) return true;
    walk->expect = QUOTA_EXPECT_TOTAL;
    return true;
}

static void handle_key(quota_walk *walk, const jpull_tok_t *tok) {
    if (tok->overlong) { walk->dest->malformed = true; return; }
    if (walk->depth == 1) { quota_key_root(walk, tok->text); return; }
    if (walk->depth == 3 && walk->in_first != 0) { quota_key_first(walk, tok->text); return; }
    if (walk->in_config != 0 && walk->depth == walk->config_depth) quota_key_config(walk, tok->text);
}

static void handle_open(quota_walk *walk, jpull_kind_t kind) {
    walk->depth++;
    if (walk->expect == QUOTA_EXPECT_CONFIG) {
        if (kind != JP_BEGIN_OBJ) { walk->dest->malformed = true; return; }
        walk->in_config = 1;
        walk->config_depth = walk->depth;
        walk->expect = QUOTA_EXPECT_NONE;
        return;
    }
    if (walk->expect == QUOTA_EXPECT_DATA) {
        if (kind != JP_BEGIN_ARR || walk->depth != 2) { walk->dest->malformed = true; return; }
        walk->in_data = 1;
        walk->expect = QUOTA_EXPECT_NONE;
        return;
    }
    if (kind == JP_BEGIN_OBJ && walk->in_data != 0 && walk->depth == 3 && walk->data_started == 0) {
        walk->data_started = 1;
        walk->in_first = 1;
    }
}

static void close_first(quota_walk *walk, jpull_kind_t kind) {
    if (walk->in_first != 0 && kind == JP_END_OBJ && walk->depth == 3) walk->in_first = 0;
}

static void close_config(quota_walk *walk, jpull_kind_t kind) {
    if (walk->in_config != 0 && kind == JP_END_OBJ && walk->depth == walk->config_depth) walk->in_config = 0;
}

static void close_data(quota_walk *walk, jpull_kind_t kind) {
    if (walk->in_data != 0 && kind == JP_END_ARR && walk->depth == 2) walk->in_data = 0;
}

static void handle_close(quota_walk *walk, jpull_kind_t kind) {
    close_first(walk, kind);
    close_config(walk, kind);
    close_data(walk, kind);
    if (walk->depth > 0) walk->depth--;
    walk->expect = QUOTA_EXPECT_NONE;
}

static void handle_value(quota_walk *walk, const jpull_tok_t *tok) {
    uint32_t value = 0;
    if (walk->expect == QUOTA_EXPECT_NONE) return;
    if (walk->expect != QUOTA_EXPECT_USAGE && walk->expect != QUOTA_EXPECT_TOTAL) {
        walk->dest->malformed = true;
        return;
    }
    if (tok->kind != JP_NUMBER || tok->overlong || !parse_u32_digits(tok->text, &value)) {
        walk->dest->malformed = true;
        return;
    }
    if (walk->expect == QUOTA_EXPECT_USAGE) (void)set_usage(walk, value);
    else (void)set_total(walk, value);
    walk->expect = QUOTA_EXPECT_NONE;
}

static void handle_token(quota_walk *walk, const jpull_tok_t *tok) {
    if (tok->kind == JP_BEGIN_OBJ || tok->kind == JP_BEGIN_ARR) { handle_open(walk, tok->kind); return; }
    if (tok->kind == JP_END_OBJ || tok->kind == JP_END_ARR) { handle_close(walk, tok->kind); return; }
    if (tok->kind == JP_KEY) { handle_key(walk, tok); return; }
    handle_value(walk, tok);
}

static bool quota_feed(core_str_t body, unsigned char *tok_room, size_t tok_cap, jpull_t *pull) {
    jpull_limits_t limits = {.max_depth = QUOTA_MAX_DEPTH, .max_string = QUOTA_TOKEN_CAP, .skip_overlong = true};
    if (body.len == 0 || body.ptr == NULL || tok_room == NULL || tok_cap == 0) return false;
    return jpull_init(pull, tok_room, tok_cap, &limits) && jpull_feed(pull, body, true);
}

static bool quota_scan(core_str_t body, unsigned char *tok_room, size_t tok_cap, quota_walk *walk) {
    jpull_t pull;
    jpull_tok_t tok;
    if (!quota_feed(body, tok_room, tok_cap, &pull) || jpull_next(&pull, &tok) != JP_BEGIN_OBJ) return false;
    handle_token(walk, &tok);
    while (!walk->dest->malformed) {
        jpull_kind_t kind = jpull_next(&pull, &tok);
        if (kind == JP_END) return true;
        if (kind == JP_ERROR || kind == JP_NEED_MORE) return false;
        handle_token(walk, &tok);
    }
    return false;
}

static bool quota_choose(quota_walk *walk, posting_media_quota_verdict *dest) {
    if (walk->seen_data != 0) {
        if (walk->data_started == 0 || walk->data_usage == 0 || walk->data_total == 0) return false;
        dest->used = walk->usage;
        dest->total = walk->total;
        return true;
    }
    if (walk->root_usage == 0 || walk->root_total == 0) return false;
    dest->used = walk->usage;
    dest->total = walk->total;
    return true;
}

bool posting_media_parse_quota(core_str_t body, unsigned char *tok_room, size_t tok_cap,
                               posting_media_quota_verdict *dest) {
    quota_walk walk;
    memset(dest, 0, sizeof *dest);
    memset(&walk, 0, sizeof walk);
    walk.dest = dest;
    if (!quota_scan(body, tok_room, tok_cap, &walk)) { dest->malformed = true; return false; }
    if (!quota_choose(&walk, dest)) { dest->malformed = true; return false; }
    dest->valid = true;
    return true;
}
