#include "apps/factory/loop/read/looptext.h"
#include "apps/factory/loop/work/src/loopwork_parts.h"

enum { LOOPWORK_NAMES_SAID = 150, LOOPWORK_NAMES_ASKED = 200, LOOPWORK_FALLS = 3, LOOPWORK_THOUSANDTHS = 1000 };

static void loopwork_begin_pull(loopwork *work, const char *word, const loopbook_ticket *ticket) {
    loopwork_begin_ask(work, word, ticket);
    looptext_put(&work->asks, " pull request #");
    core_buf_put_u64(&work->asks, (uint64_t)ticket->pull);
}

static bool loopwork_ask_pull(loopwork *work, const char *word, const char *words, const loopbook_ticket *ticket) {
    loopwork_begin_pull(work, word, ticket);
    looptext_put(&work->asks, words);
    return loopwork_ask(work);
}

static void loopwork_put_names(const loopwork *work, core_buf_t *into, const char *between) {
    for (uint32_t index = 0; index < work->pull.bads; index++) {
        if (index > 0) looptext_put(into, between);
        core_buf_put_str(into, work->pull.bad[index]);
    }
}

static bool loopwork_tell_pull(loopwork *work, loopevent_what what, const loopbook_ticket *ticket) {
    loopwork_event(work, what, ticket)->number[LOOPEVENT_PULL_NUMBER] = ticket->pull;
    return loopwork_tell(work);
}

static bool loopwork_done(loopwork *work, loopbook_ticket *ticket) {
    if (!loopwork_mark(work, ticket, false)) return false;
    if (ticket->closes) {
        loopwork_github(work, "issue close");
        loopcommand_add_number(&work->command, "", ticket->issue);
        loopcommand_add_words(&work->command, "-R");
        loopcommand_add(&work->command, work->conf.text[LOOPCONF_REPO]);
        loopcommand_add_words(&work->command, "--reason completed");
        if (!loopwork_call(work)) return false;
    }
    if (!loopwork_tell_pull(work, LOOPEVENT_DONE, ticket)) return false;
    loopwork_begin_ask(work, "DONE", ticket);
    looptext_put(&work->asks, " with pull request #");
    core_buf_put_u64(&work->asks, (uint64_t)ticket->pull);
    return loopwork_ask(work);
}

static bool loopwork_leave(loopwork *work, const loopbook_ticket *ticket, bool closed) {
    const core_str_t why = core_str_from_cstr(closed ? "a person closed it" : "somebody changed the branch");
    if (!loopwork_aside(work, ticket, why, false)) return false;
    return loopwork_ask_pull(work, "ASIDE", closed ? ": person" : ": moved", ticket);
}

static bool loopwork_refused(loopwork *work, const loopbook_ticket *ticket, const char *what, bool bad) {
    if (!loopwork_too_often(work, ticket)) return false;
    loopwork_begin_words(work, what);
    core_buf_put_str(&work->words, looptext_cut(core_str_from_cstr(work->trouble), LOOPWORK_NAMES_SAID));
    if (!loopwork_aside(work, ticket, core_buf_str(&work->words), bad)) return false;
    loopwork_begin_pull(work, "HAND", ticket);
    looptext_put(&work->asks, ": ");
    core_buf_put_str(&work->asks, core_buf_str(&work->words));
    return loopwork_ask(work);
}

static bool loopwork_conflict(loopwork *work, const loopbook_ticket *ticket) {
    loopevent *event;
    if (!loopwork_free_to_queue(work)) return false;
    if (looprules_rule(LOOPRULES_CONFLICT, ticket->conflicts).then == LOOPRULES_ASIDE) {
        if (!loopwork_aside(work, ticket, core_str_from_cstr("it conflicts with main again"), false)) return false;
        return loopwork_ask_pull(work, "HAND", " conflicts with main again", ticket);
    }
    loopwork_github(work, "pr close");
    loopcommand_add_number(&work->command, "", ticket->pull);
    loopcommand_add_words(&work->command, "-R");
    loopcommand_add(&work->command, work->conf.text[LOOPCONF_REPO]);
    if (!loopwork_call(work)) return loopwork_refused(work, ticket, "it conflicts with main and cannot be closed: ", false);
    event = loopwork_event(work, LOOPEVENT_ENDED, ticket);
    event->number[LOOPEVENT_RUN] = ticket->run;
    event->text[LOOPEVENT_KIND] = core_str_from_cstr("conflict");
    event->text[LOOPEVENT_THEN] = core_str_from_cstr("again");
    event->flag[LOOPEVENT_BAD] = LOOPEVENT_FALSE;
    return loopwork_tell(work);
}

static bool loopwork_rerun(loopwork *work, const loopbook_ticket *ticket) {
    if (!loopwork_free_to_queue(work)) return false;
    for (uint32_t index = 0; index < work->pull.runs; index++) {
        loopwork_github(work, "run rerun");
        loopcommand_add_number(&work->command, "", work->pull.run[index]);
        loopcommand_add_words(&work->command, "--failed -R");
        loopcommand_add(&work->command, work->conf.text[LOOPCONF_REPO]);
        if (!loopwork_call(work)) return loopwork_refused(work, ticket, "its failed jobs cannot be started again: ", true);
    }
    loopwork_answered(work, ticket);
    loopwork_begin_words(work, "");
    loopwork_put_names(work, &work->words, ",");
    loopwork_event(work, LOOPEVENT_RERUN, ticket)->text[LOOPEVENT_NAMES] = looptext_cut(core_buf_str(&work->words), LOOPWORK_NAMES_ASKED);
    return loopwork_tell(work);
}

