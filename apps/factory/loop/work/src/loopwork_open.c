#include <string.h>

#include "apps/factory/loop/read/looptext.h"
#include "apps/factory/loop/work/src/loopwork_parts.h"

bool loopwork_open(loopwork *work, const loopworld *world) {
    work->world = world;
    work->beaten_ms = 0;
    work->clean.clearing = 0;
    work->uncleared = 0;
    memset(&work->state, 0, sizeof work->state);
    memset(work->ended, 0, sizeof work->ended);
    memset(work->for_person, 0, sizeof work->for_person);
    memset(work->missed, 0, sizeof work->missed);
    loopbook_empty(&work->book);
    if (!core_arena_init(&work->large, work->big, sizeof work->big)) return false;
    for (size_t index = 0; index < LOOPWORK_STORES; index++) {
        if (!core_arena_init(&work->arena[index], work->small[index], sizeof work->small[index])) return false;
    }
    return true;
}

bool loopwork_read_settings(loopwork *work) {
    core_str_t text;
    if (!loopwork_file(work, &work->world->home, "conf.json", &text)) return false;
    return loopconf_read(loopwork_arena(work, LOOPWORK_CONF), text, &work->conf)
           || loopwork_fail(work, "cannot be read", core_str_from_cstr("conf.json"));
}

static bool loopwork_take_line(loopwork *work, core_str_t line) {
    if (core_str_trim(line).len == 0) return true;
    if (!loopevent_read(loopwork_arena(work, LOOPWORK_EVENT), line, &work->event)) return loopwork_fail(work, "a line of the journal cannot be read", line);
    return loopbook_fold(&work->book, &work->event) || loopwork_fail(work, "the book is full", line);
}

static bool loopwork_take_lines(loopwork *work, core_str_t text, size_t *used) {
    core_str_t rest = text;
    core_str_t line;
    *used = 0;
    while (core_str_split_once(rest, core_str_from_cstr("\n"), &line, &rest)) {
        if (!loopwork_take_line(work, line)) return false;
        *used = text.len - rest.len;
    }
    return true;
}

static bool loopwork_cut_tail(loopwork *work, uint64_t size) {
    const ports_kfs_t *home = &work->world->home;
    if (home->ops->truncate(home->ctx, core_str_from_cstr("journal.jsonl"), size) == PORTS_KFS_OK) return true;
    return loopwork_fail(work, "the torn end of the journal cannot be cut", (core_str_t){NULL, 0});
}

bool loopwork_read_journal(loopwork *work, bool repair) {
    const ports_kfs_t *home = &work->world->home;
    uint64_t place = 0;
    size_t length = 0;
    size_t used = 0;
    loopbook_empty(&work->book);
    for (;;) {
        const ports_kfs_err_t error =
            home->ops->read_at(home->ctx, core_str_from_cstr("journal.jsonl"), (ports_kfs_window_t){place, work->line, sizeof work->line}, &length);
        if (error == PORTS_KFS_E_NOT_FOUND) return true;
        if (error != PORTS_KFS_OK) return loopwork_fail(work, "the journal cannot be read", (core_str_t){NULL, 0});
        if (!loopwork_take_lines(work, (core_str_t){work->line, length}, &used)) return false;
        if (length < sizeof work->line) break;
        if (used == 0) return loopwork_fail(work, "a line of the journal is too long", (core_str_t){NULL, 0});
        place += used;
    }
    return used == length || !repair || loopwork_cut_tail(work, place + used);
}
