#include <string.h>

#include "apps/factory/loop/work/src/loopwork_parts.h"

static bool loopwork_keep_neighbour(loopwork *work, const loopbook_ticket *ticket, bool has_patch, core_str_t text) {
    char *copy;
    if (text.len == 0) return true;
    copy = core_arena_alloc(&work->large, text.len, 1);
    if (copy == NULL) return loopwork_fail(work, "too much is under way", (core_str_t){NULL, 0});
    memcpy(copy, text.ptr, text.len);
    work->neighbour[work->neighbours] = (loopissue_neighbour){.issue = ticket->issue, .has_patch = has_patch, .text = {copy, text.len}};
    work->neighbours++;
    return true;
}

static bool loopwork_add_run(loopwork *work, const loopbook_ticket *ticket) {
    if (loopwork_read_issue(work, ticket->issue)) return loopwork_keep_neighbour(work, ticket, false, work->issue.body);
    work->unreadable = false;
    return false;
}

static bool loopwork_add_patch(loopwork *work, const loopbook_ticket *ticket) {
    ports_kfs_t files;
    core_str_t text;
    if (!loopwork_open_reading(work, ticket->run, &files) || !loopwork_file(work, &files, "patch", &text)) return false;
    return loopwork_keep_neighbour(work, ticket, true, text);
}

static bool loopwork_add_neighbour(loopwork *work, const loopbook_ticket *ticket) {
    switch (ticket->state) {
        case LOOPBOOK_ASKED:
        case LOOPBOOK_WORKS: return loopwork_add_run(work, ticket);
        case LOOPBOOK_READING:
        case LOOPBOOK_YES:
        case LOOPBOOK_PRESSED: return loopwork_add_patch(work, ticket);
        default: return true;
    }
}

bool loopwork_read_neighbours(loopwork *work) {
    if (work->neighbours_known) return true;
    work->neighbours = 0;
    for (uint32_t index = 0; index < work->book.tickets; index++) {
        if (!loopwork_add_neighbour(work, &work->book.ticket[index])) return false;
    }
    work->neighbours_known = true;
    return true;
}
