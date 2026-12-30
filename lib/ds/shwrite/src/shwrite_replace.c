#include <string.h>

#include "lib/ds/shwrite/src/shwrite_internal.h"

enum { SECOND_HIT = 2 };

typedef struct replace_ask {
    bool all;
    bool ended;
    core_str_t sign;
    core_str_t path;
    core_str_t old_text;
    core_str_t new_text;
    size_t operands;
} replace_ask;

typedef struct replace_hits {
    size_t count;
    size_t first_pos;
    size_t first_line;
    size_t second_line;
} replace_hits;

static bool refuse_form(shwrite_work *work, core_str_t sign) {
    shwrite_say_begin(work);
    shwrite_say_put(work, "give the old and the new text as two words, or in the input behind the lines \"");
    shwrite_say_str(work, sign);
    shwrite_say_put(work, " OLD\" and \"");
    shwrite_say_str(work, sign);
    shwrite_say_put(work, " NEW\"");
    shwrite_say_end(work);
    work->said->exit_code = 1;
    work->answer = SHWRITE_REFUSED;
    return false;
}

static bool take_option(shwrite_work *work, replace_ask *ask, size_t *index) {
    core_str_t word = work->call->words[*index];
    if (shwrite_is(word, "--")) {
        ask->ended = true;
        return true;
    }
    if (shwrite_is(word, "--all")) {
        ask->all = true;
        return true;
    }
    if (shwrite_is(word, "--mark")) {
        if (*index + 1u >= work->call->count) return shwrite_refuse(work, "give a sign behind --mark");
        (*index)++;
        ask->sign = work->call->words[*index];
        return true;
    }
    return shwrite_refuse_option(work, word, " is no option; put -- in front of a text that begins with -");
}

enum { OPERAND_PATH, OPERAND_OLD, OPERAND_NEW, ALL_OPERANDS };

static void take_operand(replace_ask *ask, core_str_t word) {
    if (ask->operands == OPERAND_PATH) ask->path = word;
    if (ask->operands == OPERAND_OLD) ask->old_text = word;
    if (ask->operands == OPERAND_NEW) ask->new_text = word;
    ask->operands++;
}

static bool parse_args(shwrite_work *work, replace_ask *ask) {
    ask->sign = core_str_from_cstr("===");
    for (size_t index = 1; index < work->call->count; index++) {
        core_str_t word = work->call->words[index];
        bool allow_opt = !ask->ended && ask->operands < OPERAND_NEW;
        if (allow_opt && shwrite_is_option(word)) {
            if (!take_option(work, ask, &index)) return false;
            continue;
        }
        take_operand(ask, word);
    }
    if (!shwrite_sign_ok(ask->sign)) return shwrite_refuse(work, "the sign has 1 to 16 bytes without blanks");
    return ask->operands == 1 || ask->operands == ALL_OPERANDS ? true : refuse_form(work, ask->sign);
}

static bool line_is_mark(core_str_t line, core_str_t sign, const char *label) {
    if (line.len != 0 && line.ptr[line.len - 1u] == '\n') line.len--;
    size_t label_len = strlen(label);
    if (line.len != sign.len + 1u + label_len) return false;
    if (!core_str_starts_with(line, sign) || line.ptr[sign.len] != ' ') return false;
    return core_str_eq(shwrite_behind(line, sign.len + 1u), (core_str_t){label, label_len});
}

static bool scan_new_mark(shwrite_work *work, replace_ask *ask, size_t *pos, shwrite_line *line) {
    size_t found = 0;
    size_t mark_start = 0;
    size_t mark_end = 0;
    size_t old_start = line->end;
    while (shwrite_line_next(work->call->input, pos, line)) {
        if (line_is_mark(line->text, ask->sign, "OLD")) return refuse_form(work, ask->sign);
        if (!line_is_mark(line->text, ask->sign, "NEW")) continue;
        found++;
        mark_start = line->start;
        mark_end = line->end;
    }
    if (found != 1) return refuse_form(work, ask->sign);
    ask->old_text = (core_str_t){work->call->input.ptr + old_start, mark_start - old_start};
    ask->new_text = (core_str_t){work->call->input.ptr + mark_end, work->call->input.len - mark_end};
    return true;
}

static bool parse_input(shwrite_work *work, replace_ask *ask) {
    size_t pos = 0;
    shwrite_line line = {0};
    if (!shwrite_line_next(work->call->input, &pos, &line) || !line_is_mark(line.text, ask->sign, "OLD")) {
        return refuse_form(work, ask->sign);
    }
    return scan_new_mark(work, ask, &pos, &line);
}

static bool refuse_none(shwrite_work *work, core_str_t path, core_str_t text, core_str_t old_text) {
    shwrite_say_begin(work);
    shwrite_say_str(work, path);
    shwrite_say_put(work, ": the old text stands 0 times; ");
    shwrite_near(work, text, old_text);
    shwrite_say_end(work);
    work->said->exit_code = 1;
    work->answer = SHWRITE_REFUSED;
    return false;
}

