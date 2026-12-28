#include "apps/factory/loop/work/desk/loopdesk.h"

enum { LOOPWORK_CHANGED_SECONDS = 120 };

static const uint64_t loopwork_digest_start = 14695981039346656037u;
static const uint64_t loopwork_digest_prime = 1099511628211u;

loopwork_stage loopwork_stage_of(const loopbook_ticket *ticket) {
    switch (ticket->state) {
        case LOOPBOOK_ASKED:
        case LOOPBOOK_WORKS: return LOOPWORK_RUNS;
        case LOOPBOOK_NO: return LOOPWORK_SAID_NO;
        case LOOPBOOK_READING:
        case LOOPBOOK_YES:
        case LOOPBOOK_PRESSED: return LOOPWORK_PATCH_WAITS;
        case LOOPBOOK_PULL:
        case LOOPBOOK_QUEUED: return LOOPWORK_PULL_OPEN;
        default: return LOOPWORK_GONE;
    }
}

static uint64_t loopwork_digest_text(core_str_t text) {
    uint64_t digest = loopwork_digest_start;
    for (size_t index = 0; index < text.len; index++) digest = (digest ^ (unsigned char)text.ptr[index]) * loopwork_digest_prime;
    return digest;
}

static uint64_t loopwork_digest_pull(const loopissue_pull *pull) {
    uint64_t digest = loopwork_digest_text(pull->body) * loopwork_digest_prime + (pull->draft ? 1u : 0u);
    for (uint32_t index = 0; index < pull->files; index++) digest += loopwork_digest_text(pull->file[index]);
    return digest;
}

static const loopissue_pull *loopwork_listed(const loopwork *work, int64_t number) {
    for (uint32_t index = 0; index < work->pulls.count; index++) {
        if (work->pulls.pull[index].number == number) return &work->pulls.pull[index];
    }
    return NULL;
}

static const loopbook_ticket *loopwork_cause_ticket(loopwork *work, const loopwork_cause *cause) {
    if (cause->issue != 0) return loopbook_find(&work->book, cause->issue);
    for (uint32_t index = 0; cause->pull != 0 && index < work->book.tickets; index++) {
        if (work->book.ticket[index].pull == cause->pull) return &work->book.ticket[index];
    }
    return NULL;
}

static void loopwork_meet_cause(loopwork *work, loopwork_cause *cause) {
    const loopbook_ticket *ticket = loopwork_cause_ticket(work, cause);
    cause->stage = ticket == NULL ? LOOPWORK_GONE : loopwork_stage_of(ticket);
    cause->run = cause->stage == LOOPWORK_GONE ? 0 : ticket->run;
}

loopwork_cause loopwork_cause_of_ticket(loopwork *work, int64_t issue) {
    loopwork_cause cause = {.issue = issue};
    loopwork_meet_cause(work, &cause);
    return cause;
}

loopwork_cause loopwork_cause_of_pull(loopwork *work, const loopissue_pull *pull) {
    loopwork_cause cause = {.pull = pull->number, .digest = loopwork_digest_pull(pull)};
    loopwork_meet_cause(work, &cause);
    return cause;
}

static bool loopwork_said_no(loopwork *work, const loopwork_cause *cause) {
    const loopbook_ticket *ticket = loopwork_cause_ticket(work, cause);
    return ticket != NULL && loopwork_stage_of(ticket) == LOOPWORK_SAID_NO && ticket->run == cause->run;
}

bool loopwork_has_moved(loopwork *work, const loopwork_cause *cause) {
    loopwork_cause now = *cause;
    if (loopwork_said_no(work, cause)) return false;
    loopwork_meet_cause(work, &now);
    return now.stage != cause->stage || now.run != cause->run;
}

bool loopwork_is_unknown(loopwork *work, loopwork_cause *cause) {
    const loopbook_ticket *ticket = loopwork_cause_ticket(work, cause);
    if (ticket == NULL || !work->unknown[ticket - work->book.ticket]) return false;
    loopwork_meet_cause(work, cause);
    return true;
}

bool loopwork_is_listed(const loopwork *work, const loopbook_ticket *ticket) {
    const loopissue_pull *pull = loopwork_listed(work, ticket->pull);
    return pull != NULL && pull->files > 0;
}

static void loopwork_compare_pull(loopwork *work, loopwork_wait *wait) {
    const loopissue_pull *pull = loopwork_listed(work, wait->cause.pull);
    const int64_t now = loopwork_now(work);
    if (wait->until <= now || loopwork_said_no(work, &wait->cause)) return;
    if (pull == NULL) {
        if (work->pulls.count < LOOPISSUE_PULLS) wait->until = now;
        return;
    }
    if (pull->files == 0 || loopwork_digest_pull(pull) == wait->cause.digest || now - wait->changed < LOOPWORK_CHANGED_SECONDS) return;
    wait->changed = now;
    wait->until = now;
}

void loopwork_compare_pulls(loopwork *work) {
    for (size_t index = 0; index < LOOPWORK_LATER; index++) {
        if (work->wait[index].cause.pull != 0) loopwork_compare_pull(work, &work->wait[index]);
    }
}
