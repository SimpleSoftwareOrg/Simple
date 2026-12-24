#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/agentrow/src/agentrow_inner.h"

enum { AGENTROW_SMALL_BIT = 0x20 };

static bool agentrow_same(const char *left, const char *right) {
    return core_str_eq(core_str_from_cstr(left), core_str_from_cstr(right));
}

const char *agentrow_marks_take(const agentrow *row) {
    for (uint32_t place = 0; place < row->mark_count; place++) {
        if (row->marks[place].take != NULL) {
            return row->marks[place].take;
        }
    }
    return NULL;
}

bool agentrow_marks_valid(const agentrow *row) {
    const char *take;
    if (row->session == NULL || row->marks == NULL || row->mark_count > AGENTROW_MARKS_MAX) {
        return false;
    }
    take = agentrow_marks_take(row);
    for (uint32_t place = 0; place < row->mark_count; place++) {
        if (row->marks[place].take != NULL && !agentrow_same(row->marks[place].take, take)) {
            return false;
        }
    }
    return true;
}

static uint32_t agentrow_small(char letter) {
    uint32_t byte = (uint8_t)letter;
    return byte >= 'A' && byte <= 'Z' ? byte | AGENTROW_SMALL_BIT : byte;
}

static bool agentrow_begins(const char *text, core_str_t wanted) {
    for (size_t place = 0; place < wanted.len; place++) {
        if (agentrow_small(text[place]) != agentrow_small(wanted.ptr[place])) {
            return false;
        }
    }
    return true;
}

static bool agentrow_holds(core_str_t text, core_str_t wanted) {
    for (size_t start = 0; start + wanted.len <= text.len; start++) {
        if (agentrow_begins(text.ptr + start, wanted)) {
            return true;
        }
    }
    return false;
}

static core_str_t agentrow_text_of(const jpull_tok_t *value) {
    switch (value->kind) {
    case JP_TRUE:
        return core_str_from_cstr("true");
    case JP_FALSE:
        return core_str_from_cstr("false");
    case JP_NULL:
        return core_str_from_cstr("null");
    default:
        return value->text;
    }
}

static bool agentrow_fits(const agentrow_when *when, const jpull_tok_t *value) {
    core_str_t text = agentrow_text_of(value);
    core_str_t wanted = core_str_from_cstr(when->text);
    if (value->overlong) {
        return false;
    }
    return when->how == AGENTROW_HOLDS ? agentrow_holds(text, wanted) : core_str_eq(text, wanted);
}

void agentrow_marks_value(agentrow_scan *scan, const jpull_tok_t *value) {
    core_str_t path = {scan->path, scan->path_len};
    for (uint32_t place = 0; place < scan->row->mark_count * AGENTROW_WHENS; place++) {
        const agentrow_when *when = &scan->row->marks[place / AGENTROW_WHENS].when[place % AGENTROW_WHENS];
        if (when->path == NULL || !core_str_eq(path, core_str_from_cstr(when->path))) {
            continue;
        }
        scan->met &= ~(UINT64_C(1) << place);
        scan->met |= (agentrow_fits(when, value) ? UINT64_C(1) : UINT64_C(0)) << place;
    }
}

static bool agentrow_mark_met(const agentrow_scan *scan, uint32_t mark) {
    for (uint32_t place = 0; place < AGENTROW_WHENS; place++) {
        bool met = ((scan->met >> (mark * AGENTROW_WHENS + place)) & 1u) != 0u;
        if (scan->row->marks[mark].when[place].path != NULL && !met) {
            return false;
        }
    }
    return true;
}

void agentrow_marks_read(const agentrow_scan *scan, agentrow_line *line) {
    for (uint32_t mark = 0; mark < scan->row->mark_count; mark++) {
        if (agentrow_mark_met(scan, mark)) {
            line->sign = scan->row->marks[mark].sign;
            line->taken = (core_str_t){scan->taken, scan->row->marks[mark].take != NULL ? scan->taken_len : 0u};
            return;
        }
    }
}
