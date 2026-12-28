#include "apps/factory/loop/read/looptext.h"
#include "apps/factory/loop/work/src/loopwork_parts.h"

enum { LOOPWORK_START_SAID = 150, LOOPWORK_REFUSED_SAID = 100, LOOPWORK_REFUSED_PAUSES = 6 };

void loopwork_put_issue(core_buf_t *into, int64_t issue) {
    core_buf_put_char(into, '#');
    core_buf_put_u64(into, (uint64_t)issue);
}

loopwork_wait *loopwork_waiting(loopwork *work, int64_t issue) {
    loopwork_wait *best = &work->wait[0];
    for (size_t index = 0; index < LOOPWORK_LATER; index++) {
        if (work->wait[index].issue == issue) return &work->wait[index];
        if (work->wait[index].until < best->until) best = &work->wait[index];
    }
    return best;
}

void loopwork_set_wait(loopwork *work, int64_t issue, int64_t seconds, core_str_t why) {
    loopwork_wait *wait = loopwork_waiting(work, issue);
    if (wait->issue != issue) wait->changed = 0;
    wait->issue = issue;
    wait->until = loopwork_now(work) + seconds;
    wait->cause = (loopwork_cause){0};
    looptext_fit(wait->why, sizeof wait->why, why);
}

static bool loopwork_say_why(loopwork *work, const char *before, int64_t issue, const char *after) {
    core_buf_t into;
    (void)core_buf_init(&into, work->why, sizeof work->why);
    looptext_put(&into, before);
    loopwork_put_issue(&into, issue);
    looptext_put(&into, after);
    return true;
}

static bool loopwork_drop_old(loopwork *work, const loopbook_ticket *ticket, bool *dropped) {
    const loopwork_wish wish = {.run = ticket->run};
    *dropped = false;
    if (ticket->run == 0) return true;
    if (!loopwork_look_at(work, ticket->run)) return false;
    if (!work->seen || !work->view.can_discard) return true;
    *dropped = true;
    loopwork_leave_clearing(work, ticket->run);
    return loopwork_factory(work, "discard", &wish);
}

static int64_t loopwork_refused_seconds(const loopwork *work) {
    return LOOPWORK_REFUSED_PAUSES * work->conf.number[LOOPCONF_PAUSE];
}

bool loopwork_is_full(loopwork *work) {
    const core_str_t said = work->answer.out;
    if (!looptext_has(said, "no more runs start at once") && !looptext_has(said, "only one run at a time")) return false;
    work->state.full_until = loopwork_now(work) + loopwork_refused_seconds(work);
    return true;
}

static bool loopwork_take_back(loopwork *work, loopbook_ticket *ticket) {
    const core_str_t said = looptext_cut(work->answer.out, LOOPWORK_REFUSED_SAID);
    if (!loopwork_is_full(work)) loopwork_set_wait(work, ticket->issue, loopwork_refused_seconds(work), said);
    return loopwork_tell_plain(work, LOOPEVENT_REFUSED, ticket) && loopwork_mark(work, ticket, false);
}

static bool loopwork_ask_start(loopwork *work, loopbook_ticket *ticket) {
    const int64_t project = work->conf.project == LOOPCONF_FIRST_PROJECT ? 0 : work->conf.project;
    const loopwork_wish wish = {.issue = ticket->issue, .minutes = work->conf.number[LOOPCONF_MINUTES], .project = project};
    uint64_t run;
    if (!loopwork_factory(work, "start", &wish)) return false;
    run = loopwork_started(work);
    if (run > 0) {
        loopwork_event(work, LOOPEVENT_STARTED, ticket)->number[LOOPEVENT_RUN] = (int64_t)run;
        return loopwork_tell(work);
    }
    loopwork_begin_words(work, ": ");
    core_buf_put_str(&work->words, looptext_cut(work->answer.out, LOOPWORK_START_SAID));
    if (work->answer.code != 0 && !loopwork_take_back(work, ticket)) return false;
    return loopwork_say_why(work, "the factory does not start ", ticket->issue, core_buf_cstr(&work->words));
}

static loopbook_ticket *loopwork_marked(loopwork *work, int64_t issue) {
    loopbook_ticket *ticket = loopbook_find(&work->book, issue);
    if (ticket != NULL) return loopwork_mark(work, ticket, true) ? ticket : NULL;
    loopwork_event(work, LOOPEVENT_LABELS, NULL)->number[LOOPEVENT_ISSUE] = issue;
    if (!loopwork_tell(work)) return NULL;
    ticket = loopbook_find(&work->book, issue);
    return ticket != NULL && loopwork_mark(work, ticket, true) ? ticket : NULL;
}

bool loopwork_begin(loopwork *work, int64_t issue) {
    loopbook_ticket *ticket;
    bool dropped = false;
    if (!loopwork_free(work)) return false;
    ticket = loopwork_marked(work, issue);
    if (ticket == NULL || !loopwork_drop_old(work, ticket, &dropped)) return false;
    if (dropped) return loopwork_say_why(work, "takes the old run of ", issue, " away");
    if (!loopwork_free(work)) return false;
    if (ticket->state != LOOPBOOK_ASKED && !loopwork_tell_plain(work, LOOPEVENT_ASKED, ticket)) return false;
    return loopwork_ask_start(work, ticket);
}
