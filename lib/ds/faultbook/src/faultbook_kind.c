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

bool faultbook_counts_for(const faultbook_fault *row, uint64_t kind) {
    return row->kind == kind && row->how != FAULTBOOK_AS_DOUBLE && row->how != FAULTBOOK_AS_NONE;
}

faultbook_member faultbook_member_of(const faultbook_fault *row) {
    faultbook_member member = {.fault = row->fault, .writer = row->writer, .item = row->item};
    member.project = row->project;
    member.joined = row->joined;
    return member;
}

faultbook_member faultbook_first_of(const faultbook *book, uint64_t kind) {
    const faultbook_kind *known = faultbook_find_kind(book, kind);
    faultbook_member first = known == NULL ? (faultbook_member){0} : known->gone;
    for (uint32_t index = 0; index < book->count; index++) {
        const faultbook_fault *row = &book->faults[index];
        if (faultbook_counts_for(row, kind) && (first.fault == 0 || row->joined < first.joined)) first = faultbook_member_of(row);
    }
    return first;
}

void faultbook_leave_kind(faultbook *book, const faultbook_fault *row) {
    if (row->kind != 0) book->kinds[index_of(book, row->kind)].faults--;
}

void faultbook_leave_book(faultbook *book, const faultbook_fault *row) {
    faultbook_kind *kind;
    if (row->how != FAULTBOOK_BY_CONTROL) return;
    kind = &book->kinds[index_of(book, row->kind)];
    if (kind->gone.fault == 0 || row->joined < kind->gone.joined) kind->gone = faultbook_member_of(row);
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

static void join(faultbook *book, faultbook_fault *row, uint64_t kind) {
    uint32_t index = index_of(book, kind);
    faultbook_leave_kind(book, row);
    if (index == book->kind_count) {
        book->kinds[index] = (faultbook_kind){.kind = kind};
        book->kind_count++;
    }
    book->kinds[index].faults++;
    book->joinings++;
    row->joined = book->joinings;
    row->kind = kind;
}

faultbook_rc faultbook_name_kind(faultbook *book, const faultbook_fact *fact) {
    faultbook_fault *row = faultbook_row(book, fact->fault);
    faultbook_rc rc = faultbook_must_be_held(row);
    bool other;
    if (rc != FAULTBOOK_YES) return rc;
    if (fact->kind == 0) return FAULTBOOK_INCOMPLETE;
    if (index_of(book, fact->kind) == FAULTBOOK_KINDS) return FAULTBOOK_KINDS_FULL;
    other = row->kind != fact->kind;
    if (other && !faultbook_has_room_to_sweep(book, row, fact->kind)) return FAULTBOOK_SWEEPS_FULL;
    if (other) join(book, row, fact->kind);
    take_origin(row, fact);
    return other ? faultbook_want_sweeps(book, row) : FAULTBOOK_YES;
}
