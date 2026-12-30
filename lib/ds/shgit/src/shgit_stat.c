#include <string.h>

#include "lib/ds/shgit/src/shgit_internal.h"
#include "lib/fmt/jutf8/jutf8.h"

enum { GRAPH_CAP = 80, GRAPH_SIDE = 24, GRAPH_MIN = 6, GRAPH_FIXED = 6, GRAPH_PAD = 74, BINARY_MIN_DIGITS = 3, BINARY_BASE = 14 };
enum { BINARY_WORD = sizeof "Bin " - 1, DOTS = sizeof "..." - 1, ONE_SIGN_OF_EACH = 2 };

void shgit_widths(shgit_sizes *sizes, size_t longest, size_t binary) {
    size_t side = GRAPH_SIDE - sizes->digits;
    sizes->name = longest;
    sizes->graph = sizes->most + BINARY_WORD > binary ? sizes->most : binary - BINARY_WORD;
    if (longest + sizes->digits + GRAPH_FIXED + sizes->graph <= GRAPH_CAP) return;
    if (side < GRAPH_MIN) side = GRAPH_MIN;
    if (sizes->graph > side) sizes->graph = side;
    if (longest > GRAPH_PAD - sizes->digits - sizes->graph) sizes->name = GRAPH_PAD - sizes->digits - sizes->graph;
    else sizes->graph = GRAPH_PAD - sizes->digits - longest;
}

static uint64_t scale_bar(uint64_t part, size_t width, uint64_t most) {
    if (part == 0) return 0;
    return 1u + part * (width - 1u) / most;
}

static bool load_stat_side(const treerows_port *port, const treerows_row *row, core_str_t *bytes) {
    *bytes = (core_str_t){"", 0};
    if (row == NULL) return true;
    if (row->mode == TREEROWS_REPOSITORY) return false;
    return port->bytes(port->context, row, bytes);
}

static void record_binary(shgit_run *run, shgit_file *file, core_str_t texts[2]) {
    size_t bin_width;
    file->binary = true;
    file->added = texts[0].len;
    file->removed = texts[1].len;
    bin_width = BINARY_BASE + shgit_digits(file->added) + shgit_digits(file->removed);
    if (bin_width > run->sizes.graph) run->sizes.graph = bin_width;
}

static void record_stat(shgit_run *run, shgit_file *file, textdiff_answer answer, core_str_t texts[2]) {
    textdiff_counts counts;
    if (answer == TEXTDIFF_BAD_NAME) {
        run->not_ours = true;
        return;
    }
    if (answer == TEXTDIFF_SAME) return;
    if (answer != TEXTDIFF_CHANGED) {
        record_binary(run, file, texts);
        return;
    }
    counts = textdiff_stat(&run->call.memory->diff);
    file->added = counts.added;
    file->removed = counts.removed;
    if (file->added + file->removed > run->sizes.most) run->sizes.most = file->added + file->removed;
    run->sizes.added += file->added;
    run->sizes.removed += file->removed;
}

static void finish_counting(shgit_run *run) {
    size_t longest = run->sizes.name;
    size_t binary = run->sizes.graph;
    run->sizes.digits = shgit_digits(run->sizes.most);
    if (binary > 0 && run->sizes.digits < BINARY_MIN_DIGITS) run->sizes.digits = BINARY_MIN_DIGITS;
    shgit_widths(&run->sizes, longest, binary);
    run->at = 0;
    run->stage = SHGIT_PRINT;
}

static void measure_name(shgit_run *run, const shgit_file *file) {
    core_str_t shown = shgit_shown(run, 0, core_str_from_cstr(""), (core_str_t){file->path, file->length});
    size_t shown_letters = shgit_letters(shown);
    if (shown_letters > run->sizes.name) run->sizes.name = shown_letters;
}

static void count_one_file(shgit_run *run, shgit_file *file) {
    core_str_t texts[2];
    textdiff_ask ask = {.old_name = {"a", 1}, .new_name = {"b", 1}, .around = TEXTDIFF_AROUND};
    measure_name(run, file);
    if (!load_stat_side(run->ask.base, file->before, &texts[0]) || !load_stat_side(run->call.work, file->after, &texts[1])) {
        run->not_ours = true;
        return;
    }
    if (!core_str_eq(texts[0], texts[1])) {
        ask.old_text = texts[0];
        ask.new_text = texts[1];
        record_stat(run, file, textdiff_begin(&run->call.memory->diff, &ask), texts);
    }
    run->at++;
}

