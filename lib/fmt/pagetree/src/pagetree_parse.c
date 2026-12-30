#include <string.h>

#include "lib/base/core/parse.h"
#include "lib/fmt/pagetree/src/pagetree_internal.h"

enum {
    HDR_PAGE = 1u << 0,
    HDR_ASK = 1u << 1,
    HDR_URL = 1u << 2,
    HDR_ITEMS = 1u << 3,
    HDR_AT = 1u << 4,
    HDR_ALL = HDR_PAGE | HDR_ASK | HDR_URL | HDR_ITEMS
};

static pagetree_code pagetree_fail(pagetree_reader *reader, pagetree_doc *doc, pagetree_code code) {
    if (doc != NULL) {
        memset(doc, 0, sizeof *doc);
        doc->status = code;
        doc->finished = true;
    }
    if (reader != NULL) {
        reader->started = false;
    }
    return code;
}

static bool pagetree_line_chars_valid(core_str_t line) {
    for (size_t index = 0u; index < line.len; index++) {
        if (line.ptr[index] == '\n' || line.ptr[index] == '\r') {
            return false;
        }
    }
    return true;
}

bool pagetree_key_equals(core_str_t key, const char *literal) {
    return core_str_eq(key, core_str_from_cstr(literal));
}

bool pagetree_mark_seen(pagetree_json_cursor *cursor, uint32_t *seen, uint32_t bit) {
    if ((*seen & bit) != 0u) {
        cursor->error = PAGETREE_E_DUP_MEMBER;
        return false;
    }
    *seen |= bit;
    return true;
}

bool pagetree_read_string_token(pagetree_json_cursor *cursor, core_str_t *out) {
    jpull_kind_t kind = pagetree_next_token(cursor);
    if (kind == JP_ERROR) {
        return false;
    }
    if (kind != JP_STRING) {
        cursor->error = PAGETREE_E_BAD_TYPE;
        return false;
    }
    *out = cursor->token.text;
    return true;
}

static bool pagetree_url_header_bytes_ok(core_str_t url) {
    if (url.len == 0u || url.len > (size_t)PAGETREE_LINE_MAX) {
        return false;
    }
    for (size_t index = 0u; index < url.len; index++) {
        unsigned char byte = (unsigned char)url.ptr[index];
        if (byte <= ' ' || byte == CORE_ASCII_DELETE) {
            return false;
        }
    }
    return true;
}

static bool pagetree_parse_header_url(pagetree_json_cursor *cursor, pagetree_doc *doc) {
    core_str_t url = {NULL, 0u};
    if (!pagetree_read_string_token(cursor, &url)) {
        return false;
    }
    uint32_t url_len = 0u;
    if (!pagetree_url_header_bytes_ok(url) || !pagetree_size_to_u32(url.len, &url_len)) {
        cursor->error = PAGETREE_E_BAD_URL;
        return false;
    }
    memcpy(doc->url, url.ptr, url.len);
    doc->url_len = url_len;
    return true;
}

static bool pagetree_parse_header_page(pagetree_json_cursor *cursor, uint32_t *seen) {
    uint32_t version = 0u;
    if (!pagetree_mark_seen(cursor, seen, HDR_PAGE)) {
        return false;
    }
    if (!pagetree_read_u32(cursor, UINT32_MAX, PAGETREE_E_BAD_VERSION, &version)) {
        return false;
    }
    if (version != (uint32_t)PAGETREE_FORMAT_VERSION) {
        cursor->error = PAGETREE_E_BAD_VERSION;
        return false;
    }
    return true;
}

static bool pagetree_read_at_pair(pagetree_json_cursor *cursor, pagetree_doc *doc) {
    return pagetree_next_token(cursor) == JP_BEGIN_ARR &&
           pagetree_read_u32(cursor, (uint32_t)PAGETREE_SCREEN_WIDTH - 1u, PAGETREE_E_BAD_AT, &doc->at_x) &&
           pagetree_read_u32(cursor, (uint32_t)PAGETREE_SCREEN_HEIGHT - 1u, PAGETREE_E_BAD_AT, &doc->at_y) &&
           pagetree_next_token(cursor) == JP_END_ARR;
}

