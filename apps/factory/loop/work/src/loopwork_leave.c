#include "apps/factory/loop/read/looptext.h"
#include "apps/factory/loop/work/src/loopwork_parts.h"

enum { LOOPWORK_LEAVE_SAID = 150, LOOPWORK_LEAVE_BYTES = 256 };

static const char loopwork_merged_words[] = "it was merged while a new run did the same change again";
static const char loopwork_left_words[] = "A required check is red. The same change is being done again and gets a new pull request, so this one is closed.";

bool loopwork_no_more(loopwork *work, const loopbook_ticket *ticket, core_str_t why) {
    if (!ticket->red) return loopwork_aside_run(work, ticket, why, true);
    if (!loopwork_aside(work, ticket, why, false)) return false;
    loopwork_begin_pull(work, "HAND", ticket);
    looptext_put(&work->asks, " is red; ");
    core_buf_put_str(&work->asks, why);
    return loopwork_ask(work);
}

static bool loopwork_tell_old(loopwork *work, loopevent_what what, const loopbook_ticket *ticket) {
    loopwork_event(work, what, ticket)->number[LOOPEVENT_PULL_NUMBER] = ticket->leaves;
    return loopwork_tell(work);
}

static void loopwork_say_old(loopwork *work, const loopbook_ticket *ticket, const char *why) {
    const int64_t pull = ticket->leaves > 0 ? ticket->leaves : ticket->pull;
    loopwork_begin_words(work, "pull request #");
    core_buf_put_u64(&work->words, (uint64_t)pull);
    looptext_put(&work->words, ": ");
    looptext_put(&work->words, why);
    loopwork_begin_ask(work, "HAND", ticket);
    core_buf_put_char(&work->asks, ' ');
    core_buf_put_str(&work->asks, core_buf_str(&work->words));
}

static bool loopwork_to_person(loopwork *work, const loopbook_ticket *ticket, const char *why, const char *more) {
    loopwork_say_old(work, ticket, why);
    looptext_put(&work->asks, more);
    if (!loopwork_ask(work) || !loopwork_aside(work, ticket, core_buf_str(&work->words), false)) return false;
    return ticket->leaves == 0 || loopwork_tell_old(work, LOOPEVENT_LEFT, ticket);
}

static const char *loopwork_changed(const loopwork *work, const char *head) {
    if (looptext_is(work->pull.state, "CLOSED")) return "a person closed it, so nothing more is done";
    if (head[0] == '\0' || !looptext_is(work->pull.head, head)) return "somebody changed its branch, so it is left alone";
    if (work->pull.queued) return "somebody put it into the merge queue, so it is left alone";
    return work->pull.red ? NULL : "its check is not red any more, so it is left alone";
}

bool loopwork_from_red(loopwork *work, const loopbook_ticket *ticket, bool *goes_on) {
    const char *why = ticket->red ? loopwork_changed(work, ticket->head) : NULL;
    *goes_on = why == NULL;
    return why == NULL || loopwork_to_person(work, ticket, why, "");
}

static bool loopwork_not_now(loopwork *work) {
    work->held = false;
    return true;
}

static bool loopwork_stop_new(loopwork *work, const loopbook_ticket *ticket) {
    const loopwork_wish wish = {.run = ticket->run};
    if (!loopwork_factory(work, "stop", &wish)) return false;
    return work->answer.code == 0 || loopwork_fail(work, "the factory does not stop the new run", work->answer.out);
}

static bool loopwork_end_new(loopwork *work, const loopbook_ticket *ticket, const char *why) {
    const char *more = "; the loop does not publish the new run";
    if (!loopwork_free(work)) return loopwork_not_now(work);
    if (ticket->state == LOOPBOOK_WORKS && !loopwork_look_at(work, ticket->run)) return false;
    if (ticket->state == LOOPBOOK_WORKS && loopwork_ending(work) == LOOPRULES_WORKS) {
        if (ticket->found) {
            more = "; the loop does not publish the new run and does not stop it, because a person may have started it";
        } else if (!loopwork_stop_new(work, ticket)) {
            if (!loopwork_too_often(work, ticket)) return false;
            more = "; the loop does not publish the new run, but the factory did not stop it: look whether it still works";
        }
    }
    return loopwork_to_person(work, ticket, why, more);
}

