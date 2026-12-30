#include <stdlib.h>
#include <string.h>

#include "tools/lake/tickets/laketickets.h"

enum { FUZZ_MOST = 16, FUZZ_TEXT_BYTES = 16384, FUZZ_JSON_BYTES = 65536 };

static const char *const fuzz_items[] = {
    "{\"number\":1,\"state\":\"OPEN\",\"title\":\"t\",\"body\":\"## Goal\\na\\n## Done when\\n- [ ] b\\n\",\"author\":{\"login\":\"rosa\"}}",
    "{\"number\":2,\"state\":\"OPEN\",\"title\":\"t\",\"body\":\"## Goal\\na\\n## Done when\\n- [ ] b\\n"
    "## Order\\n- after #1\\n\",\"author\":{\"login\":\"rosa\"}}",
    "{\"number\":3,\"state\":\"OPEN\",\"title\":\"t\",\"body\":\"## Goal\\na\\n## Done when\\n- [ ] b\\n"
    "## Order\\n- after #2\\n\",\"author\":{\"login\":\"rosa\"}}",
    "{\"number\":4,\"state\":\"OPEN\",\"title\":\"t\",\"body\":\"## Goal\\na\\n## Done when\\n- [ ] b\\n"
    "## Order\\n- after #3\\n\",\"author\":{\"login\":\"rosa\"}}",
    "{\"number\":5,\"state\":\"OPEN\",\"title\":\"t\",\"body\":\"## Goal\\na\\n## Done when\\n- [ ] b\\n"
    "## Order\\n- after #4\\n\",\"author\":{\"login\":\"rosa\"}}",
    "{\"number\":6,\"state\":\"OPEN\",\"title\":\"t\",\"body\":\"## Goal\\na\\n## Done when\\n- [ ] b\\n"
    "## Order\\n- after #5\\n\",\"author\":{\"login\":\"rosa\"}}",
    "{\"number\":1,\"state\":\"OPEN\",\"title\":\"t\",\"body\":\"## Goal\\na\\n## Done when\\n- [ ] b\\n"
    "## Order\\n- after #2\\n\",\"author\":{\"login\":\"rosa\"}}",
    "{\"number\":2,\"state\":\"OPEN\",\"title\":\"t\",\"body\":\"## Goal\\na\\n## Done when\\n- [ ] b\\n"
    "## Order\\n- after #3, #1\\n\",\"author\":{\"login\":\"rosa\"}}",
    "{\"number\":3,\"state\":\"OPEN\",\"title\":\"t\",\"body\":\"## Goal\\na\\n## Done when\\n- [ ] b\\n"
    "## Order\\n- after #1\\n\",\"author\":{\"login\":\"rosa\"}}",
    "{\"number\":4,\"state\":\"OPEN\",\"title\":\"t\",\"body\":\"## Goal\\na\\n## Done when\\n- [ ] b\\n"
    "## Order\\n- after #4\\n\",\"author\":{\"login\":\"rosa\"}}",
    "{\"number\":1,\"state\":\"CLOSED\",\"title\":\"t\",\"body\":\"\",\"author\":{\"login\":\"rosa\"}}",
    "{\"number\":2,\"state\":\"CLOSED\",\"title\":\"t\",\"body\":\"\",\"author\":{\"login\":\"rosa\"}}",
    "{\"number\":3,\"state\":\"CLOSED\",\"title\":\"t\",\"body\":\"\",\"author\":{\"login\":\"rosa\"}}",
    "{\"number\":4,\"state\":\"OPEN\",\"title\":\"t\",\"body\":\"## Goal\\na\\n## Done when\\n- [ ] b\\nPart of #1.\\n\",\"author\":{\"login\":\"rosa\"}}",
    "{\"number\":5,\"state\":\"OPEN\",\"title\":\"Epic: e\",\"body\":\"## Goal\\na\\n## Parts\\n- [ ] #4\\n- [ ] #6\\n\",\"author\":{\"login\":\"rosa\"}}",
    "{\"number\":6,\"state\":\"OPEN\",\"title\":\"t\",\"body\":\"## Goal\\na\\n## Done when\\n- [ ] b\\nPart of #5.\\n\",\"author\":{\"login\":\"rosa\"}}",
    "{\"number\":1,\"state\":\"OPEN\",\"title\":\"t\",\"body\":\"## Goal\\na\\n## Done when\\n- [ ] b\\n"
    "## Order\\n- after demo/birch#1\\n\",\"author\":{\"login\":\"rosa\"}}",
    "{\"number\":2,\"state\":\"OPEN\",\"title\":\"t\",\"body\":\"words\",\"author\":{\"login\":\"stranger\"}}",
    "{\"number\":3,\"state\":\"OPEN\",\"title\":\"t\",\"body\":null,\"author\":null}",
    "{\"number\":4,\"state\":\"OPEN\",\"title\":\"t\",\"body\":\"## Goal\\na\\n## Done when\\n- [ ] b\\nPart of #9.\\n\",\"author\":{}}",
    "5",
    "{}",
    "{\"number\":0,\"state\":\"OPEN\",\"title\":\"t\",\"body\":\"\",\"author\":{\"login\":\"rosa\"}}",
    "{\"number\":5,\"state\":\"MERGED\",\"title\":\"t\",\"body\":\"\",\"author\":{\"login\":\"rosa\"}}",
};

