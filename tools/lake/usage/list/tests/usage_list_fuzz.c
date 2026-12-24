#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include "lib/base/core/buf.h"
#include "tools/lake/usage/list/usage_list.h"

enum { FUZZ_CAPACITY = 32, FUZZ_TEXT_BYTES = 65536, FUZZ_ROW_BYTES = 6 };

static const usage_list_kind fuzz_kind_rows[] = {{"rows", 1}, {"stream", 2}, {"claude", 1}};
static const usage_list_kinds fuzz_kinds = {fuzz_kind_rows, 3};

static usage_source fuzz_sources[FUZZ_CAPACITY];
static slotindex fuzz_index;
static usage_list fuzz_list = {fuzz_sources, &fuzz_index, FUZZ_CAPACITY, 0, 0};
static char fuzz_text[FUZZ_TEXT_BYTES];
static char fuzz_written[FUZZ_TEXT_BYTES];

static void expect(bool holds) {
    if (!holds) abort();
}

static void put_name(core_buf_t *line, core_str_t name) {
    core_buf_put_str(line, name.len == 0 ? core_str_from_cstr("-") : name);
    core_buf_put_char(line, '\t');
}

static void put_number(core_buf_t *line, uint64_t number) {
    core_buf_put_u64(line, number);
    core_buf_put_char(line, '\t');
}

static void put_source(core_buf_t *line, const usage_source *source) {
    expect(source->kind < fuzz_kinds.count);
    put_name(line, core_str_from_cstr(fuzz_kind_rows[source->kind].word));
    put_name(line, source->account);
    put_name(line, source->model);
    put_number(line, source->inode);
    put_number(line, source->size);
    put_number(line, (uint64_t)source->changed_us);
    core_buf_put_str(line, source->path);
    core_buf_put_char(line, '\n');
}

static void check_order(const usage_source *before, const usage_source *source) {
    uint32_t rank_before = fuzz_kind_rows[before->kind].rank;
    uint32_t rank = fuzz_kind_rows[source->kind].rank;
    expect(rank_before <= rank);
    if (rank_before == rank) expect(before->changed_us <= source->changed_us);
}

static void check_list(core_str_t text) {
    usage_list_rc result = usage_list_read(&fuzz_list, text, &fuzz_kinds);
    core_buf_t written;
    uint32_t index;
    uint32_t other;
    expect(core_buf_init(&written, fuzz_written, sizeof fuzz_written));
    expect(result == USAGE_LIST_OK || (fuzz_list.count == 0 && fuzz_list.line > 0));
    for (index = 0; index < fuzz_list.count; index++) {
        put_source(&written, &fuzz_sources[index]);
        for (other = 0; other < index; other++) {
            check_order(&fuzz_sources[other], &fuzz_sources[index]);
            expect(!core_str_eq(fuzz_sources[other].path, fuzz_sources[index].path));
        }
    }
    if (result == USAGE_LIST_OK) expect(core_buf_overflow(&written) || core_str_eq(core_buf_str(&written), text));
}

static core_str_t build_list(const uint8_t *data, size_t size) {
    core_buf_t text;
    size_t row;
    uint64_t changed = 0;
    expect(core_buf_init(&text, fuzz_text, sizeof fuzz_text));
    for (row = 0; row + FUZZ_ROW_BYTES <= size && row < 40 * FUZZ_ROW_BYTES; row += FUZZ_ROW_BYTES) {
        changed += data[row + 1] % 4u;
        core_buf_put_str(&text, core_str_from_cstr(row < size / 2 ? "rows\t-\t" : "stream\tlamp\t"));
        core_buf_put_str(&text, core_str_from_cstr(data[row] == 1 ? "\t" : "-\t"));
        put_number(&text, data[row + 2]);
        put_number(&text, data[row + 3]);
        put_number(&text, data[row] == 2 ? data[row + 1] : changed);
        core_buf_put_char(&text, '/');
        core_buf_put_u64(&text, row);
        if (data[row + 4] % 16u == 0) core_buf_put_char(&text, (char)data[row + 5]);
        if (data[row] != 3) core_buf_put_char(&text, '\n');
    }
    return core_buf_str(&text);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_str_t raw = {(const char *)data, size};
    check_list(raw);
    check_list(build_list(data, size));
    return 0;
}