static bool loopwork_say_why_closed(loopwork *work, const loopbook_ticket *ticket) {
    loopwork_github(work, "pr comment");
    loopcommand_add_number(&work->command, "", ticket->leaves);
    loopcommand_add_words(&work->command, "-R");
    loopcommand_add(&work->command, work->conf.text[LOOPCONF_REPO]);
    loopcommand_add_words(&work->command, "--body");
    loopcommand_add(&work->command, core_str_from_cstr(loopwork_left_words));
    if (loopwork_call(work)) return true;
    loopwork_say_old(work, ticket, "it was closed, but the comment that says why could not be written");
    return loopwork_ask(work);
}

static bool loopwork_not_closed(loopwork *work, const loopbook_ticket *ticket) {
    char text[LOOPWORK_LEAVE_BYTES];
    core_buf_t why;
    if (!loopwork_too_often(work, ticket)) return false;
    CORE_BUF_START(&why, text);
    looptext_put(&why, "it cannot be closed: ");
    core_buf_put_str(&why, looptext_cut_bytes(core_str_from_cstr(work->trouble), LOOPWORK_LEAVE_SAID));
    return loopwork_end_new(work, ticket, core_buf_cstr(&why));
}

static bool loopwork_close_old(loopwork *work, const loopbook_ticket *ticket) {
    if (!ticket->leaving && !loopwork_tell_old(work, LOOPEVENT_LEAVES, ticket)) return false;
    loopwork_github(work, "pr close");
    loopcommand_add_number(&work->command, "", ticket->leaves);
    loopcommand_add_words(&work->command, "-R");
    loopcommand_add(&work->command, work->conf.text[LOOPCONF_REPO]);
    if (!loopwork_call(work)) return loopwork_not_closed(work, ticket);
    const bool said = loopwork_say_why_closed(work, ticket);
    loopwork_answered(work, ticket);
    return loopwork_tell_old(work, LOOPEVENT_LEFT, ticket) && said;
}

static bool loopwork_end_old(loopwork *work, const loopbook_ticket *ticket) {
    const char *why;
    if (!loopwork_read_pull(work, ticket->leaves)) return false;
    if (looptext_is(work->pull.state, "MERGED")) return loopwork_end_new(work, ticket, loopwork_merged_words);
    if (ticket->leaving && looptext_is(work->pull.state, "CLOSED")) return loopwork_tell_old(work, LOOPEVENT_LEFT, ticket);
    why = loopwork_changed(work, ticket->leaves_head);
    return why == NULL ? loopwork_close_old(work, ticket) : loopwork_end_new(work, ticket, why);
}

bool loopwork_merged_while_held(loopwork *work, const loopbook_ticket *ticket) {
    if (ticket->leaves == 0) return true;
    loopwork_say_old(work, ticket, loopwork_merged_words);
    looptext_put(&work->asks, "; the loop leaves issue ");
    loopwork_put_issue(&work->asks, ticket->issue);
    looptext_put(&work->asks, " as it is and does not stop run ");
    core_buf_put_u64(&work->asks, (uint64_t)ticket->run);
    return loopwork_ask(work);
}

static bool loopwork_leave_open(loopwork *work, const loopbook_ticket *ticket) {
    loopwork_say_old(work, ticket, "its check was red, and the loop did not close it, because its new run is set aside; it is a person's now");
    return loopwork_ask(work) && loopwork_tell_old(work, LOOPEVENT_LEFT, ticket);
}

bool loopwork_leave_pull(loopwork *work, const loopbook_ticket *ticket) {
    if (ticket->leaves == 0) return true;
    if (ticket->state == LOOPBOOK_ASIDE) return loopwork_leave_open(work, ticket);
    return loopwork_free_to_queue(work) ? loopwork_end_old(work, ticket) : loopwork_not_now(work);
}
