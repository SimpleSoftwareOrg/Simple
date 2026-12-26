#include <string.h>

#include "lib/ds/shtext/src/shtext_internal.h"

static bool parse_bound(core_str_t text, uint64_t fallback, uint64_t *value) {
    *value = fallback;
    if (text.len == 0) return true;
    return shtext_parse_number(text, value) && *value != 0;
}

static bool parse_span(core_str_t part, shtext_span *span) {
    core_str_t left = {0};
    core_str_t right = {0};
    if (part.len == 0 || shtext_is(part, "-")) return false;
    if (!core_str_split_once(part, (core_str_t){"-", 1}, &left, &right)) {
        if (!shtext_parse_number(part, &span->low) || span->low == 0) return false;
        span->high = span->low;
        return true;
    }
    return parse_bound(left, 1, &span->low) && parse_bound(right, UINT64_MAX, &span->high) && span->high >= span->low;
}

static bool parse_list(shtext_cutting *cutting, core_str_t text) {
    bool more = true;
    while (more) {
        core_str_t part = {0};
        if (cutting->span_count == SHTEXT_SPANS) return false;
        more = core_str_split_once(text, (core_str_t){",", 1}, &part, &text);
        if (!parse_span(part, &cutting->spans[cutting->span_count])) return false;
        cutting->span_count++;
    }
    return true;
}

bool shtext_cut_take(shtext_run *run, char letter, core_str_t value) {
    if (letter == 'd') {
        if (run->has_sign || value.len != 1u || value.ptr[0] == '\n') return false;
        run->sign = value.ptr[0];
        run->has_sign = true;
        return true;
    }
    if (run->cutting.mode != '\0') return false;
    run->cutting.mode = letter;
    return parse_list(&run->cutting, value);
}

bool shtext_cut_ready(shtext_run *run) {
    if (run->cutting.mode == '\0') return false;
    if (run->has_sign && run->cutting.mode != 'f') return false;
    if (!run->has_sign) run->sign = '\t';
    return shtext_is_plain_files(run);
}

static bool in_spans(const shtext_cutting *cutting, uint64_t place) {
    for (size_t index = 0; index < cutting->span_count; index++) {
        if (place >= cutting->spans[index].low && place <= cutting->spans[index].high) return true;
    }
    return false;
}

static size_t cut_bytes(const shtext_cutting *cutting, core_str_t line, char *space) {
    size_t length = 0;
    for (size_t index = 0; index < line.len; index++) {
        if (in_spans(cutting, index + 1u)) {
            space[length] = line.ptr[index];
            length++;
        }
    }
    return length;
}

typedef struct field_out {
    char *space;
    size_t length;
    bool shown;
} field_out;

static void append_field(char sign, core_str_t part, field_out *out) {
    if (out->shown) {
        out->space[out->length] = sign;
        out->length++;
    }
    if (part.len != 0) memcpy(out->space + out->length, part.ptr, part.len);
    out->length += part.len;
    out->shown = true;
}

static size_t cut_fields(const shtext_run *run, core_str_t line, char *space) {
    field_out out = {.space = space};
    uint64_t field = 1;
    core_str_t rest = line;
    bool more = true;
    while (more) {
        core_str_t part = {0};
        more = core_str_split_once(rest, (core_str_t){&run->sign, 1}, &part, &rest);
        if (in_spans(&run->cutting, field)) append_field(run->sign, part, &out);
        field++;
    }
    return out.length;
}

static bool has_high_byte(core_str_t line) {
    for (size_t index = 0; index < line.len; index++) {
        if (shtext_byte(line, index) >= SHTEXT_ASCII) return true;
    }
    return false;
}

void shtext_cut_step(shtext_run *run) {
    core_str_t line = {0};
    char *space = run->call.memory->spaces[0];
    if (!shtext_line(run, &line)) {
        run->finished = true;
        return;
    }
    if (line.len > SHTEXT_SPACE || (run->cutting.mode == 'c' && has_high_byte(line))) {
        run->not_ours = true;
        return;
    }
    if (run->cutting.mode == 'f' && memchr(line.ptr, run->sign, line.len) == NULL) {
        shtext_put(run, line);
        shtext_put_word(run, "\n");
        return;
    }
    size_t length = run->cutting.mode == 'f' ? cut_fields(run, line, space) : cut_bytes(&run->cutting, line, space);
    shtext_put(run, (core_str_t){space, length});
    shtext_put_word(run, "\n");
}
