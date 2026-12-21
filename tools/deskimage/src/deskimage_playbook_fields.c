#include "tools/deskimage/src/deskimage_internal.h"

static bool deskimage_parse_fail_invalid(deskimage_parser *parser, const char *label, core_str_t token) {
    core_buf_t buf;
    deskimage_error_start_line(parser->error, &buf, parser->path, parser->line);
    core_buf_put_str(&buf, core_str_from_cstr("invalid "));
    core_buf_put_str(&buf, core_str_from_cstr(label));
    core_buf_put_str(&buf, core_str_from_cstr(": "));
    deskimage_put_repr(&buf, token);
    return false;
}

bool deskimage_parse_name_token(deskimage_parser *parser, core_str_t token, const char *label) {
    if (!deskimage_text_matches_name(token)) {
        return deskimage_parse_fail_invalid(parser, label, token);
    }
    return true;
}

bool deskimage_parse_uint_token(deskimage_parser *parser, core_str_t token, const char *label, uint64_t *out) {
    if (!deskimage_text_parse_uint(token, out)) {
        return deskimage_parse_fail_invalid(parser, label, token);
    }
    return true;
}

static uint32_t deskimage_rect_part_count(core_str_t token) {
    uint32_t count = 1;
    for (uint32_t index = 0; index < token.len; index++) {
        if (token.ptr[index] == ',') {
            count++;
        }
    }
    return count;
}

static bool deskimage_parse_rect_values(deskimage_parser *parser, core_str_t token, uint64_t values[4]) {
    uint32_t start = 0;
    uint32_t part = 0;
    for (uint32_t position = 0; position <= token.len; position++) {
        bool end = position == token.len || token.ptr[position] == ',';
        if (!end) {
            continue;
        }
        core_str_t value = {token.ptr + start, position - start};
        if (!deskimage_parse_uint_token(parser, value, "rect coordinate", &values[part])) {
            return false;
        }
        part++;
        start = position + 1u;
    }
    return true;
}

static bool deskimage_rect_in_frame(const uint64_t values[4]) {
    uint64_t pos_x = values[0];
    uint64_t pos_y = values[1];
    uint64_t width = values[2];
    uint64_t height = values[3];
    if (width == 0u || height == 0u) {
        return false;
    }
    if (pos_x > DESKIMAGE_FRAME_WIDTH || width > DESKIMAGE_FRAME_WIDTH - pos_x) {
        return false;
    }
    if (pos_y > DESKIMAGE_FRAME_HEIGHT || height > DESKIMAGE_FRAME_HEIGHT - pos_y) {
        return false;
    }
    return true;
}

static bool deskimage_parse_rect_fail_frame(deskimage_parser *parser, core_str_t token) {
    core_buf_t buf;
    deskimage_error_start_line(parser->error, &buf, parser->path, parser->line);
    core_buf_put_str(&buf, core_str_from_cstr("rect out of 1280x800 frame: "));
    deskimage_put_repr(&buf, token);
    return false;
}

bool deskimage_parse_rect_token(deskimage_parser *parser, core_str_t token) {
    uint64_t values[4] = {0, 0, 0, 0};
    if (deskimage_rect_part_count(token) != 4u) {
        core_buf_t buf;
        deskimage_error_start_line(parser->error, &buf, parser->path, parser->line);
        core_buf_put_str(&buf, core_str_from_cstr("invalid rect: "));
        deskimage_put_repr(&buf, token);
        return false;
    }
    if (!deskimage_parse_rect_values(parser, token, values)) {
        return false;
    }
    if (!deskimage_rect_in_frame(values)) {
        return deskimage_parse_rect_fail_frame(parser, token);
    }
    return true;
}
