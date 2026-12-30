#include "systems/factory_work/shared/factory_projects/src/factory_projects_glue.h"

void factory_projects_book_on_set(project_book *book, const ev_head *head, const project_set *event, ev_bytes tail) {
    project_book_on_set(book, head, event, tail);
}

void factory_projects_book_on_held(project_book *book, const ev_head *head, const project_held *event, ev_bytes tail) {
    project_book_on_held(book, head, event, tail);
}