static bool pagetree_header_at(pagetree_json_cursor *cursor, pagetree_doc *doc, uint32_t *seen) {
    if (!pagetree_key_equals(cursor->token.text, "at")) {
        cursor->error = PAGETREE_E_UNKNOWN_MEMBER;
        return false;
    }
    if (!pagetree_mark_seen(cursor, seen, HDR_AT)) {
        return false;
    }
    if (!pagetree_read_at_pair(cursor, doc)) {
        cursor->error = PAGETREE_E_BAD_AT;
        return false;
    }
    doc->has_at = true;
    return true;
}

static bool pagetree_header_member(pagetree_json_cursor *cursor, pagetree_reader *reader, pagetree_doc *doc, uint32_t *seen) {
    core_str_t key = cursor->token.text;
    if (pagetree_key_equals(key, "page")) {
        return pagetree_parse_header_page(cursor, seen);
    }
    if (pagetree_key_equals(key, "ask")) {
        return pagetree_mark_seen(cursor, seen, HDR_ASK) &&
               pagetree_read_u32(cursor, UINT32_MAX, PAGETREE_E_JSON_NUMBER, &doc->ask);
    }
    if (pagetree_key_equals(key, "url")) {
        return pagetree_mark_seen(cursor, seen, HDR_URL) && pagetree_parse_header_url(cursor, doc);
    }
    if (pagetree_key_equals(key, "items")) {
        return pagetree_mark_seen(cursor, seen, HDR_ITEMS) &&
               pagetree_read_u32(cursor, (uint32_t)PAGETREE_ITEMS_MAX, PAGETREE_E_ITEM_LIMIT, &reader->expected_items);
    }
    return pagetree_header_at(cursor, doc, seen);
}

static bool pagetree_parse_header(pagetree_json_cursor *cursor, pagetree_reader *reader, pagetree_doc *doc) {
    uint32_t seen = 0u;
    for (;;) {
        jpull_kind_t kind = pagetree_next_token(cursor);
        if (kind == JP_END_OBJ) {
            if ((seen & HDR_ALL) != HDR_ALL) {
                cursor->error = PAGETREE_E_MISSING_MEMBER;
                return false;
            }
            reader->header_seen = true;
            return pagetree_next_token(cursor) == JP_END;
        }
        if (kind != JP_KEY || !pagetree_header_member(cursor, reader, doc, &seen)) {
            return false;
        }
    }
}

static bool pagetree_expect_single_close(pagetree_json_cursor *cursor, const char *only_key) {
    jpull_kind_t kind = pagetree_next_token(cursor);
    if (kind == JP_KEY) {
        cursor->error = pagetree_key_equals(cursor->token.text, only_key)
            ? PAGETREE_E_DUP_MEMBER
            : PAGETREE_E_UNKNOWN_MEMBER;
        return false;
    }
    if (kind != JP_END_OBJ) {
        return false;
    }
    return pagetree_next_token(cursor) == JP_END;
}

static bool pagetree_parse_end_obj(pagetree_json_cursor *cursor, pagetree_reader *reader, pagetree_doc *doc) {
    uint32_t declared = 0u;
    if (!pagetree_read_u32(cursor, (uint32_t)PAGETREE_ITEMS_MAX, PAGETREE_E_BAD_COUNT, &declared)) {
        return false;
    }
    if (!pagetree_expect_single_close(cursor, "end")) {
        return false;
    }
    if (declared != reader->expected_items || declared != doc->item_count) {
        cursor->error = PAGETREE_E_BAD_COUNT;
        return false;
    }
    reader->end_seen = true;
    return true;
}

static bool pagetree_parse_cut_obj(pagetree_json_cursor *cursor, const pagetree_doc *doc) {
    bool is_cut = false;
    if (!pagetree_read_bool(cursor, &is_cut)) {
        return false;
    }
    if (!is_cut) {
        cursor->error = PAGETREE_E_BAD_CUT;
        return false;
    }
    if (!pagetree_expect_single_close(cursor, "cut")) {
        return false;
    }
    cursor->error = doc->has_at ? PAGETREE_E_BAD_AT : PAGETREE_E_CUT;
    return false;
}

