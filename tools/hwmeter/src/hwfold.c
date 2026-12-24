#include "tools/hwmeter/hwfold.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

enum { HWFOLD_HALF_BITS = 32 };

typedef struct hwfold_parts {
    hwline_column size;
    hwline_column ours;
    hwline_column others;
    hwline_column free;
} hwfold_parts;

static const hwfold_parts hwfold_dimensions[] = {
    {HWLINE_CPU_SIZE, HWLINE_CPU_OURS, HWLINE_CPU_OTHERS, HWLINE_CPU_FREE},
    {HWLINE_MEM_SIZE, HWLINE_MEM_OURS, HWLINE_MEM_OTHERS, HWLINE_MEM_FREE},
    {HWLINE_SWAP_SIZE, HWLINE_SWAP_OURS, HWLINE_SWAP_OTHERS, HWLINE_SWAP_FREE},
};

void hwfold_begin(hwfold *fold) {
    if (fold == NULL) {
        return;
    }
    memset(fold, 0, sizeof *fold);
    for (uint32_t index = 0; index < HWLINE_VALUES; index++) {
        fold->column[index].least = HWLINE_UNKNOWN;
        fold->column[index].most = HWLINE_UNKNOWN;
    }
}

static bool hwfold_same_machine(const hwfold *fold, const hwline *line) {
    return line->machine_len == fold->machine_len && memcmp(line->machine, fold->machine, fold->machine_len) == 0;
}

static bool hwfold_fits(const hwfold *fold, const hwline *line) {
    if (line->fold != HWLINE_FOLD_ONE || line->span_ms == 0u || line->span_ms > UINT32_MAX - fold->span_ms) {
        return false;
    }
    if (line->machine_len > HWLINE_MACHINE_MAX || (fold->seen > 0u && !hwfold_same_machine(fold, line))) {
        return false;
    }
    for (uint32_t index = 0; index < HWLINE_VALUES; index++) {
        if (line->value[index] < HWLINE_UNKNOWN) {
            return false;
        }
    }
    return true;
}

static void hwfold_add_weighted(hwfold_column *column, uint64_t value, uint64_t weight) {
    column->sum_high += (value >> HWFOLD_HALF_BITS) * weight;
    column->sum_low += (value & UINT32_MAX) * weight;
}

static bool hwfold_is_count(uint32_t index) {
    return index == HWLINE_LOST || index == HWLINE_BENT;
}

static void hwfold_add_value(hwfold_column *column, int64_t value, uint32_t span_ms) {
    if (value == HWLINE_UNKNOWN) {
        return;
    }
    hwfold_add_weighted(column, (uint64_t)value, span_ms);
    column->least = column->known_ms == 0u || value < column->least ? value : column->least;
    column->most = value > column->most ? value : column->most;
    column->known_ms += span_ms;
}

static void hwfold_add_count(hwfold_column *column, int64_t value) {
    int64_t before = column->most == HWLINE_UNKNOWN ? 0 : column->most;
    if (value != HWLINE_UNKNOWN) {
        column->most = value > INT64_MAX - before ? INT64_MAX : before + value;
        column->least = column->most;
    }
}

static void hwfold_add_values(hwfold *fold, const hwline *line) {
    for (uint32_t index = 0; index < HWLINE_VALUES; index++) {
        if (hwfold_is_count(index)) {
            hwfold_add_count(&fold->column[index], line->value[index]);
        } else {
            hwfold_add_value(&fold->column[index], line->value[index], line->span_ms);
        }
    }
}

bool hwfold_add(hwfold *fold, const hwline *line) {
    if (fold == NULL || line == NULL || !hwfold_fits(fold, line)) {
        return false;
    }
    fold->at_ms = line->at_ms;
    fold->span_ms += line->span_ms;
    fold->seen++;
    fold->machine_len = line->machine_len;
    memcpy(fold->machine, line->machine, sizeof fold->machine);
    hwfold_add_values(fold, line);
    return true;
}

static int64_t hwfold_mean(const hwfold_column *column) {
    uint64_t high = column->sum_high + (column->sum_low >> HWFOLD_HALF_BITS);
    uint64_t rest;
    if (column->known_ms == 0u) {
        return HWLINE_UNKNOWN;
    }
    rest = ((high % column->known_ms) << HWFOLD_HALF_BITS) | (column->sum_low & UINT32_MAX);
    return (int64_t)(((high / column->known_ms) << HWFOLD_HALF_BITS) + rest / column->known_ms);
}

static int64_t hwfold_value(const hwfold *fold, hwline_fold kind, uint32_t index) {
    const hwfold_column *column = &fold->column[index];
    if (kind == HWLINE_FOLD_MIN) {
        return column->least;
    }
    return kind == HWLINE_FOLD_MAX || hwfold_is_count(index) ? column->most : hwfold_mean(column);
}

static void hwfold_add_up(const hwfold *fold, const hwfold_parts *parts, hwline *out) {
    uint32_t known_ms = fold->column[parts->others].known_ms;
    int64_t left = out->value[parts->size] - out->value[parts->ours];
    bool same_seconds = known_ms > 0u && known_ms == fold->column[parts->size].known_ms
        && known_ms == fold->column[parts->ours].known_ms && known_ms == fold->column[parts->free].known_ms;
    if (same_seconds && left >= out->value[parts->free]) {
        out->value[parts->others] = left - out->value[parts->free];
    }
}

static void hwfold_put_head(const hwfold *fold, hwline_fold kind, hwline *out) {
    out->at_ms = fold->at_ms;
    out->span_ms = fold->span_ms;
    out->seen = fold->seen;
    out->fold = kind;
    out->machine_len = fold->machine_len;
    memcpy(out->machine, fold->machine, sizeof out->machine);
}

bool hwfold_line(const hwfold *fold, hwline_fold kind, hwline *out) {
    bool known = kind == HWLINE_FOLD_MEAN || kind == HWLINE_FOLD_MIN || kind == HWLINE_FOLD_MAX;
    if (fold == NULL || out == NULL || !known || fold->seen == 0u) {
        return false;
    }
    hwfold_put_head(fold, kind, out);
    for (uint32_t index = 0; index < HWLINE_VALUES; index++) {
        out->value[index] = hwfold_value(fold, kind, index);
    }
    if (kind == HWLINE_FOLD_MEAN) {
        for (uint32_t index = 0; index < sizeof hwfold_dimensions / sizeof hwfold_dimensions[0]; index++) {
            hwfold_add_up(fold, &hwfold_dimensions[index], out);
        }
    }
    return true;
}
