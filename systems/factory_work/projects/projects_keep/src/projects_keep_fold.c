#include "systems/factory_work/projects/projects_keep/src/projects_keep_glue.h"

void projects_keep_book_on_set(project_book *book, const ev_head *head, const project_set *event, ev_bytes tail) {
    project_book_on_set(book, head, event, tail);
}

void projects_keep_book_on_held(project_book *book, const ev_head *head, const project_held *event, ev_bytes tail) {
    project_book_on_held(book, head, event, tail);
}