static bool pagetree_dispatch_body_key(pagetree_json_cursor *cursor, pagetree_reader *reader, pagetree_doc *doc) {
    if (pagetree_key_equals(cursor->token.text, "page")) {
        cursor->error = PAGETREE_E_SECOND_PAGE;
        return false;
    }
    if (pagetree_key_equals(cursor->token.text, "end")) {
        return pagetree_parse_end_obj(cursor, reader, doc);
    }
    if (pagetree_key_equals(cursor->token.text, "cut")) {
        return pagetree_parse_cut_obj(cursor, doc);
    }
    return pagetree_parse_item_rest(cursor, reader, doc);
}

static bool pagetree_parse_body_line(pagetree_json_cursor *cursor, pagetree_reader *reader, pagetree_doc *doc) {
    jpull_kind_t kind = pagetree_next_token(cursor);
    if (kind == JP_END_OBJ) {
        cursor->error = PAGETREE_E_MISSING_MEMBER;
        return false;
    }
    if (kind != JP_KEY) {
        return false;
    }
    return pagetree_dispatch_body_key(cursor, reader, doc);
}

static bool pagetree_start_line_pull(pagetree_reader *reader, core_str_t line, pagetree_json_cursor *cursor) {
    jpull_limits_t limits = jpull_limits_default();
    limits.max_depth = PAGETREE_JSON_DEPTH;
    limits.skip_overlong = false;
    if (!jpull_init(&reader->pull, reader->scratch, sizeof reader->scratch, &limits)) {
        cursor->error = PAGETREE_E_JSON_SYNTAX;
        return false;
    }
    if (!jpull_feed(&reader->pull, line, true)) {
        cursor->error = PAGETREE_E_JSON_SYNTAX;
        return false;
    }
    cursor->pull = &reader->pull;
    cursor->error = PAGETREE_E_JSON_SYNTAX;
    return true;
}

pagetree_code pagetree_begin(pagetree_reader *reader, pagetree_doc *doc) {
    if (reader == NULL || doc == NULL) {
        return pagetree_fail(reader, doc, PAGETREE_E_ARG);
    }
    memset(reader, 0, sizeof *reader);
    memset(doc, 0, sizeof *doc);
    doc->status = PAGETREE_OK;
    pagetree_init_phrases(&reader->phrases);
    reader->started = true;
    return PAGETREE_OK;
}

static pagetree_code pagetree_check_line_bytes(pagetree_reader *reader, pagetree_doc *doc, core_str_t line) {
    if (line.ptr == NULL && line.len > 0u) {
        return pagetree_fail(reader, doc, PAGETREE_E_ARG);
    }
    if (line.len == 0u) {
        return pagetree_fail(reader, doc, PAGETREE_E_EMPTY);
    }
    if (line.len > (size_t)PAGETREE_LINE_MAX) {
        return pagetree_fail(reader, doc, PAGETREE_E_LINE_LIMIT);
    }
    if (line.len > (size_t)PAGETREE_TOTAL_MAX - reader->total_bytes) {
        return pagetree_fail(reader, doc, PAGETREE_E_TOTAL_LIMIT);
    }
    if (!pagetree_line_chars_valid(line)) {
        return pagetree_fail(reader, doc, PAGETREE_E_BAD_LINE_CHAR);
    }
    return PAGETREE_OK;
}

static pagetree_code pagetree_check_line_precond(pagetree_reader *reader, pagetree_doc *doc, core_str_t line) {
    if (doc->status != PAGETREE_OK) {
        return doc->status;
    }
    if (doc->finished || !reader->started) {
        return pagetree_fail(reader, doc, PAGETREE_E_ARG);
    }
    if (reader->end_seen) {
        return pagetree_fail(reader, doc, PAGETREE_E_AFTER_END);
    }
    return pagetree_check_line_bytes(reader, doc, line);
}

