#include <string.h>

#include "lib/ds/shfind/src/shfind_internal.h"

enum { WORK_MOST = 33554432, STEP_PRICE = 16 };

static size_t line_end(const shfind_file *file, size_t begin) {
    core_str_t text = file->source;
    if (file->binary) {
        while (begin < text.len && text.ptr[begin] != '\n' && text.ptr[begin] != '\0') begin++;
        return begin;
    }
    const char *feed = begin == text.len ? NULL : memchr(text.ptr + begin, '\n', text.len - begin);
    return feed == NULL ? text.len : (size_t)(feed - text.ptr);
}

static size_t line_begin(const shfind_file *file, size_t place, size_t least) {
    const char *text = file->source.ptr;
    while (place > least && text[place - 1u] != '\n' && !(file->binary && text[place - 1u] == '\0')) place--;
    return place;
}

static size_t behind_line(const shfind_file *file, size_t end) {
    return end < file->source.len ? end + 1u : end;
}

static bool is_ours(shfind_run *run, core_str_t line) {
    shfind_spend(run, line.len);
    if (line.len > WORK_MOST / run->pattern.program.step_count || !shfind_is_clear(run, line)) run->not_ours = true;
    return !run->not_ours;
}

static bool find_part(shfind_run *run, core_str_t line, size_t from) {
    linematch_memory *memory = run->call.memory;
    uint64_t before = memory->visited;
    bool found = linematch_find(&run->pattern.program, (linematch_line){line, from}, memory);
    bool words = shfind_has(run, SHFIND_WORD) && !shfind_has(run, SHFIND_LINE);
    if (found && words && memory->found[0] == memory->found[1]) run->not_ours = true;
    shfind_spend(run, (found ? memory->found[1] : line.len) - from);
    shfind_spend(run, (memory->visited - before) * STEP_PRICE);
    return found;
}

static void look_on(shfind_run *run, shfind_key *key, size_t window) {
    const shfind_file *file = &run->file;
    if (key->next < file->searched) {
        key->next = file->searched;
        key->hit = false;
    }
    if (key->hit || key->next >= window) return;
    size_t place = window - key->next;
    key->hit = shfind_scan(key, shfind_has(run, SHFIND_FOLD), shfind_part(file->source, key->next, window), &place);
    key->next += place;
    shfind_spend(run, place);
}

static size_t next_hit(shfind_run *run, size_t window) {
    size_t nearest = CORE_NPOS;
    if (run->pattern.key_count == 0) return run->file.searched;
    for (size_t index = 0; index < run->pattern.key_count; index++) {
        shfind_key *key = &run->pattern.keys[index];
        look_on(run, key, window);
        if (key->hit && key->next < nearest) nearest = key->next;
    }
    return nearest;
}

static size_t window_end(shfind_run *run) {
    shfind_file *file = &run->file;
    if (file->searched < file->window) return file->window;
    file->window = file->source.len;
    if (file->source.len - file->searched <= run->left) return file->window;
    size_t least = file->searched + run->left;
    file->window = behind_line(file, line_end(file, least));
    shfind_spend(run, file->window - least);
    return file->window;
}

static bool select_line(shfind_run *run) {
    shfind_file *file = &run->file;
    bool inverted = shfind_has(run, SHFIND_INVERT);
    size_t window = window_end(run);
    size_t hit = next_hit(run, window);
    if (hit == CORE_NPOS && !inverted) {
        file->searched = window;
        return false;
    }
    file->begin = inverted ? file->searched : line_begin(file, hit, file->searched);
    file->end = line_end(file, file->begin);
    file->searched = behind_line(file, file->end);
    shfind_spend(run, file->end - file->begin);
    core_str_t line = shfind_part(file->source, file->begin, file->end);
    bool matches = hit <= file->end && (run->pattern.certain || (is_ours(run, line) && find_part(run, line, 0)));
    return matches != inverted;
}

static bool has_enough(const shfind_run *run) {
    const shfind_file *file = &run->file;
    bool first_only = file->binary && !shfind_has(run, SHFIND_COUNTS);
    if (file->searched >= file->source.len || file->selected >= run->options.most) return true;
    return file->selected != 0 && (first_only || shfind_has(run, SHFIND_QUIET | SHFIND_WITH | SHFIND_WITHOUT));
}

static bool shows_lines(const shfind_run *run) {
    return !run->file.binary && !shfind_has(run, SHFIND_QUIET | SHFIND_WITH | SHFIND_WITHOUT | SHFIND_COUNTS);
}

