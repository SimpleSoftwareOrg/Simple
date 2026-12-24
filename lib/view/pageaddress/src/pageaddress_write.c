#include <stddef.h>

#include "lib/view/pageaddress/src/pageaddress_internal.h"

static bool put_segment(const pageaddress_step *step, const pageaddress *address, uint8_t *taken, core_buf_t *text) {
    core_buf_put_char(text, '/');
    if (step->fixed) {
        core_buf_put_str(text, step->word);
        return true;
    }
    if (*taken >= address->path_count || *taken >= PAGEADDRESS_VALUES_MAX) return false;
    core_buf_put_str(text, address->path[*taken]);
    (*taken)++;
    return true;
}

static bool address_put_path(const pageaddress *address, core_buf_t *text) {
    core_str_t pattern = core_str_from_cstr(address->row->pattern);
    uint8_t taken = 0;
    if (pattern.len == 1) {
        core_buf_put_char(text, '/');
        return address->path_count == 0;
    }
    while (pattern.len > 0) {
        pageaddress_step step;
        if (!pageaddress_pattern_step(&pattern, &step) || !put_segment(&step, address, &taken, text)) return false;
    }
    return taken == address->path_count;
}

static bool address_put_named(const pageaddress *address, core_buf_t *text) {
    if (address->named_count > PAGEADDRESS_NAMED_MAX) return false;
    for (uint8_t index = 0; index < address->named_count; index++) {
        core_str_t word = pageaddress_name_word(address->named[index].name);
        if (word.len == 0) return false;
        core_buf_put_char(text, index == 0 ? '?' : ',');
        core_buf_put_str(text, word);
        core_buf_put_char(text, '=');
        core_buf_put_str(text, address->named[index].value);
    }
    return true;
}

static bool same_values(const pageaddress *wanted, const pageaddress *read) {
    if (wanted->path_count != read->path_count || wanted->named_count != read->named_count) return false;
    for (uint8_t index = 0; index < wanted->path_count; index++) {
        if (!core_str_eq(wanted->path[index], read->path[index])) return false;
    }
    for (uint8_t index = 0; index < wanted->named_count; index++) {
        if (wanted->named[index].name != read->named[index].name) return false;
        if (!core_str_eq(wanted->named[index].value, read->named[index].value)) return false;
    }
    return wanted->row == read->row;
}

bool pageaddress_write(const pageaddress_row *rows, uint16_t count, const pageaddress *address, core_buf_t *text) {
    pageaddress read;
    size_t before = core_buf_len(text);
    if (address->row == NULL || core_buf_overflow(text)) return false;
    bool composed = address_put_path(address, text) && address_put_named(address, text) && !core_buf_overflow(text);
    core_str_t all = core_buf_str(text);
    core_str_t written = {all.ptr + before, all.len - before};
    bool same = composed && pageaddress_read(rows, count, written, &read) && same_values(address, &read);
    if (!same) core_buf_truncate(text, before);
    return same;
}
