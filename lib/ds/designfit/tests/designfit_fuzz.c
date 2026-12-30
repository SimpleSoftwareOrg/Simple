#include <stdlib.h>
#include <string.h>

#include "lib/ds/designfit/tests/designfit_kit.h"

enum { FUZZ_ROW = 4, FUZZ_WAYS = 4 };

static kit_tree fuzz_tree;
static kit_tree fuzz_turned;
static designfit_room fuzz_room;
static designfit_report fuzz_first;
static designfit_report fuzz_second;
static designfit_changes fuzz_changes;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static uint32_t part_of(uint8_t byte, uint32_t parts) {
    return byte % (parts + 1u) == parts ? DESIGNFIT_NONE : byte % (parts + 1u);
}

static void add_row(const uint8_t *row) {
    uint32_t parts = fuzz_tree.part_count;
    uint32_t part = row[1] % parts;
    if (row[0] % FUZZ_WAYS == DESIGNFIT_RECORDED + 1) {
        if (fuzz_tree.give_count <= DESIGNFIT_LINES) kit_add_give(&fuzz_tree, part, row[2] % 64u, row[3] % 64u);
        return;
    }
    if (fuzz_tree.line_count > DESIGNFIT_LINES) return;
    designfit_way way = (designfit_way)(row[0] % FUZZ_WAYS);
    kit_add_line(&fuzz_tree, (kit_row){part, row[2], way, way == DESIGNFIT_RECORDED ? DESIGNFIT_NONE : part_of(row[3], parts)});
    fuzz_tree.lines[fuzz_tree.line_count - 1u].layout = row[0] / 64u;
}

static size_t make_tree(const uint8_t *data, size_t size) {
    uint32_t parts = 1u + data[0] % (DESIGNFIT_PARTS + 1u);
    size_t used = 1;
    kit_sound(&fuzz_tree);
    if (data[0] >= 250) return used;
    memset(&fuzz_tree, 0, sizeof fuzz_tree);
    for (; fuzz_tree.part_count < parts && used < size; used++) {
        uint8_t byte = data[used];
        uint32_t parent = byte < 200 && fuzz_tree.part_count > 0 ? byte % fuzz_tree.part_count : part_of(byte, parts);
        kit_add_part(&fuzz_tree, parent, (byte & 1u) != 0u, (byte & 2u) != 0u);
    }
    return used;
}

static void turn(void) {
    fuzz_turned = fuzz_tree;
    for (uint32_t place = 0; place < fuzz_tree.line_count; place++) {
        fuzz_turned.lines[place] = fuzz_tree.lines[fuzz_tree.line_count - 1u - place];
    }
    for (uint32_t place = 0; place < fuzz_tree.give_count; place++) {
        fuzz_turned.gives[place] = fuzz_tree.gives[fuzz_tree.give_count - 1u - place];
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size == 0) return 0;
    size_t used = make_tree(data, size);
    for (; fuzz_tree.part_count > 0 && used + FUZZ_ROW <= size; used += FUZZ_ROW) add_row(data + used);
    turn();
    memset(&fuzz_first, 0, sizeof fuzz_first);
    memset(&fuzz_second, 0, sizeof fuzz_second);
    designfit_tree tree = designfit_kit_view(&fuzz_tree);
    designfit_tree turned = designfit_kit_view(&fuzz_turned);
    bool checked = designfit_check(&tree, &fuzz_room, &fuzz_first);
    require(designfit_check(&turned, &fuzz_room, &fuzz_second) == checked);
    require(memcmp(&fuzz_first, &fuzz_second, sizeof fuzz_first) == 0);
    require(designfit_changed(&tree, &turned, &fuzz_changes) == checked && fuzz_changes.count == 0);
    return 0;
}