void shfind_search_step(shfind_run *run) {
    shfind_file *file = &run->file;
    file->found = false;
    if (has_enough(run)) {
        file->begin = file->source.len;
        run->stage = shows_lines(run) ? SHFIND_BEHIND : SHFIND_CLOSE;
    } else if (select_line(run)) {
        file->selected++;
        file->found = true;
        run->used = run->used || file->binary;
        if (shows_lines(run)) run->stage = SHFIND_BEHIND;
    }
}

void shfind_behind_step(shfind_run *run) {
    shfind_file *file = &run->file;
    if (file->pending != 0 && file->printed < file->begin) {
        file->pending--;
        file->show = file->printed;
        file->trailing = true;
        run->stage = SHFIND_SHOW;
        return;
    }
    run->stage = file->found ? SHFIND_LEAD : SHFIND_CLOSE;
}

void shfind_lead_step(shfind_run *run) {
    shfind_file *file = &run->file;
    file->show = file->begin;
    file->trailing = false;
    for (uint64_t count = run->options.before; count != 0 && file->show > file->printed; count--) {
        file->show = line_begin(file, file->show - 1u, file->printed);
    }
    shfind_spend(run, file->begin - file->show);
    if (run->options.context && run->used && (!file->any_printed || file->show != file->printed)) shfind_put_word(run, "--\n");
    run->used = true;
    run->stage = SHFIND_SHOW;
}

static bool is_counted(shfind_run *run) {
    shfind_file *file = &run->file;
    size_t end = file->show;
    if (!shfind_has(run, SHFIND_NUMBERS)) return true;
    if (end - file->counted > run->left) end = file->counted + run->left;
    file->number += shfind_count_lines(shfind_part(file->source, file->counted, end));
    shfind_spend(run, end - file->counted);
    file->counted = end;
    return end == file->show;
}

static void put_head(shfind_run *run, const char *sign) {
    if (shfind_shows_names(run)) {
        shfind_put(run, run->name);
        shfind_put_word(run, sign);
    }
    if (shfind_has(run, SHFIND_NUMBERS)) {
        shfind_put_number(run, run->file.number);
        shfind_put_word(run, sign);
    }
}

static void put_line(shfind_run *run, core_str_t line, bool selected) {
    if (!run->ripgrep && !shfind_is_sound(line)) {
        run->not_ours = run->not_ours || run->options.context;
        run->file.garbled = true;
        return;
    }
    put_head(run, selected ? ":" : "-");
    shfind_put(run, line);
    shfind_put_word(run, "\n");
}

static core_str_t take_shown(shfind_run *run) {
    shfind_file *file = &run->file;
    size_t end = line_end(file, file->show);
    core_str_t line = shfind_part(file->source, file->show, end);
    file->shown_end = end;
    file->printed = behind_line(file, end);
    file->any_printed = true;
    shfind_spend(run, line.len);
    return line;
}

void shfind_show_step(shfind_run *run) {
    shfind_file *file = &run->file;
    bool selected = !file->trailing && file->show == file->begin;
    if (!is_counted(run)) return;
    core_str_t line = take_shown(run);
    if (file->trailing) run->stage = SHFIND_BEHIND;
    if (selected) {
        file->pending = run->options.after;
        run->stage = SHFIND_SEARCH;
    }
    if (shfind_has(run, SHFIND_ONLY) && selected != shfind_has(run, SHFIND_INVERT)) {
        file->part = 0;
        run->resume = run->stage;
        run->stage = SHFIND_PARTS;
        return;
    }
    if (!shfind_has(run, SHFIND_ONLY)) put_line(run, line, selected);
    file->show = file->printed;
}

void shfind_parts_step(shfind_run *run) {
    shfind_file *file = &run->file;
    core_str_t line = shfind_part(file->source, file->show, file->shown_end);
    if (file->part == 0 && !is_ours(run, line)) return;
    if (file->part >= line.len || !find_part(run, line, file->part)) {
        file->show = file->printed;
        run->stage = run->resume;
        return;
    }
    size_t begin = run->call.memory->found[0];
    size_t end = run->call.memory->found[1];
    file->part = begin == end ? end + 1u : end;
    if (begin == end) return;
    put_head(run, shfind_has(run, SHFIND_INVERT) ? "-" : ":");
    shfind_put(run, shfind_part(line, begin, end));
    shfind_put_word(run, "\n");
}
