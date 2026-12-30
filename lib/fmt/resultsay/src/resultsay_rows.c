#include "lib/fmt/resultsay/src/resultsay_internal.h"

static void put_file(resultsay_page *page, const testrows_row *row) {
    resultsay_put(page, row->file);
    if (row->line != 0u) {
        resultsay_put_word(page, ":");
        resultsay_put_number(page, row->line);
        if (row->column != 0u) {
            resultsay_put_word(page, ":");
            resultsay_put_number(page, row->column);
        }
    }
}

static void put_name(resultsay_page *page, const testrows_row *row) {
    resultsay_put(page, row->target);
    if (row->target.len != 0u && row->name.len != 0u) {
        resultsay_put_word(page, " ");
    }
    resultsay_put(page, row->name);
}

void resultsay_put_place(resultsay_page *page, const testrows_row *row) {
    if (row->file.len != 0u) {
        put_file(page, row);
    } else if (row->target.len != 0u || row->name.len != 0u) {
        put_name(page, row);
    } else {
        resultsay_put_word(page, "a place without a name");
    }
}

static void put_quote(resultsay_page *page, core_str_t text) {
    core_str_t trimmed = core_str_trim(text);
    core_str_t first = trimmed;
    if (trimmed.len == 0u) {
        return;
    }
    core_str_halve(trimmed, core_str_from_cstr("\n"), &first, NULL);
    resultsay_put_word(page, "> ");
    resultsay_put(page, first);
    resultsay_line_end(page);
}

static bool is_first_of_file(const testrows_row *rows, uint32_t place) {
    for (uint32_t other = 0; other < place && rows[place].file.len != 0u; other++) {
        if (core_str_eq(rows[other].file, rows[place].file)) {
            return false;
        }
    }
    return true;
}

static bool is_like(const testrows_row *rows, uint32_t other, uint32_t place) {
    return rows[other].text.len != 0u && core_str_eq(rows[other].text, rows[place].text) && is_first_of_file(rows, other);
}

static uint32_t likes(const testrows_row *rows, uint32_t from, uint32_t end, uint32_t place) {
    uint32_t count = 0;
    for (uint32_t other = from; other < end; other++) {
        count += is_like(rows, other, place) ? 1u : 0u;
    }
    return count;
}

static void put_more(resultsay_page *page, uint32_t more) {
    resultsay_put_word(page, " and in ");
    resultsay_put_number(page, more);
    resultsay_put_word(page, " more");
}

static void put_error_block(resultsay_page *page, const testrows_row *row, uint32_t more) {
    resultsay_block_begin(page, RESULTSAY_ERRORS_END);
    resultsay_put_word(page, "error at ");
    resultsay_put_place(page, row);
    if (more != 0u) {
        put_more(page, more);
    }
    resultsay_line_end(page);
    put_quote(page, row->text);
    resultsay_block_end(page);
    if (page->over) {
        page->left[RESULTSAY_LEFT_ERRORS] += (uint64_t)more + 1u;
    }
}

static void put_error(resultsay_page *page, const testrows_row *rows, uint32_t place, uint32_t count) {
    uint32_t more = likes(rows, place + 1u, count, place);
    if (!is_first_of_file(rows, place)) {
        page->left[RESULTSAY_LEFT_ERRORS]++;
        return;
    }
    if (likes(rows, 0, place, place) != 0u) {
        return;
    }
    put_error_block(page, &rows[place], more);
}

void resultsay_put_errors(resultsay_page *page, resultsay_list list) {
    uint32_t shown = list.count > RESULTSAY_ERRORS ? RESULTSAY_ERRORS : list.count;
    page->left[RESULTSAY_LEFT_ERRORS] += (uint64_t)(list.count - shown);
    for (uint32_t place = 0; place < shown; place++) {
        put_error(page, list.rows, place, shown);
    }
}

static void put_test_head(resultsay_page *page, const testrows_row *row, size_t kind) {
    core_str_t status = testrows_status_word(row->status);
    if (kind == RESULTSAY_LEFT_GREEN) {
        resultsay_put_word(page, "green again");
    } else if (status.len != 0u) {
        resultsay_put(page, status);
    } else {
        resultsay_put_word(page, "unknown");
    }
    resultsay_put_word(page, " ");
    put_name(page, row);
}

static void put_test(resultsay_page *page, const testrows_row *row, size_t kind, size_t limit) {
    resultsay_block_begin(page, limit);
    put_test_head(page, row, kind);
    if (kind == RESULTSAY_LEFT_RED && row->file.len != 0u) {
        resultsay_put_word(page, " at ");
        put_file(page, row);
    }
    resultsay_line_end(page);
    if (kind == RESULTSAY_LEFT_RED) {
        put_quote(page, row->text);
    }
    resultsay_block_end(page);
    if (page->over) {
        page->left[kind]++;
    }
}

void resultsay_put_tests(resultsay_page *page, resultsay_list list, size_t kind, size_t limit) {
    for (uint32_t place = 0; place < list.count; place++) {
        put_test(page, &list.rows[place], kind, limit);
    }
}
