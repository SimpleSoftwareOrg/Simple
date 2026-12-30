#include <stddef.h>
#include <string.h>

#include "lib/mod/landing/hands/src/hands_part.h"

const hands_order *hands_find(const hands_desk *desk, uint64_t order) {
    for (uint32_t index = 0; index < HANDS_ORDERS && order != 0; index++) {
        if (desk->orders[index].order == order) return &desk->orders[index];
    }
    return NULL;
}

hands_order *hands_row(hands_desk *desk, uint64_t order) {
    for (uint32_t index = 0; index < HANDS_ORDERS && order != 0; index++) {
        if (desk->orders[index].order == order) return &desk->orders[index];
    }
    return NULL;
}

hands_order *hands_row_of_run(hands_desk *desk, uint64_t run_id) {
    for (uint32_t index = 0; index < HANDS_ORDERS && run_id != 0; index++) {
        hands_order *row = &desk->orders[index];
        if (row->state == HANDS_RUNS && row->run_id == run_id) return row;
    }
    return NULL;
}

uint32_t hands_fits_on_the_way(const hands_desk *desk) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < HANDS_ORDERS; index++) {
        if (desk->orders[index].form == HANDS_FIT) count++;
    }
    return count;
}

hands_change *hands_change_row(hands_book *book, uint32_t change) {
    for (uint32_t index = 0; index < HANDS_CHANGES && change != 0; index++) {
        if (book->changes[index].change == change) return &book->changes[index];
    }
    return NULL;
}

const hands_change *hands_change_of(const hands_book *book, uint32_t change) {
    for (uint32_t index = 0; index < HANDS_CHANGES && change != 0; index++) {
        if (book->changes[index].change == change) return &book->changes[index];
    }
    return NULL;
}

const hands_question *hands_question_of(const hands_book *book, uint32_t build) {
    for (uint32_t index = 0; index < HANDS_QUESTIONS && build != 0; index++) {
        if (book->questions[index].build == build) return &book->questions[index];
    }
    return NULL;
}

uint32_t hands_project_of_rows(const hands_book *book, const landing_fit_wanted *event, ev_bytes tail) {
    uint32_t project = 0;
    landing_fit_row row;
    if (tail.len != event->changes * sizeof row) return 0;
    for (uint32_t place = 0; place < tail.len; place += sizeof row) {
        memcpy(&row, tail.bytes + place, sizeof row);
        const hands_change *found = hands_change_of(book, row.change);
        if (found == NULL || (project != 0 && found->project != project)) return 0;
        project = found->project;
    }
    return project;
}

const hands_project *hands_settings(const ev_view *view, uint32_t project) {
    const hands_projects *projects = hands_read_projects(view);
    for (uint32_t index = 0; index < HANDS_PROJECTS && projects != NULL && project != 0; index++) {
        if (projects->rows[index].project == project) return &projects->rows[index];
    }
    return NULL;
}
