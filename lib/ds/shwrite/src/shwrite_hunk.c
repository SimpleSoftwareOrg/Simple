#include <string.h>

#include "lib/base/core/units.h"
#include "lib/ds/shwrite/src/shwrite_internal.h"

enum { SECOND_HIT = 2 };

typedef struct hunk_match {
    size_t count;
    int64_t first_line;
    size_t first_byte;
    size_t first_end;
    int64_t second_line;
} hunk_match;

static bool read_digits(core_str_t text, size_t *pos, size_t *value) {
    size_t digits = 0;
    size_t sum = 0;
    while (*pos < text.len) {
        uint8_t byte = (uint8_t)text.ptr[*pos];
        if (byte < (uint8_t)'0' || byte > (uint8_t)'9') break;
        if (digits == SHWRITE_DIGITS_MAX) return false;
        sum = sum * CORE_DECIMAL_BASE + (size_t)(byte - (uint8_t)'0');
        (*pos)++;
        digits++;
    }
    *value = sum;
    return digits > 0;
}

static bool read_span(core_str_t text, size_t *pos, size_t *first, size_t *count) {
    if (!read_digits(text, pos, first)) return false;
    if (*pos < text.len && text.ptr[*pos] == ',') {
        (*pos)++;
        return read_digits(text, pos, count);
    }
    *count = 1;
    return true;
}

static const char hunk_begin[] = "@@ -";
static const char hunk_end[] = " @@";

enum { HUNK_BEGIN = sizeof hunk_begin - 1, HUNK_PLUS = sizeof " +" - 1, HUNK_END = sizeof hunk_end - 1, EMPTY_ROW = sizeof "+\n" - 1 };

bool shwrite_hunk_head(core_str_t line, size_t line_num, shwrite_hunk *hunk, bool *matched) {
    size_t pos = HUNK_BEGIN;
    size_t old_start = 0;
    size_t new_start = 0;
    *matched = false;
    if (!core_str_starts_with(line, core_str_from_cstr(hunk_begin))) return false;
    if (!read_span(line, &pos, &old_start, &hunk->old_count)) return false;
    if (pos + HUNK_PLUS > line.len || line.ptr[pos] != ' ' || line.ptr[pos + 1u] != '+') return false;
    pos += HUNK_PLUS;
    if (!read_span(line, &pos, &new_start, &hunk->new_count)) return false;
    if (pos + HUNK_END > line.len || memcmp(line.ptr + pos, hunk_end, HUNK_END) != 0) return false;
    hunk->old_start = (int64_t)old_start;
    hunk->patch_line = line_num;
    *matched = true;
    return true;
}

static bool refuse_body(shwrite_work *work, size_t patch_line, const char *before, const char *after) {
    shwrite_say_begin(work);
    shwrite_say_put(work, before);
    shwrite_say_num(work, patch_line);
    shwrite_say_put(work, after);
    shwrite_say_end(work);
    work->said->exit_code = 1;
    work->answer = SHWRITE_REFUSED;
    return false;
}

static bool refuse_counts(shwrite_work *work, size_t patch_line) {
    return refuse_body(work, patch_line, "the counts of the hunk at line ", " of the patch are wrong");
}

static bool refuse_bare(shwrite_work *work, size_t patch_line) {
    return refuse_body(work, patch_line, "the hunk at line ",
                       " of the patch has an empty line in front of \"\\ No newline at end of file\"; leave the line with \\ out");
}

static bool step_counts(char sign, size_t *old_left, size_t *new_left) {
    if (sign == ' ') {
        if (*old_left == 0 || *new_left == 0) return false;
        (*old_left)--;
        (*new_left)--;
        return true;
    }
    if (sign == '-' && *old_left > 0) {
        (*old_left)--;
        return true;
    }
    if (sign == '+' && *new_left > 0) {
        (*new_left)--;
        return true;
    }
    return false;
}

static char row_sign(core_str_t raw) {
    if (raw.len == 1 && raw.ptr[0] == '\n') return ' ';
    return raw.ptr[0];
}

bool shwrite_hunk_body(shwrite_work *work, core_str_t input, size_t *offset, shwrite_hunk *hunk) {
    size_t old_left = hunk->old_count;
    size_t new_left = hunk->new_count;
    shwrite_line line = {0};
    hunk->body_start = *offset;
    while (old_left > 0 || new_left > 0) {
        if (!shwrite_line_next(input, offset, &line)) return refuse_counts(work, hunk->patch_line);
        if (!step_counts(row_sign(line.text), &old_left, &new_left)) return refuse_counts(work, hunk->patch_line);
        if (*offset < input.len && input.ptr[*offset] == '\\') {
            if (line.text.len <= EMPTY_ROW) return refuse_bare(work, hunk->patch_line);
            if (!shwrite_line_next(input, offset, &line)) return refuse_counts(work, hunk->patch_line);
        }
    }
    hunk->body_end = *offset;
    return true;
}

