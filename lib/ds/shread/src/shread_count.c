#include <string.h>

#include "lib/ds/shread/src/shread_internal.h"

enum { LINES = 0, WORDS, BYTES, KINDS, ALL_KINDS = (1 << KINDS) - 1, WIDTH_OF_UNKNOWN = 7, HARD_SPACE = 0xA0 };

static bool is_single(unsigned kinds) {
    return (kinds & (kinds - 1u)) == 0;
}

static void end_measure(shread_run *run) {
    shread_counts *counts = &run->counts;
    size_t wide = shread_width(counts->sizes);
    if (wide > counts->width) counts->width = wide;
    if (run->operands.given == 1 && is_single(run->flags)) counts->width = 1;
    counts->measured = true;
    run->operands = (shread_operands){.index = 1};
}

static void measure(shread_run *run) {
    shread_counts *counts = &run->counts;
    if (run->flags == 0) run->flags = ALL_KINDS;
    if (!shread_next(run, "-")) {
        end_measure(run);
        return;
    }
    if (shread_is(run->name, "-") && run->call.input_is_file) {
        counts->sizes += run->call.input.len;
    } else if (shread_is(run->name, "-")) {
        counts->width = WIDTH_OF_UNKNOWN;
    } else if (shread_resolve(run, run->name, true, &run->spot) == SHREAD_FOUND) {
        if (shread_is_folder(run->spot.row)) counts->width = WIDTH_OF_UNKNOWN;
        if (!shread_is_folder(run->spot.row)) counts->sizes += run->spot.row->size;
    }
}

static void put_counts(shread_run *run, const uint64_t kinds[KINDS]) {
    const char *before = "";
    for (size_t kind = 0; kind < KINDS; kind++) {
        if ((run->flags & (1u << kind)) == 0) continue;
        shread_put_word(run, before);
        shread_put_number(run, kinds[kind], run->counts.width);
        before = " ";
    }
}

enum { FILES_WITH_TOTAL = 2 };

static void end_all(shread_run *run) {
    run->finished = true;
    if (run->operands.given < FILES_WITH_TOTAL) return;
    put_counts(run, run->counts.total);
    shread_put_word(run, " total\n");
}

static void open_count(shread_run *run) {
    shread_counts *counts = &run->counts;
    shread_found found = SHREAD_FOUND;
    if (!shread_next(run, "-")) {
        end_all(run);
        return;
    }
    memset(counts->now, 0, sizeof counts->now);
    counts->in_word = false;
    found = shread_open(run);
    if (found == SHREAD_FOUND) return;
    shread_say(run, ": ", ": ", found);
    if (found != SHREAD_IS_FOLDER) return;
    run->source = (core_str_t){0};
    run->open = true;
}

static bool is_space(uint8_t byte) {
    return byte == ' ' || byte == HARD_SPACE || (byte >= '\t' && byte <= '\r');
}

static void count_piece(shread_run *run, core_str_t piece) {
    shread_counts *counts = &run->counts;
    for (size_t index = 0; index < piece.len; index++) {
        bool in_word = !is_space(shread_byte(piece, index));
        counts->now[LINES] += piece.ptr[index] == '\n' ? 1u : 0u;
        counts->now[WORDS] += in_word && !counts->in_word ? 1u : 0u;
        counts->in_word = in_word;
    }
    counts->now[BYTES] += piece.len;
    shread_spend(run, piece.len);
    shread_advance(run, piece.len);
}

static void put_row(shread_run *run) {
    shread_counts *counts = &run->counts;
    for (size_t kind = 0; kind < KINDS; kind++) counts->total[kind] += counts->now[kind];
    put_counts(run, counts->now);
    if (!run->bare) {
        shread_put_word(run, " ");
        shread_put(run, run->name);
    }
    shread_put_word(run, "\n");
    run->open = false;
}

void shread_count_step(shread_run *run) {
    if (!run->counts.measured) {
        measure(run);
    } else if (!run->open) {
        open_count(run);
    } else if (run->source.len != 0) {
        count_piece(run, shread_share(run, run->source));
    } else {
        put_row(run);
    }
}
