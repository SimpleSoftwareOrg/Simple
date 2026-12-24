#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/ds/faultbook/faultbook.h"
#include "lib/ds/faultbook/src/faultbook_internal.h"

static uint32_t index_of(const faultbook *book, uint64_t kind) {
    uint32_t index = 0;
    while (index < book->kind_count && book->kinds[index].kind != kind) index++;
    return index;
}

const faultbook_kind *faultbook_find_kind(const faultbook *book, uint64_t kind) {
    uint32_t index = index_of(book, kind);
    return index == book->kind_count ? NULL : &book->kinds[index];
}

static bool names_a_tree(const faultbook_fact *fact) {
    uint32_t bits = 0;
    for (uint32_t index = 0; index < FAULTBOOK_TREE_BYTES; index++) bits |= fact->tree[index];
    return bits != 0;
}

static void take_origin(faultbook_fault *row, const faultbook_fact *fact) {
    if (fact->writer != 0) row->writer = fact->writer;
    if (names_a_tree(fact)) memcpy(row->tree, fact->tree, sizeof row->tree);
}

static faultbook_rc count_fault(faultbook_kind *kind, const faultbook_fault *row) {
    bool asks = kind->faults != 0 && kind->state != FAULTBOOK_SWEEP_WANTED;
    if (asks) {
        kind->sweep = (faultbook_sweep){{kind->last_fault, row->fault}, {kind->last_writer, row->writer}};
        kind->state = FAULTBOOK_SWEEP_WANTED;
    }
    kind->faults++;
    kind->last_fault = row->fault;
    kind->last_writer = row->writer;
    return asks ? FAULTBOOK_ASKS_FOR_A_SWEEP : FAULTBOOK_YES;
}

faultbook_rc faultbook_name_kind(faultbook *book, const faultbook_fact *fact) {
    faultbook_fault *row = faultbook_row(book, fact->fault);
    uint32_t index = index_of(book, fact->kind);
    if (row == NULL) return FAULTBOOK_NO_SUCH_FAULT;
    if (row->kind != 0) return FAULTBOOK_KIND_KNOWN;
    if (fact->kind == 0) return FAULTBOOK_INCOMPLETE;
    if (index == FAULTBOOK_KINDS) return FAULTBOOK_KINDS_FULL;
    if (index == book->kind_count) {
        book->kinds[index] = (faultbook_kind){.kind = fact->kind};
        book->kind_count++;
    }
    row->kind = fact->kind;
    take_origin(row, fact);
    return count_fault(&book->kinds[index], row);
}

faultbook_rc faultbook_finish_sweep(faultbook *book, const faultbook_fact *fact) {
    uint32_t index = index_of(book, fact->kind);
    if (index == book->kind_count || book->kinds[index].state != FAULTBOOK_SWEEP_WANTED) return FAULTBOOK_NO_SWEEP_WANTED;
    book->kinds[index].state = FAULTBOOK_SWEPT;
    return FAULTBOOK_YES;
}