static bool body_next(core_str_t input, size_t *pos, const shwrite_hunk *hunk, core_str_t *out) {
    shwrite_line line = {0};
    if (*pos >= hunk->body_end || !shwrite_line_next(input, pos, &line)) return false;
    *out = line.text;
    if (*pos < hunk->body_end && input.ptr[*pos] == '\\') {
        if (out->len != 0 && out->ptr[out->len - 1u] == '\n') out->len--;
        return shwrite_line_next(input, pos, &line);
    }
    return true;
}

static core_str_t row_text(core_str_t raw) {
    return raw.len == 1 && raw.ptr[0] == '\n' ? raw : shwrite_behind(raw, 1);
}

static bool old_line_at(core_str_t content, size_t start, core_str_t need) {
    size_t end = start + need.len;
    if (need.len == 0 || end > content.len || memcmp(content.ptr + start, need.ptr, need.len) != 0) return false;
    return need.ptr[need.len - 1u] == '\n' || end == content.len;
}

static bool old_matches_at(core_str_t content, size_t start, core_str_t input, const shwrite_hunk *hunk) {
    size_t body = hunk->body_start;
    size_t cursor = start;
    core_str_t raw = {0};
    while (body_next(input, &body, hunk, &raw)) {
        if (row_sign(raw) == '+') continue;
        core_str_t need = row_text(raw);
        if (!old_line_at(content, cursor, need)) return false;
        cursor += need.len;
    }
    return true;
}

static size_t old_span_end(core_str_t input, const shwrite_hunk *hunk, size_t start) {
    size_t body = hunk->body_start;
    size_t cursor = start;
    core_str_t raw = {0};
    while (body_next(input, &body, hunk, &raw)) {
        if (row_sign(raw) != '+') cursor += row_text(raw).len;
    }
    return cursor;
}

static bool walk_to_line(core_str_t content, size_t *line_num, size_t *byte_pos, int64_t target) {
    while ((int64_t)*line_num < target) {
        if (*byte_pos >= content.len) return false;
        const char *found = memchr(content.ptr + *byte_pos, '\n', content.len - *byte_pos);
        if (found == NULL) {
            *byte_pos = content.len;
            (*line_num)++;
            return (int64_t)*line_num == target;
        }
        *byte_pos = (size_t)(found - content.ptr) + 1u;
        (*line_num)++;
    }
    return true;
}

static core_str_t collect_old(shwrite_work *work, core_str_t input, const shwrite_hunk *hunk) {
    size_t body = hunk->body_start;
    core_str_t raw = {0};
    CORE_BUF_START(&work->list->made, work->list->room);
    while (body_next(input, &body, hunk, &raw)) {
        if (row_sign(raw) != '+') core_buf_put_str(&work->list->made, row_text(raw));
    }
    return shwrite_made_from(work->list, 0);
}

static bool refuse_no_fit(shwrite_work *work, const shwrite_hunk_state *state, core_str_t input, const shwrite_hunk *hunk) {
    core_str_t old_text = collect_old(work, input, hunk);
    int64_t want = hunk->old_start + state->shift + (hunk->old_count == 0 ? 1 : 0);
    shwrite_say_begin(work);
    shwrite_say_str(work, state->path);
    shwrite_say_put(work, ": hunk ");
    shwrite_say_num(work, state->hunks + 1u);
    shwrite_say_put(work, " (line ");
    shwrite_say_num(work, hunk->patch_line);
    shwrite_say_put(work, " of the patch) does not fit near line ");
    shwrite_say_num(work, want > 0 ? (uint64_t)want : 0);
    shwrite_say_put(work, "; ");
    shwrite_near(work, state->content, old_text);
    shwrite_say_end(work);
    work->said->exit_code = 1;
    work->answer = SHWRITE_REFUSED;
    return false;
}

static bool refuse_two_fits(shwrite_work *work, const shwrite_hunk_state *state, const shwrite_hunk *hunk, const hunk_match *match) {
    shwrite_say_begin(work);
    shwrite_say_str(work, state->path);
    shwrite_say_put(work, ": hunk ");
    shwrite_say_num(work, state->hunks + 1u);
    shwrite_say_put(work, " (line ");
    shwrite_say_num(work, hunk->patch_line);
    shwrite_say_put(work, " of the patch) fits at lines ");
    shwrite_say_num(work, (uint64_t)(match->first_line + 1));
    shwrite_say_put(work, " and ");
    shwrite_say_num(work, (uint64_t)(match->second_line + 1));
    shwrite_say_put(work, "; give more lines around it");
    shwrite_say_end(work);
    work->said->exit_code = 1;
    work->answer = SHWRITE_REFUSED;
    return false;
}

