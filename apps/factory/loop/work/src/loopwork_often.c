#include "apps/factory/loop/read/looptext.h"
#include "apps/factory/loop/work/src/loopwork_parts.h"

enum { LOOPWORK_ASKS = 5, LOOPWORK_ASKS_MS = 900000, LOOPWORK_OFTEN_SAID = 150 };

static bool loopwork_github_answers(loopwork *work) {
    loopwork_github(work, "api rate_limit --jq .rate.limit");
    return loopwork_call(work);
}

bool loopwork_too_often(loopwork *work, const loopbook_ticket *ticket) {
    loopwork_misses *misses = &work->missed[ticket - work->book.ticket];
    const int64_t now = work->world->ops->now_ms(work->world->context);
    if (!loopwork_github_answers(work)) return false;
    if (misses->run != ticket->run) *misses = (loopwork_misses){.run = ticket->run, .from_ms = now};
    misses->asks++;
    return misses->asks >= LOOPWORK_ASKS && now - misses->from_ms >= LOOPWORK_ASKS_MS;
}

void loopwork_answered(loopwork *work, const loopbook_ticket *ticket) {
    work->missed[ticket - work->book.ticket].run = 0;
}

bool loopwork_no_issue(loopwork *work, const loopbook_ticket *ticket) {
    loopwork_begin_words(work, "the issue cannot be read: ");
    core_buf_put_str(&work->words, looptext_cut(core_str_from_cstr(work->trouble), LOOPWORK_OFTEN_SAID));
    if (!loopwork_too_often(work, ticket)) return false;
    return loopwork_aside_run(work, ticket, core_buf_str(&work->words), true);
}
