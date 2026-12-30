#include "apps/factory/loop/read/looptext.h"
#include "apps/factory/loop/work/src/loopwork_parts.h"

static bool loopwork_needs_output(loopbook_state state) {
    return state == LOOPBOOK_WORKS || state == LOOPBOOK_YES || state == LOOPBOOK_PRESSED;
}

static bool loopwork_is_needed(const loopwork *work, int64_t run) {
    for (uint32_t index = 0; index < work->book.tickets; index++) {
        const loopbook_ticket *ticket = &work->book.ticket[index];
        if (ticket->run == run && loopwork_needs_output(ticket->state)) return true;
    }
    return false;
}

static void loopwork_say_run(loopwork *work, int64_t run, const char *after) {
    core_buf_put_u64(&work->words, (uint64_t)run);
    looptext_put(&work->words, after);
}

static bool loopwork_say_tidied(loopwork *work, int64_t run) {
    loopevent *event = loopwork_event(work, LOOPEVENT_TIDIED, NULL);
    event->number[LOOPEVENT_RUN] = run;
    event->number[LOOPEVENT_BYTES] = (int64_t)(work->clean.bytes & INT64_MAX);
    event->text[LOOPEVENT_WORDS] = core_str_from_cstr(work->clean.words);
    return loopwork_tell(work);
}

static void loopwork_say_in_use(loopwork *work, int64_t run) {
    loopwork_begin_words(work, "the build output of run ");
    loopwork_say_run(work, run, " is in use");
    loopwork_beat(work, core_buf_str(&work->words));
}

static loopclean_end loopwork_clear(loopwork *work, int64_t run) {
    const loopclean_asked asked = {.runs = work->conf.runs, .factory = work->conf.text[LOOPCONF_FACTORY_DIR], .docker = work->conf.docker,
                                   .run = run};
    work->clean.world = work->world;
    work->clean.arena = &work->large;
    work->pulls_known = false;
    return loopclean_run(&work->clean, &asked);
}

static bool loopwork_has_said(const loopwork *work, int64_t run) {
    for (uint32_t index = 0; index < work->uncleared; index++) {
        if (work->said_uncleared[index] == run) return true;
    }
    return work->uncleared == LOOPBOOK_TREES;
}

static void loopwork_say_uncleared(loopwork *work, int64_t run) {
    if (work->clean.said[0] == '\0' || loopwork_has_said(work, run)) return;
    loopwork_begin_plain(work, "CLEAN run ");
    core_buf_put_u64(&work->asks, (uint64_t)run);
    looptext_put(&work->asks, ": ");
    looptext_put(&work->asks, work->clean.words);
    if (!loopwork_ask(work)) return;
    work->said_uncleared[work->uncleared] = run;
    work->uncleared++;
}

void loopwork_leave_clearing(loopwork *work, int64_t run) {
    if (work->clean.clearing == run) loopclean_leave(&work->clean);
}

static bool loopwork_clear_on(loopwork *work, int64_t run) {
    switch (loopwork_clear(work, run)) {
        case LOOPCLEAN_DONE: return loopwork_say_tidied(work, run);
        case LOOPCLEAN_LATER: loopwork_say_in_use(work, run); return true;
        case LOOPCLEAN_GOES: return true;
        default: work->unclean = true; break;
    }
    loopwork_say_uncleared(work, run);
    loopwork_note_trouble(work, work->clean.words, core_str_from_cstr(work->clean.said));
    return true;
}

static bool loopwork_clean_run(loopwork *work, int64_t run) {
    const bool needed = loopwork_is_needed(work, run);
    if (work->clean.clearing != 0 && work->clean.clearing != run) return true;
    if (!needed && !loopwork_look_at(work, run)) return false;
    if (!needed && work->seen && loopwork_ending(work) != LOOPRULES_WORKS) return loopwork_clear_on(work, run);
    loopwork_leave_clearing(work, run);
    return true;
}

static bool loopwork_is_left(const loopwork *work, int64_t run) {
    for (uint32_t index = 0; index < work->book.trees; index++) {
        if (work->book.tree[index] == run) return true;
    }
    return false;
}

bool loopwork_clean(loopwork *work) {
    uint32_t index = 0;
    if (!loopwork_is_left(work, work->clean.clearing)) loopclean_leave(&work->clean);
    work->unclean = !loopwork_drop_checks(work);
    while (index < work->book.trees) {
        const int64_t run = work->book.tree[index];
        if (!loopwork_clean_run(work, run)) return false;
        if (index < work->book.trees && work->book.tree[index] == run) index++;
    }
    return !work->unclean;
}
