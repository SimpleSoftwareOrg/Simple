#include "apps/factory/loop/read/looptext.h"
#include "apps/factory/loop/work/src/loopwork_parts.h"

static void loopwork_beat_clean(void *context) {
    loopwork *work = context;
    loopwork_beat(work, core_buf_str(&work->words));
}

static bool loopwork_needs_output(loopbook_state state) {
    return state == LOOPBOOK_WORKS || state == LOOPBOOK_YES || state == LOOPBOOK_PRESSED;
}

static bool loopwork_may_clean(const loopwork *work, int64_t run) {
    for (uint32_t index = 0; index < work->book.tickets; index++) {
        const loopbook_ticket *ticket = &work->book.ticket[index];
        if (ticket->run == run && loopwork_needs_output(ticket->state)) return false;
    }
    return work->seen && loopwork_ending(work) != LOOPRULES_WORKS;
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
                                   .run = run, .beat = loopwork_beat_clean, .context = work};
    work->clean.world = work->world;
    work->clean.arena = &work->large;
    work->pulls_known = false;
    loopwork_begin_words(work, "clears the build output of run ");
    loopwork_say_run(work, run, "");
    return loopclean_run(&work->clean, &asked);
}

static bool loopwork_clean_run(loopwork *work, int64_t run) {
    if (!loopwork_look_at(work, run)) return false;
    if (!loopwork_may_clean(work, run)) return true;
    if (!loopwork_drop_check(work, run)) {
        work->unclean = true;
        return true;
    }
    switch (loopwork_clear(work, run)) {
        case LOOPCLEAN_DONE: return loopwork_say_tidied(work, run);
        case LOOPCLEAN_LATER: loopwork_say_in_use(work, run); return true;
        default: work->unclean = true; break;
    }
    (void)loopwork_fail(work, work->clean.words, core_str_from_cstr(work->clean.said));
    return true;
}

bool loopwork_clean(loopwork *work) {
    uint32_t index = 0;
    work->unclean = false;
    while (index < work->book.trees) {
        const int64_t run = work->book.tree[index];
        if (!loopwork_clean_run(work, run)) return false;
        if (index < work->book.trees && work->book.tree[index] == run) index++;
    }
    return !work->unclean;
}
