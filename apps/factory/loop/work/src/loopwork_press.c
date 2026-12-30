#include <string.h>

#include "apps/factory/loop/read/looptext.h"
#include "apps/factory/loop/work/src/loopwork_parts.h"

enum { LOOPWORK_STATE_SAID = 150, LOOPWORK_PRESSES = 3, LOOPWORK_PAUSES = 3, LOOPWORK_THOUSAND = 1000 };

static size_t loopwork_place(const loopwork *work, const loopbook_ticket *ticket) {
    return (size_t)(ticket - work->book.ticket);
}

static bool loopwork_ask_run(loopwork *work, const loopbook_ticket *ticket, core_str_t words) {
    loopwork_begin_ask(work, "ASIDE", ticket);
    looptext_put(&work->asks, " run ");
    core_buf_put_u64(&work->asks, (uint64_t)ticket->run);
    looptext_put(&work->asks, ": ");
    core_buf_put_str(&work->asks, words);
    return loopwork_ask(work);
}

bool loopwork_aside_run(loopwork *work, const loopbook_ticket *ticket, core_str_t why, bool bad) {
    return loopwork_aside(work, ticket, why, bad) && loopwork_ask_run(work, ticket, why);
}

static core_str_t loopwork_state(const loopwork *work) {
    return work->seen ? work->view.state : core_str_from_cstr("gone");
}

static bool loopwork_no_tries(loopwork *work, const loopbook_ticket *ticket) {
    if (ticket->red) return loopwork_no_more(work, ticket, core_str_from_cstr("no tries left"));
    loopwork_begin_words(work, "the reader said no ");
    core_buf_put_u64(&work->words, ticket->nos);
    looptext_put(&work->words, " times");
    if (!loopwork_aside(work, ticket, core_buf_str(&work->words), true)) return false;
    return loopwork_ask_run(work, ticket, core_str_from_cstr("the reader said no, no tries left"));
}

static bool loopwork_say_started(loopwork *work, const loopbook_ticket *ticket, uint64_t run, bool found) {
    loopevent *event = loopwork_event(work, LOOPEVENT_STARTED, ticket);
    event->number[LOOPEVENT_RUN] = (int64_t)run;
    if (found) event->flag[LOOPEVENT_FOUND] = LOOPEVENT_TRUE;
    return loopwork_tell(work);
}

static bool loopwork_again(loopwork *work, const loopbook_ticket *ticket) {
    const core_str_t note = core_str_from_cstr(ticket->note[0] != '\0' ? ticket->note : "Look at the change again.");
    const loopwork_wish wish = {.run = ticket->run, .note = note};
    uint64_t run;
    if (!loopwork_factory(work, "again", &wish)) return false;
    run = loopwork_started(work);
    if (run > 0) return loopwork_say_started(work, ticket, run, false);
    if (loopwork_is_full(work) || looptext_begins(work->answer.out, "busy")) return true;
    loopwork_begin_words(work, "no other try: ");
    core_buf_put_str(&work->words, looptext_cut(work->answer.out, LOOPWORK_STATE_SAID));
    return loopwork_no_more(work, ticket, core_buf_str(&work->words));
}

static uint64_t loopwork_newer(const loopwork *work, const loopbook_ticket *ticket) {
    for (uint32_t index = 0; index < work->rows.count; index++) {
        const loopread_row *row = &work->rows.row[index];
        if (row->issue == (uint64_t)ticket->issue && row->run > (uint64_t)ticket->run) return row->run;
    }
    return 0;
}

static bool loopwork_next_try(loopwork *work, const loopbook_ticket *ticket) {
    if (!loopwork_read_issue(work, ticket->issue)) return loopwork_no_issue(work, ticket);
    loopwork_answered(work, ticket);
    if (looptext_is(work->issue.state, "OPEN")) return loopwork_again(work, ticket);
    return loopwork_aside_run(work, ticket, core_str_from_cstr("the issue is closed, so there is no other try"), false);
}

static bool loopwork_after_no(loopwork *work, loopbook_ticket *ticket, bool last) {
    bool goes_on = true;
    if (!loopwork_end_by_person(work, ticket)) return false;
    if (ticket->state != LOOPBOOK_NO) return true;
    if (!loopwork_from_red(work, ticket, &goes_on)) return false;
    if (!goes_on) return true;
    return last ? loopwork_no_tries(work, ticket) : loopwork_next_try(work, ticket);
}