static bool refuse_many(shwrite_work *work, core_str_t path, const replace_hits *hits) {
    shwrite_say_begin(work);
    shwrite_say_str(work, path);
    shwrite_say_put(work, ": the old text stands ");
    shwrite_say_num(work, hits->count);
    shwrite_say_put(work, " times, at lines ");
    shwrite_say_num(work, hits->first_line);
    shwrite_say_put(work, " and ");
    shwrite_say_num(work, hits->second_line);
    shwrite_say_put(work, "; give more text around it, or --all");
    shwrite_say_end(work);
    work->said->exit_code = 1;
    work->answer = SHWRITE_REFUSED;
    return false;
}

static bool say_replace_done(shwrite_work *work, core_str_t path, size_t count, size_t line) {
    shwrite_say_begin(work);
    shwrite_say_str(work, path);
    shwrite_say_put(work, ": ");
    shwrite_say_num(work, count);
    shwrite_say_put(work, count == 1 ? " place" : " places");
    if (line != 0) {
        shwrite_say_put(work, ", line ");
        shwrite_say_num(work, line);
    }
    shwrite_say_end(work);
    return true;
}

static bool save_replaced(shwrite_work *work, const replace_ask *ask, const treerows_row *row, size_t start) {
    if (core_buf_overflow(&work->list->made)) return shwrite_refuse(work, "more than 16 MiB");
    shwrite_change *change = shwrite_add(work, SHWRITE_FILE, ask->path);
    if (change == NULL) return false;
    change->mode = row->mode;
    change->content = shwrite_made_from(work->list, start);
    return true;
}

static void count_hits(shwrite_work *work, const replace_ask *ask, core_str_t text, replace_hits *hits) {
    shwrite_search search = {.text = text, .old = ask->old_text};
    size_t place = 0;
    shwrite_learn(&search, work->list->steps);
    while (shwrite_next(&search, &place)) {
        hits->count++;
        if (hits->count == 1) hits->first_pos = place;
        if (hits->count == 1) hits->first_line = shwrite_count_lines(text, place);
        if (hits->count == SECOND_HIT) hits->second_line = shwrite_count_lines(text, place);
    }
}

static bool apply_once(shwrite_work *work, const replace_ask *ask, core_str_t text, const treerows_row *row) {
    replace_hits hits = {0};
    count_hits(work, ask, text, &hits);
    if (hits.count == 0) return refuse_none(work, ask->path, text, ask->old_text);
    if (hits.count > 1) return refuse_many(work, ask->path, &hits);
    size_t start = core_buf_len(&work->list->made);
    core_buf_put(&work->list->made, text.ptr, hits.first_pos);
    core_buf_put_str(&work->list->made, ask->new_text);
    core_buf_put_str(&work->list->made, shwrite_behind(text, hits.first_pos + ask->old_text.len));
    return save_replaced(work, ask, row, start) && say_replace_done(work, ask->path, 1, hits.first_line);
}

static bool apply_all(shwrite_work *work, const replace_ask *ask, core_str_t text, const treerows_row *row) {
    shwrite_search search = {.text = text, .old = ask->old_text};
    size_t start = core_buf_len(&work->list->made);
    size_t copied = 0;
    size_t place = 0;
    size_t count = 0;
    shwrite_learn(&search, work->list->steps);
    while (shwrite_next(&search, &place)) {
        core_buf_put(&work->list->made, text.ptr + copied, place - copied);
        core_buf_put_str(&work->list->made, ask->new_text);
        copied = place + ask->old_text.len;
        search.same = 0;
        count++;
    }
    if (count == 0) return refuse_none(work, ask->path, text, ask->old_text);
    core_buf_put_str(&work->list->made, shwrite_behind(text, copied));
    return save_replaced(work, ask, row, start) && say_replace_done(work, ask->path, count, 0);
}

static bool check_texts(shwrite_work *work, const replace_ask *ask) {
    if (ask->old_text.len == 0) return shwrite_refuse(work, "the old text is empty");
    if (ask->old_text.len > SHWRITE_OLD) return shwrite_refuse(work, "the old text is longer than 65,536 bytes");
    if (core_str_eq(ask->old_text, ask->new_text)) return shwrite_refuse(work, "old and new text are the same");
    return true;
}

static bool open_replace_file(shwrite_work *work, replace_ask *ask, treerows_entry *entry, core_str_t *text) {
    if (!shwrite_path(work, ask->path, &ask->path)) return false;
    if (ask->path.len == 0) return shwrite_refuse(work, "give a file path");
    int found = shwrite_look(work, ask->path, entry);
    if (found == SHWRITE_LOOK_LINK || found == SHWRITE_LOOK_REPO) {
        return shwrite_other_path(work, ask->path, " leads through a link or another repository");
    }
    if (found != SHWRITE_LOOK_FILE) return shwrite_refuse_path(work, ask->path, ": no such file");
    return shwrite_read_bytes(work, ask->path, entry->row, text);
}

bool shwrite_run_replace(shwrite_work *work) {
    replace_ask ask = {0};
    treerows_entry entry = {0};
    core_str_t text = {0};
    if (!parse_args(work, &ask)) return false;
    if (ask.operands == 1 && !parse_input(work, &ask)) return false;
    if (!check_texts(work, &ask) || !open_replace_file(work, &ask, &entry, &text)) return false;
    return ask.all ? apply_all(work, &ask, text, entry.row) : apply_once(work, &ask, text, entry.row);
}
