#include <string.h>

#include "lib/ds/shtext/src/shtext_internal.h"

enum { PAIR_RUNS = 2, MERGE_FACTOR = 2 };

enum { SORT_READ = 0, SORT_MERGE, SORT_PRINT };

static bool parse_key_part(core_str_t text, uint64_t *field, shtext_key *key) {
    size_t place = 0;
    while (place < text.len && shtext_is_digit(shtext_byte(text, place))) place++;
    if (!shtext_parse_number(shtext_part(text, 0, place), field) || *field == 0) return false;
    while (place < text.len) {
        char letter = text.ptr[place];
        if (letter == 'n') key->numeric = true;
        else if (letter == 'h') key->human = true;
        else if (letter == 'r') key->reverse = true;
        else return false;
        place++;
    }
    return true;
}

static bool parse_key(core_str_t value, shtext_key *key) {
    core_str_t left = {0};
    core_str_t right = {0};
    bool has_last = core_str_split_once(value, (core_str_t){",", 1}, &left, &right);
    if (!parse_key_part(left, &key->first, key)) return false;
    if (has_last && !parse_key_part(right, &key->last, key)) return false;
    return !(key->numeric && key->human);
}

bool shtext_sort_take(shtext_run *run, char letter, core_str_t value) {
    if (letter == 't') {
        if (run->has_sign || value.len != 1u) return false;
        run->sign = value.ptr[0];
        run->has_sign = true;
        return true;
    }
    if (run->sorting.key_count == SHTEXT_KEYS) return false;
    shtext_key *key = &run->sorting.keys[run->sorting.key_count];
    memset(key, 0, sizeof *key);
    if (!parse_key(value, key)) return false;
    run->sorting.key_count++;
    return true;
}

bool shtext_sort_ready(shtext_run *run) {
    bool numeric = shtext_has(run, SHTEXT_SORT_NUMERIC);
    bool human = shtext_has(run, SHTEXT_SORT_HUMAN);
    bool reverse = shtext_has(run, SHTEXT_SORT_REVERSE);
    if (numeric && human) return false;
    if (run->sorting.key_count == 0 && (numeric || human)) {
        run->sorting.keys[0].first = 1;
        run->sorting.key_count = 1;
    }
    for (size_t index = 0; index < run->sorting.key_count; index++) {
        shtext_key *key = &run->sorting.keys[index];
        if (!key->numeric && !key->human && !key->reverse) {
            key->numeric = numeric;
            key->human = human;
            key->reverse = reverse;
        }
    }
    return shtext_is_plain_files(run);
}

static void sort_read_step(shtext_run *run) {
    shtext_sorting *sorting = &run->sorting;
    core_str_t line = {0};
    if (!shtext_line(run, &line)) {
        sorting->width = 1;
        sorting->middle = sorting->count > 1u ? 1u : sorting->count;
        sorting->right = sorting->middle;
        sorting->high = sorting->count > PAIR_RUNS ? PAIR_RUNS : sorting->count;
        run->stage = sorting->count > 1u ? SORT_MERGE : SORT_PRINT;
        return;
    }
    if (sorting->count == SHTEXT_LINES) {
        run->not_ours = true;
        return;
    }
    run->call.memory->lines[0][sorting->count] = line;
    sorting->count++;
}

static bool advance_merge(shtext_run *run) {
    shtext_sorting *sorting = &run->sorting;
    if (sorting->out < sorting->high) return true;
    sorting->left = sorting->high;
    if (sorting->left >= sorting->count) {
        sorting->side = 1u - sorting->side;
        sorting->width *= MERGE_FACTOR;
        if (sorting->width >= sorting->count) {
            sorting->out = 0;
            run->stage = SORT_PRINT;
            return false;
        }
        sorting->left = 0;
    }
    sorting->out = sorting->left;
    sorting->middle = sorting->left + sorting->width < sorting->count ? sorting->left + sorting->width : sorting->count;
    sorting->right = sorting->middle;
    sorting->high = sorting->middle + sorting->width < sorting->count ? sorting->middle + sorting->width : sorting->count;
    return true;
}

static void move_line(shtext_sorting *sorting, const core_str_t *from, core_str_t *into, bool take_right) {
    if (take_right) {
        into[sorting->out] = from[sorting->right];
        sorting->right++;
    } else {
        into[sorting->out] = from[sorting->left];
        sorting->left++;
    }
    sorting->out++;
}

static void sort_merge_step(shtext_run *run) {
    shtext_sorting *sorting = &run->sorting;
    if (!advance_merge(run)) return;
    core_str_t *from = run->call.memory->lines[sorting->side];
    core_str_t *into = run->call.memory->lines[1u - sorting->side];
    bool take_right = sorting->left == sorting->middle;
    if (!take_right && sorting->right < sorting->high) {
        core_str_t left_line = from[sorting->left];
        core_str_t right_line = from[sorting->right];
        shtext_spend(run, left_line.len + right_line.len);
        take_right = shtext_compare_lines(run, left_line, right_line) > 0;
    }
    move_line(sorting, from, into, take_right);
}

static void sort_print_step(shtext_run *run) {
    shtext_sorting *sorting = &run->sorting;
    if (sorting->out == sorting->count) {
        run->finished = true;
        return;
    }
    core_str_t line = run->call.memory->lines[sorting->side][sorting->out];
    sorting->out++;
    shtext_spend(run, line.len);
    if (shtext_has(run, SHTEXT_SORT_UNIQUE) && run->times != 0) {
        shtext_spend(run, run->before.len);
        if (shtext_compare_lines(run, run->before, line) == 0) return;
    }
    run->before = line;
    run->times = 1;
    shtext_put(run, line);
    shtext_put_word(run, "\n");
}

void shtext_sort_step(shtext_run *run) {
    if (run->stage == SORT_READ) sort_read_step(run);
    else if (run->stage == SORT_MERGE) sort_merge_step(run);
    else sort_print_step(run);
}