bool loopwork_at_no(loopwork *work, loopbook_ticket *ticket) {
    const bool last = ticket->nos >= (uint64_t)work->conf.number[LOOPCONF_TRIES];
    const uint64_t newer = last ? 0 : loopwork_newer(work, ticket);
    if (!loopwork_free(work)) return false;
    if (newer > 0) return loopwork_say_started(work, ticket, newer, true);
    loopwork_begin_words(work, "");
    if (!last && !looppick_may_start(&work->state, &work->book, &work->words)) return true;
    return loopwork_after_no(work, ticket, last);
}

static bool loopwork_press(loopwork *work, loopbook_ticket *ticket, bool published) {
    const loopwork_wish wish = {.run = ticket->run};
    if (!loopwork_find_patch(work)) return false;
    if (work->digest[0] == '\0' || strcmp(work->digest, ticket->digest) != 0) {
        return loopwork_aside(work, ticket, core_str_from_cstr("the patch is not the one that was read"), true);
    }
    if (!loopwork_late_no(work, ticket)) return false;
    if (ticket->state == LOOPBOOK_NO) return true;
    loopwork_event(work, LOOPEVENT_PRESSED, ticket)->text[LOOPEVENT_DIGEST] = core_str_from_cstr(work->digest);
    if (!loopwork_tell(work) || !loopwork_late_no(work, ticket)) return false;
    if (published || ticket->state == LOOPBOOK_NO) return true;
    work->last_ms[loopwork_place(work, ticket)] = work->world->ops->now_ms(work->world->context);
    return loopwork_factory(work, "publish", &wish);
}

bool loopwork_at_yes(loopwork *work, loopbook_ticket *ticket) {
    looprules_kind kind;
    if (!loopwork_free(work) || !loopwork_may_land(work) || !loopwork_look_at(work, ticket->run)) return false;
    kind = loopwork_ending(work);
    if (kind == LOOPRULES_WORKS) return true;
    if (kind == LOOPRULES_GOOD || kind == LOOPRULES_PUBLISH || kind == LOOPRULES_PUBLISHED) {
        return loopwork_press(work, ticket, kind == LOOPRULES_PUBLISHED);
    }
    loopwork_begin_words(work, "a person said no: ");
    core_buf_put_str(&work->words, loopwork_state(work));
    return loopwork_aside(work, ticket, core_buf_str(&work->words), false);
}

static uint64_t loopwork_pull_of(const loopwork *work, int64_t run) {
    if (work->seen) return work->view.pull;
    for (uint32_t index = 0; index < work->rows.count; index++) {
        if (work->rows.row[index].run == (uint64_t)run) return work->rows.row[index].pull;
    }
    return 0;
}

static bool loopwork_press_failed(loopwork *work, const loopbook_ticket *ticket) {
    core_str_t words;
    loopwork_begin_words(work, "publish failed: ");
    core_buf_put_str(&work->words, looptext_cut(work->view.state, LOOPWORK_STATE_SAID));
    words = core_buf_str(&work->words);
    return loopwork_aside_run(work, ticket, words, true);
}

static bool loopwork_may_press_again(const loopwork *work, const loopbook_ticket *ticket) {
    const uint32_t presses = ticket->presses > 0 ? ticket->presses : 1;
    if (presses > LOOPWORK_PRESSES) return false;
    return !looptext_has(work->view.state, "failed at publish") || looprules_publish_again(work->view.state, presses - 1u);
}

static bool loopwork_press_again(loopwork *work, loopbook_ticket *ticket) {
    const int64_t now = work->world->ops->now_ms(work->world->context);
    const int64_t rest = LOOPWORK_PAUSES * LOOPWORK_THOUSAND * work->conf.number[LOOPCONF_PAUSE];
    if (now - work->last_ms[loopwork_place(work, ticket)] < rest) return true;
    if (!loopwork_free(work)) return false;
    if (!loopwork_may_press_again(work, ticket)) return loopwork_press_failed(work, ticket);
    if (ticket->digest[0] != '\0') return loopwork_at_yes(work, ticket);
    return loopwork_aside(work, ticket, core_str_from_cstr("pressed by a person and failed"), false);
}

bool loopwork_at_pressed(loopwork *work, loopbook_ticket *ticket) {
    uint64_t pull;
    looprules_kind kind;
    if (!loopwork_look_at(work, ticket->run)) return false;
    pull = loopwork_pull_of(work, ticket->run);
    if (pull > 0) {
        loopwork_event(work, LOOPEVENT_PULL, ticket)->number[LOOPEVENT_PULL_NUMBER] = (int64_t)pull;
        return loopwork_tell(work);
    }
    kind = loopwork_ending(work);
    if (!work->seen || kind == LOOPRULES_WORKS || kind == LOOPRULES_PUBLISHED) {
        return loopwork_fail(work, "no pull request yet", loopwork_state(work));
    }
    return loopwork_press_again(work, ticket);
}
