#include <string.h>

#include "lib/ds/shread/src/shread_internal.h"

enum { COUNT_WORD = 1, FILE_WORD, WORDS_WITH_COUNT };
enum { LINES_USUAL = 10 };

static bool read_need(shread_run *run) {
    core_str_t text = run->value;
    if (run->letter == '\0') {
        run->letter = 'n';
        run->ends.need = LINES_USUAL;
        return true;
    }
    if (run->ends.backward && shread_begins(text, '-')) text = shread_behind(text, 1);
    return shread_number(text, &run->ends.need);
}

bool shread_head_ready(shread_run *run) {
    run->ends.before = true;
    run->ends.backward = shread_begins(run->value, '-');
    return read_need(run);
}

static bool is_short_count(const shread_run *run) {
    uint64_t number = 0;
    core_str_t word = run->call.count > COUNT_WORD ? run->call.words[COUNT_WORD] : (core_str_t){0};
    return shread_is_option(word) && shread_number(shread_behind(word, 1), &number);
}

static bool is_short_form_ok(const shread_run *run) {
    const shread_call *call = &run->call;
    if (!is_short_count(run) || call->count < WORDS_WITH_COUNT) return true;
    return call->count == WORDS_WITH_COUNT && !shread_is_option(call->words[FILE_WORD]);
}

bool shread_tail_ready(shread_run *run) {
    if (run->call.count > 1 && shread_begins(run->call.words[1], '+')) return false;
    if (!is_short_form_ok(run)) return false;
    run->ends.backward = !shread_begins(run->value, '+');
    if (!run->ends.backward) run->value = shread_behind(run->value, 1);
    if (!read_need(run)) return false;
    run->finished = run->ends.backward && run->ends.need == 0;
    if (!run->ends.backward && run->ends.need != 0) run->ends.need--;
    return true;
}

static bool has_several(const shread_run *run) {
    shread_operands operands = {.index = 1};
    core_str_t word = {0};
    return shread_operand(run, &operands, &word) && shread_operand(run, &operands, &word);
}

static void put_heading(shread_run *run) {
    if (!has_several(run)) return;
    shread_put_word(run, run->ends.headed ? "\n==> " : "==> ");
    if (shread_is(run->name, "-")) {
        shread_put_word(run, "standard input");
    } else {
        shread_put(run, run->name);
    }
    shread_put_word(run, " <==\n");
    run->ends.headed = true;
}

static void open_end(shread_run *run) {
    shread_ends *ends = &run->ends;
    shread_found found = SHREAD_FOUND;
    if (!shread_next(run, "-")) {
        run->finished = true;
        return;
    }
    found = shread_open(run);
    if (found != SHREAD_FOUND && found != SHREAD_IS_FOLDER) {
        shread_say(run, ": cannot open '", "' for reading: ", found);
        return;
    }
    run->open = true;
    if (found == SHREAD_IS_FOLDER) run->source = (core_str_t){0};
    ends->mark = ends->backward ? run->source.len : 0;
    ends->scanned = false;
    run->lines = 0;
    put_heading(run);
}

static void finish_scan(shread_run *run) {
    const shread_ends *ends = &run->ends;
    run->ends.scanned = true;
    if (ends->before) {
        run->source.len = ends->mark;
    } else {
        shread_advance(run, ends->mark);
    }
}

static void scan_bytes(shread_run *run) {
    size_t whole = run->source.len;
    size_t count = run->ends.need < whole ? (size_t)run->ends.need : whole;
    run->ends.mark = run->ends.backward ? whole - count : count;
    finish_scan(run);
}

static void scan_forward(shread_run *run) {
    shread_ends *ends = &run->ends;
    core_str_t piece = shread_share(run, shread_behind(run->source, ends->mark));
    const char *end = memchr(piece.ptr, '\n', piece.len);
    size_t count = end == NULL ? piece.len : (size_t)(end - piece.ptr) + 1u;
    ends->mark += count;
    run->lines += end == NULL ? 0 : 1;
    shread_spend(run, count);
}

static void scan_backward(shread_run *run) {
    shread_ends *ends = &run->ends;
    const char *bytes = run->source.ptr;
    size_t count = 0;
    while (ends->mark != 0 && count < run->left) {
        bool ends_line = bytes[ends->mark - 1u] == '\n' && ends->mark != run->source.len;
        if (ends_line) run->lines++;
        if (run->lines == ends->need) break;
        ends->mark--;
        count++;
    }
    shread_spend(run, count);
}

static void scan(shread_run *run) {
    const shread_ends *ends = &run->ends;
    if (run->letter == 'c') {
        scan_bytes(run);
    } else if (run->lines == ends->need || ends->mark == (ends->backward ? 0 : run->source.len)) {
        finish_scan(run);
    } else if (ends->backward) {
        scan_backward(run);
    } else {
        scan_forward(run);
    }
}

static void end_folder(shread_run *run) {
    const shread_ends *ends = &run->ends;
    run->open = false;
    if (ends->before && !ends->backward && ends->need == 0) return;
    shread_say(run, ": error reading '", "': ", SHREAD_IS_FOLDER);
    run->not_ours = run->not_ours || (!ends->before && !ends->backward);
}

void shread_ends_step(shread_run *run) {
    if (!run->open) {
        open_end(run);
    } else if (shread_is_folder(run->spot.row) && !shread_is(run->name, "-")) {
        end_folder(run);
    } else if (!run->ends.scanned) {
        scan(run);
    } else if (run->source.len != 0) {
        core_str_t piece = shread_share(run, run->source);
        shread_put(run, piece);
        shread_advance(run, piece.len);
    } else {
        run->open = false;
    }
}
