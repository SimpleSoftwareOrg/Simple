#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/drv/figurefile/figurefile.h"

enum { FUZZ_ROOM = FIGUREFILE_BYTES + 1 };

typedef struct fuzz_walk {
    size_t start;
    size_t end;
    uint32_t number;
    uint32_t columns;
} fuzz_walk;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static char text[FUZZ_ROOM];
static char again[FUZZ_ROOM];
static size_t length;
static figurefile_table table;

static void require(bool holds) {
    if (!holds) abort();
}

static void fill(const uint8_t *data, size_t size) {
    uint32_t times = size == 0 ? 0 : data[0] + 1u;
    length = 0;
    for (uint32_t turn = 0; turn < times; turn++) {
        for (size_t place = 1; place < size && length < sizeof text; place++) memcpy(&text[length++], &data[place], 1);
    }
}

static uint32_t tabs(const fuzz_walk *walk) {
    uint32_t count = 0;
    for (size_t place = walk->start; place < walk->end; place++) count += text[place] == '\t' ? 1u : 0u;
    return count;
}

static bool forbidden(const fuzz_walk *walk) {
    for (size_t place = walk->start; place < walk->end; place++) {
        uint8_t byte;
        memcpy(&byte, &text[place], 1);
        if (byte != '\t' && (byte < 0x20u || byte == 0x7fu)) return true;
    }
    return false;
}

static size_t cell_end(const fuzz_walk *walk, size_t start) {
    size_t place = start;
    while (place < walk->end && text[place] != '\t') place++;
    return place;
}

static bool names_differ(const fuzz_walk *walk) {
    for (size_t left = walk->start; left <= walk->end; left = cell_end(walk, left) + 1u) {
        size_t bytes = cell_end(walk, left) - left;
        if (bytes == 0) return false;
        for (size_t right = left + bytes + 1u; right <= walk->end; right = cell_end(walk, right) + 1u) {
            if (cell_end(walk, right) - right == bytes && memcmp(&text[left], &text[right], bytes) == 0) return false;
        }
    }
    return true;
}

static figurefile_refusal judge(fuzz_walk *walk) {
    if (walk->number > 257u) return FIGUREFILE_MANY_ROWS;
    if (walk->end - walk->start > 4096u) return FIGUREFILE_LONG_LINE;
    if (forbidden(walk)) return FIGUREFILE_BAD_BYTE;
    if (walk->number > 1u) return tabs(walk) + 1u == walk->columns ? FIGUREFILE_FINE : FIGUREFILE_OTHER_COLUMNS;
    walk->columns = tabs(walk) + 1u;
    if (walk->columns > 32u) return FIGUREFILE_MANY_COLUMNS;
    return names_differ(walk) ? FIGUREFILE_FINE : FIGUREFILE_BAD_HEAD;
}

static figurefile_fault expected(uint32_t *columns, uint32_t *rows) {
    fuzz_walk walk = {0};
    for (size_t place = 0; place < length; place++) {
        figurefile_refusal refusal;
        if (text[place] != '\n') continue;
        walk.end = place;
        walk.number++;
        refusal = judge(&walk);
        if (refusal != FIGUREFILE_FINE) return (figurefile_fault){.refusal = refusal, .line = walk.number};
        walk.start = place + 1u;
    }
    *columns = walk.columns;
    *rows = walk.number - 1u;
    return (figurefile_fault){.refusal = FIGUREFILE_FINE, .line = 0};
}

static figurefile_fault expected_whole(uint32_t *columns, uint32_t *rows) {
    uint32_t ends = 1;
    if (length > 65536u) return (figurefile_fault){.refusal = FIGUREFILE_TOO_BIG, .line = 0};
    if (length == 0) return (figurefile_fault){.refusal = FIGUREFILE_NO_HEAD, .line = 1};
    if (text[length - 1u] == '\n') return expected(columns, rows);
    for (size_t place = 0; place < length; place++) ends += text[place] == '\n' ? 1u : 0u;
    return (figurefile_fault){.refusal = FIGUREFILE_HALF_LINE, .line = ends};
}

static void check_cells(void) {
    size_t used = table.line[0].len + 1u;
    memcpy(again, text, used);
    for (uint32_t row = 0; row < table.rows; row++) {
        for (uint32_t column = 0; column < table.columns; column++) {
            core_str_t cell = figurefile_cell(&table, row, column);
            require(cell.ptr != NULL && cell.len < sizeof again - used);
            memcpy(again + used, cell.ptr, cell.len);
            used += cell.len;
            again[used++] = column + 1u == table.columns ? '\n' : '\t';
        }
    }
    require(used == length && memcmp(again, text, length) == 0);
    require(figurefile_cell(&table, table.rows, 0).ptr == NULL && figurefile_cell(&table, 0, table.columns).ptr == NULL);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    uint32_t columns = 0;
    uint32_t rows = 0;
    figurefile_fault wanted;
    figurefile_fault got;
    fill(data, size);
    wanted = expected_whole(&columns, &rows);
    got = figurefile_read((core_str_t){.ptr = text, .len = length}, &table);
    require(got.refusal == wanted.refusal && got.line == wanted.line);
    require(table.columns == columns && table.rows == rows);
    if (got.refusal == FIGUREFILE_FINE) check_cells();
    return 0;
}
