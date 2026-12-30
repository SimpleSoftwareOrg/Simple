#include "lib/mod/project/catalog/project_book.h"
#include "lib/mod/project/catalog/src/project_inner.h"

static char small_letter(char letter) {
    static const char large[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ";
    static const char small[] = "abcdefghijklmnopqrstuvwxyz";
    for (size_t index = 0; index + 1u < sizeof large; index++) {
        if (large[index] == letter) return small[index];
    }
    return letter;
}

bool project_same_word(core_str_t first, core_str_t second) {
    if (first.len != second.len) return false;
    for (size_t index = 0; index < first.len; index++) {
        if (small_letter(first.ptr[index]) != small_letter(second.ptr[index])) return false;
    }
    return true;
}

uint32_t project_count(const project_book *book) {
    return book->count < PROJECT_MOST ? book->count : PROJECT_MOST;
}

project_texts project_texts_of(const project_row *row) {
    return (project_texts){.name = {row->name, row->facts.name_bytes},
                           .repository = {row->repository, row->facts.repository_bytes},
                           .branch = {row->branch, row->facts.branch_bytes},
                           .label = {row->label, row->facts.label_bytes}};
}

const project_row *project_find(const project_book *book, uint32_t project) {
    uint32_t count = project_count(book);
    for (uint32_t index = 0; index < count; index++) {
        if (book->rows[index].facts.project == project) return &book->rows[index];
    }
    return NULL;
}

const project_row *project_named(const project_book *book, core_str_t name) {
    uint32_t count = project_count(book);
    for (uint32_t index = 0; index < count; index++) {
        const project_row *row = &book->rows[index];
        if (row->facts.state == PROJECT_OPEN && project_same_word(project_texts_of(row).name, name)) return row;
    }
    return NULL;
}

const project_hold *project_hold_of(const project_row *row, uint8_t holder) {
    if (row == NULL || holder < PROJECT_BY_PERSON || holder > PROJECT_HOLDERS) return NULL;
    return row->holds[holder - 1u].held != 0u ? &row->holds[holder - 1u] : NULL;
}

bool project_is_held(const project_row *row) {
    for (uint8_t holder = PROJECT_BY_PERSON; holder <= PROJECT_HOLDERS; holder++) {
        if (project_hold_of(row, holder) != NULL) return true;
    }
    return false;
}

bool project_may_start(const project_row *row) {
    return row != NULL && row->facts.state == PROJECT_OPEN && !project_is_held(row);
}

bool project_stops_runs(const project_row *row) {
    for (uint8_t holder = PROJECT_BY_PERSON; holder <= PROJECT_HOLDERS; holder++) {
        const project_hold *hold = project_hold_of(row, holder);
        if (hold != NULL && hold->runs == PROJECT_RUNS_STOP) return true;
    }
    return false;
}
