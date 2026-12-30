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
    return loopwork_read_issue(work, ticket->issue) && loopwork_keep_neighbour(work, ticket, false, work->issue.body);
}

static bool loopwork_add_patch(loopwork *work, const loopbook_ticket *ticket) {
    ports_kfs_t files;
    core_str_t text;
    if (!loopwork_open_reading(work, ticket->run, &files) || !loopwork_file(work, &files, "patch", &text)) return false;
    if (text.ptr == NULL) return loopwork_fail(work, "no patch is laid", text);
    return loopwork_keep_neighbour(work, ticket, true, text);
}

static bool loopwork_add_both(loopwork *work, const loopbook_ticket *ticket) {
    const bool has_patch = loopwork_add_patch(work, ticket);
    return loopwork_add_run(work, ticket) && has_patch;
}

static bool loopwork_add_neighbour(loopwork *work, const loopbook_ticket *ticket) {
    switch (loopwork_stage_of(ticket)) {
        case LOOPWORK_RUNS: return loopwork_add_run(work, ticket);
        case LOOPWORK_SAID_NO: return loopwork_add_both(work, ticket);
        case LOOPWORK_PATCH_WAITS: return loopwork_add_patch(work, ticket);
        case LOOPWORK_PULL_OPEN: return loopwork_is_listed(work, ticket) || loopwork_add_patch(work, ticket);
        default: return true;
    }
}

void loopwork_read_neighbours(loopwork *work) {
    if (work->neighbours_known) return;
    work->neighbours = 0;
    for (uint32_t index = 0; index < work->book.tickets; index++) {
        work->unknown[index] = !loopwork_add_neighbour(work, &work->book.ticket[index]);
        if (work->unknown[index]) work->unknown_neighbour = work->book.ticket[index].issue;
    }
    work->neighbours_known = true;
}