static bool loopwork_red(loopwork *work, const loopbook_ticket *ticket) {
    core_str_t names;
    loopwork_begin_words(work, "");
    loopwork_put_names(work, &work->words, ", ");
    names = core_buf_str(&work->words);
    (void)core_buf_init(&work->asks, work->asks_text, sizeof work->asks_text);
    looptext_put(&work->asks, "checks are red: ");
    core_buf_put_str(&work->asks, looptext_cut(names, LOOPWORK_NAMES_SAID));
    if (!loopwork_aside(work, ticket, core_buf_str(&work->asks), true)) return false;
    loopwork_begin_pull(work, "HAND", ticket);
    looptext_put(&work->asks, " is red: ");
    core_buf_put_str(&work->asks, looptext_cut(names, LOOPWORK_NAMES_ASKED));
    return loopwork_ask(work);
}

static bool loopwork_queue(loopwork *work, const loopbook_ticket *ticket) {
    if (!loopwork_free_to_queue(work)) return false;
    if (ticket->queues >= LOOPWORK_FALLS) {
        if (!loopwork_aside(work, ticket, core_str_from_cstr("it fell out of the merge queue three times"), true)) return false;
        return loopwork_ask_pull(work, "HAND", " fell out of the merge queue three times", ticket);
    }
    if (!ticket->read) {
        loopwork_begin_words(work, "pull request #");
        core_buf_put_u64(&work->words, (uint64_t)ticket->pull);
        return loopwork_fail(work, "waits for a reader", core_buf_str(&work->words));
    }
    if (!loopwork_may_land(work)) return false;
    loopwork_github(work, "api graphql -f");
    loopcommand_add(&work->command, core_str_from_cstr(loopgithub_queue_query));
    loopcommand_add_words(&work->command, "-f");
    loopcommand_add_pair(&work->command, core_str_from_cstr("p="), work->pull.node);
    loopcommand_add_words(&work->command, "-f");
    loopcommand_add_pair(&work->command, core_str_from_cstr("h="), core_str_from_cstr(ticket->head));
    return loopwork_call(work) && loopwork_tell_pull(work, LOOPEVENT_QUEUED, ticket);
}

static bool loopwork_pull_step(loopwork *work, loopbook_ticket *ticket) {
    switch (looppick_pull_step(ticket, &work->pull, work->conf.number[LOOPCONF_RERUNS], loopwork_now(work))) {
        case LOOPPICK_DONE: return loopwork_done(work, ticket);
        case LOOPPICK_PERSON: return loopwork_leave(work, ticket, true);
        case LOOPPICK_MOVED: return loopwork_leave(work, ticket, false);
        case LOOPPICK_CONFLICT: return loopwork_conflict(work, ticket);
        case LOOPPICK_RERUN: return loopwork_rerun(work, ticket);
        case LOOPPICK_RED: return loopwork_red(work, ticket);
        case LOOPPICK_QUEUE: return loopwork_queue(work, ticket);
        default: return true;
    }
}

static bool loopwork_looks_again(loopwork *work, const loopbook_ticket *ticket) {
    int64_t *looked = &work->looked_ms[ticket - work->book.ticket];
    const int64_t now = work->world->ops->now_ms(work->world->context);
    work->rested = now - *looked < work->conf.number[LOOPCONF_PULL_PAUSE] * LOOPWORK_THOUSANDTHS;
    if (!work->rested) *looked = now;
    return !work->rested;
}

static bool loopwork_keep_pull(loopwork *work, const loopbook_ticket *ticket) {
    if (ticket->pull > 0 || work->view.pull == 0) return true;
    loopwork_event(work, LOOPEVENT_PUBLISHED, ticket)->number[LOOPEVENT_PULL_NUMBER] = (int64_t)work->view.pull;
    return loopwork_tell(work);
}

static bool loopwork_end_as_pull(loopwork *work, loopbook_ticket *ticket) {
    if (!loopwork_read_pull(work, ticket->pull)) return false;
    if (looptext_is(work->pull.state, "MERGED")) return loopwork_done(work, ticket);
    return looptext_is(work->pull.state, "CLOSED") ? loopwork_leave(work, ticket, true) : true;
}

bool loopwork_at_published(loopwork *work, loopbook_ticket *ticket) {
    if (!loopwork_keep_pull(work, ticket)) return false;
    return ticket->pull == 0 || !loopwork_looks_again(work, ticket) || loopwork_end_as_pull(work, ticket);
}

bool loopwork_end_by_person(loopwork *work, loopbook_ticket *ticket) {
    if (!loopwork_look_at(work, ticket->run)) return false;
    if (loopwork_ending(work) == LOOPRULES_WORKS) return loopwork_fail(work, "waits for the run", work->view.state);
    if (loopwork_ending(work) == LOOPRULES_PUBLISHED && !loopwork_keep_pull(work, ticket)) return false;
    return ticket->pull == 0 || loopwork_end_as_pull(work, ticket);
}

bool loopwork_at_pull(loopwork *work, loopbook_ticket *ticket) {
    if (!loopwork_looks_again(work, ticket)) return true;
    if (!loopwork_read_pull(work, ticket->pull)) return false;
    if (ticket->head[0] == '\0') {
        loopevent *event = loopwork_event(work, LOOPEVENT_PULL, ticket);
        event->number[LOOPEVENT_PULL_NUMBER] = ticket->pull;
        event->text[LOOPEVENT_HEAD] = work->pull.head;
        if (!loopwork_tell(work)) return false;
    }
    return loopwork_pull_step(work, ticket);
}
