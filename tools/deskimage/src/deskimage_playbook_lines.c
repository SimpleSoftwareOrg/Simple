#include "tools/deskimage/src/deskimage_internal.h"

bool deskimage_playbook_fail_text(deskimage_parser *parser, const char *text) {
    return deskimage_error_text_line(parser->error, parser->path, parser->line, text);
}

bool deskimage_playbook_fail_token(deskimage_parser *parser, const char *prefix, core_str_t token) {
    return deskimage_playbook_fail_line_token(parser, parser->line, prefix, token);
}

bool deskimage_playbook_fail_line_token(deskimage_parser *parser, uint32_t line, const char *prefix,
                                        core_str_t token) {
    core_buf_t buf;
    deskimage_error_start_line(parser->error, &buf, parser->path, line);
    core_buf_put_str(&buf, core_str_from_cstr(prefix));
    deskimage_put_repr(&buf, token);
    return false;
}

bool deskimage_playbook_peek(deskimage_parser *parser, core_str_t *line) {
    if (parser->position >= parser->size) {
        return false;
    }
    uint32_t end = parser->position;
    while (end < parser->size && parser->data[end] != '\n') {
        end++;
    }
    if (line != NULL) {
        line->ptr = parser->data + parser->position;
        line->len = end - parser->position;
    }
    return true;
}

void deskimage_playbook_advance(deskimage_parser *parser) {
    if (parser->position >= parser->size) {
        return;
    }
    while (parser->position < parser->size && parser->data[parser->position] != '\n') {
        parser->position++;
    }
    if (parser->position < parser->size) {
        parser->position++;
        parser->line++;
    }
}

bool deskimage_playbook_keyword(core_str_t line, const char *word) {
    uint32_t end = 0;
    while (end < line.len && line.ptr[end] != ' ') {
        end++;
    }
    core_str_t first = {line.ptr, end};
    return core_str_eq(first, core_str_from_cstr(word));
}

bool deskimage_playbook_has(deskimage_parser *parser, const char *keyword, core_str_t *line) {
    if (!deskimage_playbook_peek(parser, line)) {
        return false;
    }
    return deskimage_playbook_keyword(*line, keyword);
}

static bool deskimage_playbook_add_token(deskimage_parser *parser, core_str_t line, uint32_t start,
                                         uint32_t end) {
    if (parser->token_count >= DESKIMAGE_TOKEN_CAP) {
        parser->token_overflow = true;
        return false;
    }
    parser->tokens[parser->token_count] = (core_str_t){line.ptr + start, end - start};
    parser->token_count++;
    return true;
}

void deskimage_playbook_split(deskimage_parser *parser, core_str_t line, char separator) {
    parser->token_count = 0;
    parser->token_overflow = false;
    if (line.len == 0u) {
        (void)deskimage_playbook_add_token(parser, line, 0u, 0u);
        return;
    }
    uint32_t start = 0;
    for (uint32_t position = 0; position <= line.len; position++) {
        bool end = position == line.len || line.ptr[position] == separator;
        if (!end) {
            continue;
        }
        if (!deskimage_playbook_add_token(parser, line, start, position)) {
            return;
        }
        start = position + 1u;
    }
}

void deskimage_playbook_split_control(deskimage_parser *parser, core_str_t line) {
    uint32_t start = 0;
    uint32_t count = 0;
    parser->token_overflow = false;
    while (count < 5u) {
        uint32_t position = start;
        while (position < line.len && line.ptr[position] != ' ') {
            position++;
        }
        if (position >= line.len) {
            break;
        }
        parser->tokens[count] = (core_str_t){line.ptr + start, position - start};
        count++;
        start = position + 1u;
    }
    parser->tokens[count] = (core_str_t){line.ptr + start, line.len - start};
    count++;
    parser->token_count = count;
}

static bool deskimage_playbook_line_chars(deskimage_parser *parser, uint32_t line_number,
                                          core_str_t line) {
    for (uint32_t index = 0; index < line.len; index++) {
        unsigned char byte = (unsigned char)line.ptr[index];
        if (byte >= 0x80u) {
            return deskimage_error_text_line(parser->error, parser->path, line_number, "line must be ASCII");
        }
        if (byte < 0x20u || byte == 0x7fu) {
            return deskimage_error_text_line(parser->error, parser->path, line_number,
                                             "line contains disallowed control character");
        }
    }
    return true;
}

static uint32_t deskimage_playbook_line_end(const deskimage_parser *parser, uint32_t position) {
    uint32_t end = position;
    while (end < parser->size && parser->data[end] != '\n') {
        end++;
    }
    return end;
}

static bool deskimage_validate_one_line(deskimage_parser *parser, uint32_t position, uint32_t end,
                                        uint32_t line_number) {
    uint32_t length = end - position;
    if (length == 0u || length > DESKIMAGE_MAX_LINE_BYTES) {
        return deskimage_error_text_line(parser->error, parser->path, line_number,
                                         "line length must be 1..160 bytes");
    }
    core_str_t line = {parser->data + position, length};
    return deskimage_playbook_line_chars(parser, line_number, line);
}

static bool deskimage_playbook_file_bounds(const deskimage_parser *parser) {
    if (parser->size < DESKIMAGE_MIN_PLAYBOOK_BYTES || parser->size > DESKIMAGE_MAX_PLAYBOOK_BYTES) {
        return deskimage_error_file_text(parser->error, parser->path, "file size must be 1..32768 bytes");
    }
    if (parser->data[parser->size - 1u] != '\n') {
        return deskimage_error_file_text(parser->error, parser->path, "playbook must end with LF");
    }
    return true;
}

bool deskimage_playbook_validate_lines(deskimage_parser *parser) {
    if (!deskimage_playbook_file_bounds(parser)) {
        return false;
    }
    uint32_t position = 0;
    uint32_t line_number = 1;
    while (position < parser->size) {
        uint32_t end = deskimage_playbook_line_end(parser, position);
        if (!deskimage_validate_one_line(parser, position, end, line_number)) {
            return false;
        }
        position = end + 1u;
        line_number++;
    }
    return true;
}
