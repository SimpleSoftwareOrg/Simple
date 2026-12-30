#include "lib/ds/shwrite/src/shwrite_internal.h"

enum { HALF_LENGTH_FACTOR = 2 };

typedef struct near_run {
    size_t best_same;
    size_t best_start;
    size_t bad_line;
    core_str_t bad_text;
    size_t wanted_lines;
    size_t budget;
} near_run;

typedef struct near_like {
    size_t best_score;
    size_t best_line;
    core_str_t best_text;
    size_t budget;
} near_like;

static bool is_trim_byte(char byte) {
    return byte == ' ' || byte == '\t' || byte == '\r' || byte == '\n';
}

static core_str_t trim_line(core_str_t line) {
    size_t start = 0;
    size_t end = line.len;
    while (start < end && is_trim_byte(line.ptr[start])) start++;
    while (end > start && is_trim_byte(line.ptr[end - 1u])) end--;
    return (core_str_t){line.ptr + start, end - start};
}

static core_str_t clip_shown(core_str_t line) {
    return shwrite_clip(trim_line(line));
}

static size_t count_wanted_lines(core_str_t wanted) {
    size_t offset = 0;
    shwrite_line line = {0};
    while (shwrite_line_next(wanted, &offset, &line)) continue;
    return line.number;
}

static size_t match_run(core_str_t text, size_t start, core_str_t wanted, near_run *best) {
    size_t text_pos = start;
    size_t want_pos = 0;
    shwrite_line text_line = {0};
    shwrite_line want_line = {0};
    size_t same = 0;
    while (best->budget > 0 && shwrite_line_next(wanted, &want_pos, &want_line)) {
        best->budget--;
        if (!shwrite_line_next(text, &text_pos, &text_line)) break;
        if (!core_str_eq(text_line.text, want_line.text)) break;
        same++;
    }
    return same;
}

static void record_run(core_str_t text, const shwrite_line *start_line, size_t same, near_run *best) {
    if (same <= best->best_same) return;
    best->best_same = same;
    best->best_start = start_line->number;
    best->bad_line = 0;
    best->bad_text = (core_str_t){NULL, 0};
    if (same == best->wanted_lines) return;
    size_t pos = start_line->start;
    shwrite_line probe = {0};
    for (size_t step = 0; step <= same; step++) {
        if (!shwrite_line_next(text, &pos, &probe)) return;
    }
    best->bad_line = start_line->number + same;
    best->bad_text = probe.text;
}

static void find_best_run(core_str_t text, core_str_t wanted, near_run *best) {
    best->wanted_lines = count_wanted_lines(wanted);
    best->budget = SHWRITE_COMPARE_LIMIT;
    size_t pos = 0;
    shwrite_line line = {0};
    while (best->budget > 0 && shwrite_line_next(text, &pos, &line)) {
        size_t same = match_run(text, line.start, wanted, best);
        record_run(text, &line, same, best);
        if (same == best->wanted_lines) return;
    }
}

static void put_run(shwrite_work *work, const near_run *best) {
    if (best->best_same == best->wanted_lines) {
        shwrite_say_put(work, "it stands at line ");
        shwrite_say_num(work, best->best_start);
        return;
    }
    shwrite_say_put(work, "from line ");
    shwrite_say_num(work, best->best_start);
    shwrite_say_put(work, " on ");
    shwrite_say_num(work, best->best_same);
    shwrite_say_put(work, best->best_same == 1 ? " line is the same, then " : " lines are the same, then ");
    if (best->bad_line == 0) {
        shwrite_say_put(work, "the file ends");
        return;
    }
    shwrite_say_put(work, "line ");
    shwrite_say_num(work, best->bad_line);
    shwrite_say_put(work, " has: ");
    shwrite_say_str(work, clip_shown(best->bad_text));
}

static core_str_t first_non_blank(core_str_t wanted) {
    size_t pos = 0;
    shwrite_line line = {0};
    while (shwrite_line_next(wanted, &pos, &line)) {
        core_str_t trimmed = trim_line(line.text);
        if (trimmed.len != 0) return trimmed;
    }
    return (core_str_t){NULL, 0};
}

static size_t score_pair(core_str_t first, core_str_t second) {
    size_t limit = first.len < second.len ? first.len : second.len;
    size_t begin = 0;
    while (begin < limit && first.ptr[begin] == second.ptr[begin]) begin++;
    size_t back = 0;
    while (back < limit - begin && first.ptr[first.len - 1u - back] == second.ptr[second.len - 1u - back]) back++;
    return begin + back;
}

static void find_alike(core_str_t text, core_str_t first, near_like *best) {
    size_t pos = 0;
    shwrite_line line = {0};
    while (best->budget > 0 && shwrite_line_next(text, &pos, &line)) {
        best->budget--;
        size_t score = score_pair(first, trim_line(line.text));
        if (score > best->best_score) {
            best->best_score = score;
            best->best_line = line.number;
            best->best_text = line.text;
        }
    }
}

static void put_alike(shwrite_work *work, core_str_t first, const near_like *like) {
    if (like->best_score == 0 || like->best_score * HALF_LENGTH_FACTOR < first.len) {
        shwrite_say_put(work, "no line is alike");
        return;
    }
    shwrite_say_put(work, "line ");
    shwrite_say_num(work, like->best_line);
    shwrite_say_put(work, " is alike: ");
    shwrite_say_str(work, clip_shown(like->best_text));
}

void shwrite_near(shwrite_work *work, core_str_t text, core_str_t wanted) {
    near_run run = {0};
    find_best_run(text, wanted, &run);
    if (run.best_same > 0) {
        put_run(work, &run);
        return;
    }
    core_str_t first = first_non_blank(wanted);
    if (first.len == 0) {
        shwrite_say_put(work, "no line is alike");
        return;
    }
    near_like like = {.budget = run.budget};
    find_alike(text, first, &like);
    put_alike(work, first, &like);
}
