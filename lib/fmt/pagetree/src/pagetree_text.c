#include "lib/base/core/bytes.h"
#include "lib/fmt/pagetree/src/pagetree_internal.h"

enum { PAIR_BYTES = 2, LINE_END = '\r' << CORE_BITS_OF_BYTE | '\n', NO_BREAK_SPACE = 0xC2A0 };

typedef struct pagetree_text_cursor {
    core_str_t view;
    size_t offset;
    size_t end;
} pagetree_text_cursor;

static bool pagetree_pair_at(const pagetree_text_cursor *cursor, size_t offset, uint32_t pair) {
    if (offset + PAIR_BYTES > cursor->end) {
        return false;
    }
    uint32_t first = (uint32_t)(unsigned char)cursor->view.ptr[offset];
    uint32_t second = (uint32_t)(unsigned char)cursor->view.ptr[offset + 1u];
    return ((first << CORE_BITS_OF_BYTE) | second) == pair;
}

static bool pagetree_nbsp_at(const pagetree_text_cursor *cursor, size_t offset) {
    return pagetree_pair_at(cursor, offset, NO_BREAK_SPACE);
}

static bool pagetree_text_next(pagetree_text_cursor *cursor, unsigned char *byte_out) {
    if (cursor->offset >= cursor->end) {
        return false;
    }
    bool line_end = pagetree_pair_at(cursor, cursor->offset, LINE_END);
    if (line_end || pagetree_nbsp_at(cursor, cursor->offset)) {
        cursor->offset += PAIR_BYTES;
        *byte_out = line_end ? (unsigned char)'\n' : (unsigned char)' ';
        return true;
    }
    *byte_out = (unsigned char)cursor->view.ptr[cursor->offset];
    cursor->offset++;
    return true;
}

static bool pagetree_cursors_equal(pagetree_text_cursor left, pagetree_text_cursor right, size_t *position) {
    *position = 0u;
    for (;;) {
        unsigned char left_byte = 0u;
        unsigned char right_byte = 0u;
        bool has_left = pagetree_text_next(&left, &left_byte);
        bool has_right = pagetree_text_next(&right, &right_byte);
        if (!has_left && !has_right) {
            return true;
        }
        if (has_left != has_right || left_byte != right_byte) {
            return false;
        }
        *position += 1u;
    }
}

static size_t pagetree_space_at(const pagetree_text_cursor *cursor, size_t offset) {
    if (pagetree_nbsp_at(cursor, offset)) {
        return PAIR_BYTES;
    }
    return offset < cursor->end && cursor->view.ptr[offset] == ' ' ? 1u : 0u;
}

static size_t pagetree_last_space(const pagetree_text_cursor *cursor) {
    if (cursor->end - cursor->offset >= PAIR_BYTES && pagetree_nbsp_at(cursor, cursor->end - PAIR_BYTES)) {
        return PAIR_BYTES;
    }
    return cursor->end > cursor->offset && cursor->view.ptr[cursor->end - 1u] == ' ' ? 1u : 0u;
}

static pagetree_text_cursor pagetree_trim(core_str_t text) {
    pagetree_text_cursor cursor = {text, 0u, text.len};
    while (pagetree_space_at(&cursor, cursor.offset) > 0u) {
        cursor.offset += pagetree_space_at(&cursor, cursor.offset);
    }
    while (pagetree_last_space(&cursor) > 0u) {
        cursor.end -= pagetree_last_space(&cursor);
    }
    return cursor;
}

bool pagetree_name_equal(core_str_t left, core_str_t right) {
    size_t position = 0u;
    return pagetree_cursors_equal(pagetree_trim(left), pagetree_trim(right), &position);
}

static pagetree_text_cursor pagetree_drop_last_line_end(core_str_t view) {
    pagetree_text_cursor cursor = {view, 0u, view.len};
    if (view.len >= PAIR_BYTES && pagetree_pair_at(&cursor, view.len - PAIR_BYTES, LINE_END)) {
        cursor.end -= PAIR_BYTES;
    } else if (view.len >= 1u && view.ptr[view.len - 1u] == '\n') {
        cursor.end -= 1u;
    }
    return cursor;
}

static pagetree_text_result pagetree_compare_text(core_str_t actual, core_str_t approved) {
    size_t position = 0u;
    if (pagetree_cursors_equal(pagetree_drop_last_line_end(actual), pagetree_drop_last_line_end(approved), &position)) {
        return (pagetree_text_result){PAGETREE_TEXT_EQUAL, 0u};
    }
    return (pagetree_text_result){PAGETREE_TEXT_DIFF, position};
}

pagetree_text_result pagetree_text_equal(const pagetree_doc *doc, uint32_t index, core_str_t approved) {
    pagetree_text_result result = {PAGETREE_TEXT_UNUSABLE, 0u};
    if (!pagetree_doc_usable(doc) || index >= doc->item_count) {
        return result;
    }
    if (approved.ptr == NULL && approved.len > 0u) {
        return result;
    }
    const pagetree_item *item = &doc->items[index];
    if (!item->has_text) {
        result.status = PAGETREE_TEXT_NO_FIELD;
        return result;
    }
    if ((size_t)item->text_offset > (size_t)PAGETREE_TEXT_MAX ||
        (size_t)item->text_len > (size_t)PAGETREE_TEXT_MAX - (size_t)item->text_offset) {
        return result;
    }
    core_str_t actual = {doc->text_pool + item->text_offset, item->text_len};
    return pagetree_compare_text(actual, approved);
}
