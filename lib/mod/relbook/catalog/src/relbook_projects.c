#include "lib/mod/relbook/catalog/src/relbook_inner.h"

static uint32_t project_place(const relbook_book *book, uint32_t project) {
    uint32_t place = 0;
    while (place < RELBOOK_PROJECTS && book->projects[place].project != project) place++;
    return place;
}

relbook_project *relbook_project_of(relbook_book *book, uint32_t project) {
    uint32_t place = project == 0u ? RELBOOK_PROJECTS : project_place(book, project);
    return place < RELBOOK_PROJECTS ? &book->projects[place] : NULL;
}

relbook_project *relbook_take_project(relbook_book *book, uint32_t project) {
    relbook_project *known = relbook_project_of(book, project);
    uint32_t place;
    if (known != NULL || project == 0u) return known;
    place = project_place(book, 0);
    if (place == RELBOOK_PROJECTS) return NULL;
    book->projects[place].project = project;
    return &book->projects[place];
}

bool relbook_project_room(const relbook_book *book, uint32_t project) {
    return project_place(book, project) < RELBOOK_PROJECTS || project_place(book, 0) < RELBOOK_PROJECTS;
}

uint64_t relbook_last(const relbook_book *book, uint32_t project) {
    uint32_t place = project_place(book, project);
    return place < RELBOOK_PROJECTS ? book->projects[place].last : 0u;
}
