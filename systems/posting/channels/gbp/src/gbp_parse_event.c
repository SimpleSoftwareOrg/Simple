#include "systems/posting/channels/gbp/src/gbp_parse_part.h"

static uint32_t *start_field(gbp_post_start *start, core_str_t key) {
    if (core_str_eq(key, core_str_from_cstr("year"))) return &start->year;
    if (core_str_eq(key, core_str_from_cstr("month"))) return &start->month;
    if (core_str_eq(key, core_str_from_cstr("day"))) return &start->day;
    if (core_str_eq(key, core_str_from_cstr("hours"))) return &start->hours;
    if (core_str_eq(key, core_str_from_cstr("minutes"))) return &start->minutes;
    return NULL;
}

static bool read_start_part(jpull_t *parser, gbp_post_fields *post) {
    jpull_tok_t tok;
    jpull_kind_t kind = jpull_next(parser, &tok);
    if (kind != JP_BEGIN_OBJ) {
        post->bad_shape = 1;
        return gbp_json_skip_value(parser, kind);
    }
    for (kind = jpull_next(parser, &tok); kind == JP_KEY; kind = jpull_next(parser, &tok)) {
        uint32_t *field = tok.overlong ? NULL : start_field(&post->start, tok.text);
        kind = jpull_next(parser, &tok);
        if (field != NULL && (kind != JP_NUMBER || tok.overlong || !gbp_json_u32(tok.text, field))) post->bad_shape = 1;
        if (!gbp_json_skip_value(parser, kind)) return false;
    }
    return kind == JP_END_OBJ;
}

static bool read_schedule_member(jpull_t *parser, core_str_t key, gbp_post_fields *post) {
    jpull_tok_t tok;
    if (core_str_eq(key, core_str_from_cstr("startTime"))) return read_start_part(parser, post);
    if (!core_str_eq(key, core_str_from_cstr("startDate"))) return gbp_json_skip_value(parser, jpull_next(parser, &tok));
    if (post->seen_date != 0) post->bad_shape = 1;
    post->seen_date = 1;
    return read_start_part(parser, post);
}

static bool read_schedule(jpull_t *parser, gbp_post_fields *post) {
    jpull_tok_t tok;
    jpull_kind_t kind = jpull_next(parser, &tok);
    if (kind != JP_BEGIN_OBJ) {
        post->bad_shape = 1;
        return gbp_json_skip_value(parser, kind);
    }
    for (kind = jpull_next(parser, &tok); kind == JP_KEY; kind = jpull_next(parser, &tok)) {
        core_str_t key = tok.overlong ? core_str_from_cstr("") : tok.text;
        if (!read_schedule_member(parser, key, post)) return false;
    }
    return kind == JP_END_OBJ;
}

static bool read_event_member(jpull_t *parser, core_str_t key, gbp_post_fields *post) {
    gbp_text_slot title = {post->title, sizeof post->title, &post->title_bytes, &post->seen_title};
    jpull_tok_t tok;
    if (core_str_eq(key, core_str_from_cstr("title"))) return gbp_json_read_text(parser, &title, post);
    if (core_str_eq(key, core_str_from_cstr("schedule"))) return read_schedule(parser, post);
    return gbp_json_skip_value(parser, jpull_next(parser, &tok));
}

bool gbp_json_read_event(jpull_t *parser, gbp_post_fields *post) {
    jpull_tok_t tok;
    jpull_kind_t kind = jpull_next(parser, &tok);
    if (post->seen_event != 0 || kind != JP_BEGIN_OBJ) post->bad_shape = 1;
    post->seen_event = 1;
    if (kind != JP_BEGIN_OBJ) return gbp_json_skip_value(parser, kind);
    for (kind = jpull_next(parser, &tok); kind == JP_KEY; kind = jpull_next(parser, &tok)) {
        core_str_t key = tok.overlong ? core_str_from_cstr("") : tok.text;
        if (!read_event_member(parser, key, post)) return false;
    }
    return kind == JP_END_OBJ;
}
