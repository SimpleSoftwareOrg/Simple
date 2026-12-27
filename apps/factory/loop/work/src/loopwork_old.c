#include "apps/factory/loop/read/looptext.h"
#include "apps/factory/loop/work/src/loopwork_parts.h"

enum { LOOPWORK_OLD_PAUSE = 600, LOOPWORK_OLD_ASKED_PAUSE = 3600, LOOPWORK_MEASURE_SECONDS = 60 };

static bool loopwork_say_discarded(loopwork *work, int64_t run, uint64_t bytes, const char *words) {
    loopevent *event = loopwork_event(work, LOOPEVENT_DISCARDED, NULL);
    event->number[LOOPEVENT_RUN] = run;
    event->number[LOOPEVENT_BYTES] = (int64_t)(bytes & INT64_MAX);
    event->text[LOOPEVENT_WORDS] = core_str_from_cstr(words);
    return loopwork_tell(work);
}

static void loopwork_add_folder(loopwork *work, core_str_t above, const char *between, int64_t run) {
    loopwork_begin_words(work, "");
    core_buf_put_str(&work->words, above);
    looptext_put(&work->words, between);
    core_buf_put_u64(&work->words, (uint64_t)run);
    loopcommand_add(&work->command, core_buf_str(&work->words));
}

static uint64_t loopwork_measure(loopwork *work, int64_t run) {
    core_str_t line;
    core_str_t out;
    uint64_t bytes = 0;
    uint64_t all = 0;
    if (work->conf.runs.len == 0) return 0;
    loopcommand_begin(&work->command, core_str_from_cstr("du"), LOOPWORK_MEASURE_SECONDS);
    loopcommand_add_words(&work->command, "-s -x -B1 --");
    loopwork_add_folder(work, work->conf.runs, "/", run);
    loopwork_add_folder(work, work->conf.runs, "/../cache/", run);
    if (!loopcommand_run(work->world, &work->command, &work->answer)) return 0;
    out = work->answer.out;
    while (looptext_line(&out, &line)) {
        if (looptext_take_number(&line, &bytes)) all += bytes;
    }
    return all;
}

static void loopwork_say_old(loopwork *work, const char *words, int64_t number) {
    loopwork_begin_words(work, words);
    core_buf_put_u64(&work->words, (uint64_t)number);
    (void)loopwork_alive(work, "on", core_buf_str(&work->words));
}

static bool loopwork_nobody_needs(const loopwork *work) {
    return work->seen && work->view.can_discard && !work->view.pull_open && loopwork_ending(work) != LOOPRULES_WORKS;
}

static bool loopwork_question_waits(const loopwork *work, const looppick_old *old) {
    if (!old->needs_a_closed_issue || work->ask_closed_from <= work->state.now) return false;
    old->run->later = work->state.now + 1;
    return true;
}

static bool loopwork_is_closed(loopwork *work, loopbook_run *old, bool *closed) {
    loopwork_say_old(work, "asks whether it is closed: #", old->issue);
    old->later = work->state.now + LOOPWORK_OLD_ASKED_PAUSE;
    work->ask_closed_from = work->state.now + LOOPWORK_OLD_PAUSE;
    if (!loopwork_read_issue(work, old->issue)) return false;
    work->ask_closed_from = work->state.now + 1;
    *closed = !looptext_is(work->issue.state, "OPEN");
    return true;
}

static bool loopwork_discard(loopwork *work, loopbook_run *old) {
    const loopwork_wish wish = {.run = old->run};
    uint64_t bytes;
    if (!loopwork_free(work)) return false;
    loopwork_say_old(work, "measures the old run ", old->run);
    bytes = loopwork_measure(work, old->run);
    if (!loopwork_factory(work, "discard", &wish)) return false;
    if (work->answer.code == 0) old->bytes = bytes;
    return true;
}

static const char *loopwork_gone(const loopwork *work, const loopbook_run *old) {
    if (!work->seen) return looptext_begins(work->answer.out, "no such run") ? "the factory does not know it" : NULL;
    if (!looptext_begins(work->view.state, "discarded")) return NULL;
    return old->bytes > 0 ? "the factory discarded it" : "it was gone";
}

static bool loopwork_forget_gone(loopwork *work, const loopbook_run *old, bool *left) {
    const char *gone = loopwork_gone(work, old);
    *left = gone != NULL;
    return gone == NULL || loopwork_say_discarded(work, old->run, old->bytes, gone);
}

bool loopwork_drop_run(loopwork *work) {
    looppick_old old;
    while (looppick_old_run(&work->state, &work->book, &old)) {
        bool left = false;
        bool closed = true;
        if (loopwork_question_waits(work, &old)) continue;
        old.run->later = work->state.now + LOOPWORK_OLD_PAUSE;
        if (!loopwork_look_at(work, old.run->run) || !loopwork_forget_gone(work, old.run, &left)) return false;
        if (left || !loopwork_nobody_needs(work)) continue;
        if (old.needs_a_closed_issue && !loopwork_is_closed(work, old.run, &closed)) return false;
        if (closed) return loopwork_discard(work, old.run);
    }
    return true;
}