void shgit_stat_count_step(shgit_run *run) {
    shgit_memory *memory = run->call.memory;
    if (run->at >= memory->count) {
        finish_counting(run);
        return;
    }
    count_one_file(run, &memory->files[memory->order[run->at]]);
}

static size_t find_slash(core_str_t text, size_t start) {
    for (size_t index = start; index < text.len; index++) {
        if (text.ptr[index] == '/') return index;
    }
    return start;
}

static bool is_continuation(char byte) {
    return ((uint8_t)byte & ~UTF8_CONTINUATION_MASK) == UTF8_CONTINUATION;
}

static core_str_t shorten_name(core_str_t text, size_t limit, bool *dotted) {
    size_t letters = shgit_letters(text);
    size_t start = 0;
    size_t room;
    *dotted = false;
    if (letters <= limit) return text;
    *dotted = true;
    room = limit - DOTS;
    while (start < text.len && is_continuation(text.ptr[start])) start++;
    while (letters > room && start < text.len) {
        start++;
        while (start < text.len && is_continuation(text.ptr[start])) start++;
        letters--;
    }
    return shgit_behind(text, find_slash(text, start));
}

static void scale_both(uint64_t *plus, uint64_t *minus, size_t width, uint64_t most) {
    uint64_t total = scale_bar(*plus + *minus, width, most);
    if (total < ONE_SIGN_OF_EACH && *plus != 0 && *minus != 0) total = ONE_SIGN_OF_EACH;
    if (*plus < *minus) {
        *plus = scale_bar(*plus, width, most);
        *minus = total - *plus;
        return;
    }
    *minus = scale_bar(*minus, width, most);
    *plus = total - *minus;
}

static void put_graph(shgit_run *run, uint64_t added, uint64_t removed) {
    uint64_t plus = added;
    uint64_t minus = removed;
    if (plus + minus == 0) return;
    shgit_put_word(run, " ");
    if (run->sizes.graph <= run->sizes.most) scale_both(&plus, &minus, run->sizes.graph, run->sizes.most);
    shgit_put_repeat(run, '+', plus);
    shgit_put_repeat(run, '-', minus);
}

static void put_summary_part(shgit_run *run, uint64_t value, const char *one, const char *many) {
    shgit_put_word(run, ", ");
    shgit_put_number(run, value, 0);
    shgit_put_word(run, value == 1u ? one : many);
}

static void put_summary(shgit_run *run) {
    uint64_t count = run->call.memory->count;
    run->stage = SHGIT_END;
    if (count == 0) return;
    shgit_put_word(run, " ");
    shgit_put_number(run, count, 0);
    shgit_put_word(run, count == 1u ? " file changed" : " files changed");
    if (run->sizes.added > 0 || run->sizes.removed == 0) {
        put_summary_part(run, run->sizes.added, " insertion(+)", " insertions(+)");
    }
    if (run->sizes.removed > 0 || run->sizes.added == 0) {
        put_summary_part(run, run->sizes.removed, " deletion(-)", " deletions(-)");
    }
    shgit_put_word(run, "\n");
}

static void put_binary_row(shgit_run *run, const shgit_file *file) {
    size_t pad = run->sizes.digits > BINARY_MIN_DIGITS ? run->sizes.digits - BINARY_MIN_DIGITS : 0;
    shgit_put_repeat(run, ' ', pad);
    shgit_put_word(run, "Bin ");
    shgit_put_number(run, file->added, 0);
    shgit_put_word(run, " -> ");
    shgit_put_number(run, file->removed, 0);
    shgit_put_word(run, " bytes\n");
}

static void put_stat_name(shgit_run *run, const shgit_file *file) {
    bool dotted;
    core_str_t name = shorten_name(shgit_shown(run, 0, core_str_from_cstr(""), (core_str_t){file->path, file->length}), run->sizes.name, &dotted);
    size_t used = shgit_letters(name) + (dotted ? DOTS : 0);
    shgit_put_word(run, dotted ? " ..." : " ");
    shgit_put(run, name);
    shgit_put_repeat(run, ' ', run->sizes.name - used);
    shgit_put_word(run, " | ");
}

void shgit_stat_print_step(shgit_run *run) {
    const shgit_file *file;
    if (run->at >= run->call.memory->count) {
        put_summary(run);
        return;
    }
    file = shgit_file_at(run, run->at);
    run->at++;
    put_stat_name(run, file);
    if (file->binary) {
        put_binary_row(run, file);
        return;
    }
    shgit_put_number(run, file->added + file->removed, run->sizes.digits);
    put_graph(run, file->added, file->removed);
    shgit_put_word(run, "\n");
}