enum { FUZZ_ITEM_COUNT = sizeof fuzz_items / sizeof fuzz_items[0] };

typedef struct fuzz_slice {
    const uint8_t *data;
    size_t size;
    size_t pos;
    size_t step;
} fuzz_slice;

static laketickets_book fuzz_left;
static laketickets_book fuzz_right;
static char fuzz_text_left[FUZZ_TEXT_BYTES];
static char fuzz_text_right[FUZZ_TEXT_BYTES];
static char fuzz_json_left[FUZZ_JSON_BYTES];
static char fuzz_json_right[FUZZ_JSON_BYTES];
static char fuzz_line[LAKETICKETS_LINE_BYTES];

static void expect(bool holds) {
    if (!holds) abort();
}

static size_t fuzz_read(void *context, char *place, size_t room) {
    fuzz_slice *slice = (fuzz_slice *)context;
    size_t left = slice->size - slice->pos;
    size_t take = left < room ? left : room;
    if (take > slice->step) take = slice->step;
    if (take > 0) memcpy(place, slice->data + slice->pos, take);
    slice->pos += take;
    return take;
}

static void start_book(laketickets_book *book) {
    laketickets_project amber = {core_str_from_cstr("amber"), core_str_from_cstr("demo/amber"), 0, false};
    laketickets_project birch = {core_str_from_cstr("birch"), core_str_from_cstr("demo/birch"), 1, true};
    uint32_t line = 0;
    laketickets_start(book);
    expect(laketickets_add_project(book, &amber));
    expect(laketickets_add_project(book, &birch));
    expect(laketickets_add_members(book, core_str_from_cstr("rosa\n"), &line));
}

static bool waits_for_row(const laketickets_book *book, uint32_t from_row, uint32_t target_row) {
    const laketickets_row *row = &book->rows[from_row];
    for (uint32_t index = 0; index < row->tie_count; index++) {
        const laketickets_tie *tie = &book->ties[row->first_tie + index];
        if (!tie->is_child && tie->row == target_row) return true;
    }
    return false;
}

static bool has_cycle_from(const laketickets_book *book, uint32_t start) {
    uint32_t stack[FUZZ_MOST];
    uint32_t seen[FUZZ_MOST] = {0};
    uint32_t top = 1;
    stack[0] = start;
    while (top > 0) {
        uint32_t current = stack[--top];
        const laketickets_row *row = &book->rows[current];
        for (uint32_t index = 0; index < row->tie_count; index++) {
            const laketickets_tie *tie = &book->ties[row->first_tie + index];
            if (tie->is_child || tie->row == UINT32_MAX) continue;
            if (tie->row == start) return true;
            if (seen[tie->row] != 0 || top >= FUZZ_MOST) continue;
            seen[tie->row] = 1;
            stack[top++] = tie->row;
        }
    }
    return false;
}