static bool record_hit(hunk_match *match, int64_t line_num, size_t byte_pos, int64_t want) {
    match->count++;
    if (match->count == 1 || line_num == want) {
        match->first_line = line_num;
        match->first_byte = byte_pos;
    }
    if (line_num == want) {
        match->count = 1;
        return true;
    }
    if (match->count == SECOND_HIT) match->second_line = line_num;
    return false;
}

static void search_hunk(const shwrite_hunk_state *state, core_str_t input, const shwrite_hunk *hunk, hunk_match *match) {
    int64_t want = hunk->old_start + state->shift - 1;
    int64_t low = want - SHWRITE_SHIFT;
    int64_t high = want + SHWRITE_SHIFT;
    if (low < (int64_t)state->done_line) low = (int64_t)state->done_line;
    size_t line_num = state->done_line;
    size_t byte_pos = state->done_byte;
    if (!walk_to_line(state->content, &line_num, &byte_pos, low)) return;
    while ((int64_t)line_num <= high && byte_pos < state->content.len) {
        if (old_matches_at(state->content, byte_pos, input, hunk) && record_hit(match, (int64_t)line_num, byte_pos, want)) {
            return;
        }
        if (!walk_to_line(state->content, &line_num, &byte_pos, (int64_t)line_num + 1)) break;
    }
}

static bool emit_hunk_body(shwrite_work *work, shwrite_hunk_state *state, core_str_t input, const shwrite_hunk *hunk) {
    size_t body = hunk->body_start;
    core_str_t raw = {0};
    while (body_next(input, &body, hunk, &raw)) {
        if (row_sign(raw) == '-') continue;
        if (state->ended_bare) return shwrite_refuse_path(work, state->path, ": a line without its end stands in the middle");
        core_str_t line = row_text(raw);
        core_buf_put_str(&work->list->made, line);
        state->ended_bare = line.len == 0 || line.ptr[line.len - 1u] != '\n';
    }
    return true;
}

static void locate_empty(shwrite_hunk_state *state, const shwrite_hunk *hunk, hunk_match *match) {
    int64_t want = hunk->old_start + state->shift;
    size_t line_num = state->done_line;
    size_t byte_pos = state->done_byte;
    if (want < (int64_t)state->done_line || !walk_to_line(state->content, &line_num, &byte_pos, want)) return;
    match->count = 1;
    match->first_line = want;
    match->first_byte = byte_pos;
}

static bool emit_before_slice(shwrite_work *work, shwrite_hunk_state *state, size_t match_byte) {
    core_str_t before = {NULL, match_byte - state->done_byte};
    if (before.len != 0) before.ptr = state->content.ptr + state->done_byte;
    if (before.len != 0 && state->ended_bare) {
        return shwrite_refuse_path(work, state->path, ": a line without its end stands in the middle");
    }
    core_buf_put_str(&work->list->made, before);
    if (before.len != 0 && before.ptr[before.len - 1u] != '\n') state->ended_bare = true;
    return true;
}

bool shwrite_hunk_apply(shwrite_work *work, core_str_t input, shwrite_hunk_state *state, const shwrite_hunk *hunk) {
    hunk_match match = {0};
    int64_t want = hunk->old_start + state->shift + (hunk->old_count == 0 ? 1 : 0) - 1;
    if (hunk->old_count == 0) {
        locate_empty(state, hunk, &match);
    } else {
        search_hunk(state, input, hunk, &match);
    }
    if (match.count == 0) return refuse_no_fit(work, state, input, hunk);
    if (match.count > 1) return refuse_two_fits(work, state, hunk, &match);
    if (match.first_line != want) state->moved++;
    state->shift += match.first_line - want;
    if (!emit_before_slice(work, state, match.first_byte) || !emit_hunk_body(work, state, input, hunk)) return false;
    state->done_line = (size_t)match.first_line + hunk->old_count;
    state->done_byte = old_span_end(input, hunk, match.first_byte);
    state->hunks++;
    return !core_buf_overflow(&work->list->made) ? true : shwrite_refuse(work, "more than 16 MiB");
}

bool shwrite_hunk_finish(shwrite_work *work, shwrite_hunk_state *state) {
    core_str_t tail = shwrite_behind(state->content, state->done_byte);
    if (tail.len != 0 && state->ended_bare) {
        return shwrite_refuse_path(work, state->path, ": a line without its end stands in the middle");
    }
    core_buf_put_str(&work->list->made, tail);
    return core_buf_overflow(&work->list->made) ? shwrite_refuse(work, "more than 16 MiB") : true;
}