static pagetree_code pagetree_feed_json_line(pagetree_reader *reader, pagetree_doc *doc, core_str_t line) {
    pagetree_json_cursor cursor;
    memset(&cursor, 0, sizeof cursor);
    if (!pagetree_start_line_pull(reader, line, &cursor)) {
        return pagetree_fail(reader, doc, cursor.error);
    }
    jpull_kind_t first = pagetree_next_token(&cursor);
    if (first == JP_ERROR) {
        return pagetree_fail(reader, doc, cursor.error);
    }
    if (first != JP_BEGIN_OBJ) {
        return pagetree_fail(reader, doc, PAGETREE_E_NOT_OBJECT);
    }
    bool parsed = reader->header_seen
        ? pagetree_parse_body_line(&cursor, reader, doc)
        : pagetree_parse_header(&cursor, reader, doc);
    return parsed ? PAGETREE_OK : pagetree_fail(reader, doc, cursor.error);
}

pagetree_code pagetree_feed_line(pagetree_reader *reader, pagetree_doc *doc, core_str_t line) {
    if (reader == NULL || doc == NULL) {
        return pagetree_fail(reader, doc, PAGETREE_E_ARG);
    }
    pagetree_code pre = pagetree_check_line_precond(reader, doc, line);
    if (pre != PAGETREE_OK) {
        return pre;
    }
    reader->total_bytes += line.len;
    return pagetree_feed_json_line(reader, doc, line);
}

static pagetree_code pagetree_finish_checks(const pagetree_reader *reader, const pagetree_doc *doc) {
    if (!reader->started) {
        return PAGETREE_E_ARG;
    }
    if (!reader->header_seen) {
        return PAGETREE_E_MISSING_HEADER;
    }
    if (!reader->end_seen) {
        return PAGETREE_E_MISSING_END;
    }
    if (doc->item_count != reader->expected_items) {
        return PAGETREE_E_BAD_COUNT;
    }
    return PAGETREE_OK;
}

pagetree_code pagetree_finish(pagetree_reader *reader, pagetree_doc *doc) {
    if (reader == NULL || doc == NULL) {
        return pagetree_fail(reader, doc, PAGETREE_E_ARG);
    }
    if (doc->status != PAGETREE_OK) {
        return doc->status;
    }
    pagetree_code check = pagetree_finish_checks(reader, doc);
    if (check != PAGETREE_OK) {
        return pagetree_fail(reader, doc, check);
    }
    doc->finished = true;
    reader->started = false;
    return PAGETREE_OK;
}

static pagetree_code pagetree_parse_lines(pagetree_reader *reader, pagetree_doc *doc, core_str_t input) {
    size_t offset = 0u;
    while (offset < input.len) {
        const char *newline = memchr(input.ptr + offset, '\n', input.len - offset);
        if (newline == NULL) {
            return pagetree_fail(reader, doc, PAGETREE_E_UNTERMINATED_LINE);
        }
        size_t line_len = (size_t)(newline - (input.ptr + offset));
        pagetree_code line_code = pagetree_feed_line(reader, doc, (core_str_t){input.ptr + offset, line_len});
        if (line_code != PAGETREE_OK) {
            return line_code;
        }
        offset += line_len + 1u;
    }
    return pagetree_finish(reader, doc);
}

pagetree_code pagetree_parse(pagetree_reader *reader, pagetree_doc *doc, core_str_t input) {
    pagetree_code begun = pagetree_begin(reader, doc);
    if (begun != PAGETREE_OK) {
        return begun;
    }
    if (input.ptr == NULL && input.len > 0u) {
        return pagetree_fail(reader, doc, PAGETREE_E_ARG);
    }
    if (input.len == 0u) {
        return pagetree_fail(reader, doc, PAGETREE_E_EMPTY);
    }
    if (input.len > (size_t)PAGETREE_TOTAL_MAX) {
        return pagetree_fail(reader, doc, PAGETREE_E_TOTAL_LIMIT);
    }
    return pagetree_parse_lines(reader, doc, input);
}
