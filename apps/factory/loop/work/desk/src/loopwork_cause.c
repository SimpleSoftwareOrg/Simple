#include "apps/factory/loop/work/desk/loopdesk.h"

static const uint64_t loopwork_digest_start = 14695981039346656037u;
static const uint64_t loopwork_digest_prime = 1099511628211u;

loopwork_stage loopwork_stage_of(const loopbook_ticket *ticket) {
    switch (ticket->state) {
        case LOOPBOOK_ASKED:
        case LOOPBOOK_WORKS: return LOOPWORK_RUNS;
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

void loopwork_meet_cause(loopwork *work, loopwork_cause *cause) {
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

bool loopwork_has_moved(loopwork *work, const loopwork_cause *cause) {
    loopwork_cause now = *cause;
    loopwork_meet_cause(work, &now);
    return now.stage != cause->stage || now.run != cause->run;
}

bool loopwork_is_not_listed(loopwork *work, const loopwork_cause *cause) {
    const loopbook_ticket *ticket = loopwork_cause_ticket(work, cause);
    const loopissue_pull *pull;
    if (ticket == NULL || loopwork_stage_of(ticket) != LOOPWORK_PULL_OPEN) return false;
    pull = loopwork_listed(work, ticket->pull);
    return pull == NULL || pull->files == 0;
}

static void loopwork_drop_wait(loopwork *work, loopwork_wait *wait) {
    const loopissue_pull *pull = loopwork_listed(work, wait->cause.pull);
    if (pull == NULL || loopwork_digest_pull(pull) != wait->cause.digest) wait->until = 0;
}

bool loopwork_see_pulls(loopwork *work) {
    if (work->pulls_known) return true;
    if (!loopwork_read_pulls(work)) return false;
    for (size_t index = 0; index < LOOPWORK_LATER; index++) {
        if (work->wait[index].cause.pull != 0) loopwork_drop_wait(work, &work->wait[index]);
    }
    return true;
}
