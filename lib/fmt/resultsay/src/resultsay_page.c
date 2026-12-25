#include "lib/fmt/resultsay/src/resultsay_internal.h"

enum {
    FIRST_PRINTED = 0x20,
    DELETE = 0x7f,
    CUT_BYTES = 3,
    NUMBER_BYTES = 21
};

static void put_byte(resultsay_page *page, char byte) {
    size_t length = core_buf_len(page->into);
    if (length - page->line == RESULTSAY_LINE_BYTES) {
        page->cut = true;
    } else if (length - page->begin >= page->limit) {
        page->over = true;
    } else {
        core_buf_put_char(page->into, byte);
    }
}

void resultsay_block_begin(resultsay_page *page, size_t limit) {
    size_t length = core_buf_len(page->into);
    page->block = length;
    page->line = length;
    page->limit = limit;
    page->cuts = 0;
    page->cut = false;
    page->over = false;
}

void resultsay_put(resultsay_page *page, core_str_t text) {
    bool strange = false;
    for (size_t place = 0; place < text.len; place++) {
        unsigned char byte = (unsigned char)text.ptr[place];
        bool beyond = byte > DELETE;
        if (beyond && !strange) {
            put_byte(page, '?');
        }
        strange = beyond;
        if (byte >= FIRST_PRINTED && byte < DELETE) {
            put_byte(page, text.ptr[place]);
        }
    }
}

void resultsay_put_word(resultsay_page *page, const char *word) {
    resultsay_put(page, core_str_from_cstr(word));
}

void resultsay_put_number(resultsay_page *page, uint64_t number) {
    char room[NUMBER_BYTES];
    core_buf_t into;
    if (core_buf_init(&into, room, sizeof room)) {
        core_buf_put_u64(&into, number);
        resultsay_put(page, core_buf_str(&into));
    }
}

void resultsay_line_end(resultsay_page *page) {
    if (page->cut && !page->over) {
        core_buf_truncate(page->into, core_buf_len(page->into) - CUT_BYTES);
        core_buf_put_str(page->into, core_str_from_cstr("..."));
        page->cuts++;
    }
    if (core_buf_len(page->into) - page->begin >= page->limit) {
        page->over = true;
    } else {
        core_buf_put_char(page->into, '\n');
    }
    page->line = core_buf_len(page->into);
    page->cut = false;
}

bool resultsay_block_end(resultsay_page *page) {
    if (page->over) {
        core_buf_truncate(page->into, page->block);
        return false;
    }
    page->left[RESULTSAY_LEFT_LINES] += page->cuts;
    return true;
}