static void check_rings(const laketickets_book *book) {
    for (uint32_t index = 0; index < book->row_count; index++) {
        const laketickets_row *row = &book->rows[index];
        bool cycle = has_cycle_from(book, index);
        expect(((row->look & LAKETICKETS_RING) != 0) == cycle);
        if (!cycle) continue;
        expect(row->ring_length >= 1 && row->ring_length <= book->row_count);
        for (uint32_t step = 0; step + 1 < row->ring_length; step++) {
            expect(waits_for_row(book, row->ring[step], row->ring[step + 1]));
        }
        expect(waits_for_row(book, row->ring[row->ring_length - 1], row->ring[0]));
    }
}

static size_t dump_book(const laketickets_book *book, char *target, size_t room) {
    core_buf_t out;
    core_buf_t line;
    expect(core_buf_init(&out, target, room));
    for (uint32_t index = 0; index < book->row_count; index++) {
        expect(core_buf_init(&line, fuzz_line, sizeof fuzz_line));
        expect(laketickets_put_json(book, index, &line));
        core_buf_put_str(&out, core_buf_str(&line));
    }
    expect(!core_buf_overflow(&out));
    return core_buf_len(&out);
}

static uint32_t build_list(const uint8_t *data, size_t size, bool reverse, char *target) {
    core_buf_t out;
    uint32_t open_count = 0;
    size_t count = size > FUZZ_MOST ? FUZZ_MOST : size;
    expect(core_buf_init(&out, target, FUZZ_TEXT_BYTES));
    core_buf_put_char(&out, '[');
    for (size_t index = 0; index < count; index++) {
        size_t slot = reverse ? count - 1 - index : index;
        uint32_t pick = data[slot] % FUZZ_ITEM_COUNT;
        if (index > 0) core_buf_put_char(&out, ',');
        core_buf_put_str(&out, core_str_from_cstr(fuzz_items[pick]));
        if (pick < 10 || pick > 12) open_count++;
    }
    core_buf_put_char(&out, ']');
    expect(!core_buf_overflow(&out));
    return open_count;
}

static void fuzz_pair(const uint8_t *data, size_t size, size_t step) {
    uint32_t expected_rows = build_list(data, size, false, fuzz_text_left);
    (void)build_list(data, size, true, fuzz_text_right);
    fuzz_slice left_slice = {(const uint8_t *)fuzz_text_left, strlen(fuzz_text_left), 0, step};
    fuzz_slice right_slice = {(const uint8_t *)fuzz_text_right, strlen(fuzz_text_right), 0, 7};
    laketickets_source left_source = {fuzz_read, &left_slice};
    laketickets_source right_source = {fuzz_read, &right_slice};
    start_book(&fuzz_left);
    start_book(&fuzz_right);
    expect(laketickets_read(&fuzz_left, 0, &left_source) == LAKETICKETS_DONE);
    expect(laketickets_read(&fuzz_right, 0, &right_source) == LAKETICKETS_DONE);
    laketickets_finish(&fuzz_left);
    laketickets_finish(&fuzz_right);
    expect(fuzz_left.row_count == expected_rows && fuzz_right.row_count == expected_rows);
    size_t len_left = dump_book(&fuzz_left, fuzz_json_left, sizeof fuzz_json_left);
    size_t len_right = dump_book(&fuzz_right, fuzz_json_right, sizeof fuzz_json_right);
    expect(len_left == len_right && memcmp(fuzz_json_left, fuzz_json_right, len_left) == 0);
    check_rings(&fuzz_left);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t step;
    if (size < 2) return 0;
    step = (data[0] % 64) + 1;
    if ((data[0] & 1) != 0) {
        fuzz_slice slice = {data + 1, size - 1, 0, step};
        laketickets_source source = {fuzz_read, &slice};
        start_book(&fuzz_left);
        (void)laketickets_read(&fuzz_left, 0, &source);
        expect(fuzz_left.counts[0].listed == fuzz_left.counts[0].closed + fuzz_left.counts[0].rows);
        return 0;
    }
    fuzz_pair(data + 1, size - 1, step);
    return 0;
}
