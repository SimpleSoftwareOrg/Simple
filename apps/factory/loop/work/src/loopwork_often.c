#include "apps/factory/loop/read/looptext.h"
#include "apps/factory/loop/work/src/loopwork_parts.h"

enum { LOOPWORK_ASKS = 5, LOOPWORK_ASKS_MS = 900000, LOOPWORK_OFTEN_SAID = 150, LOOPWORK_KEPT_BYTES = 400 };

static const char loopwork_left_to_ask[] = "[.resources.core.remaining, .resources.graphql.remaining] | min";

static bool loopwork_github_answers(loopwork *work) {
    char refused[LOOPWORK_KEPT_BYTES];
    uint64_t left = 0;
    core_str_t out;
    looptext_fit(refused, sizeof refused, core_str_from_cstr(work->trouble));
    loopwork_github(work, "api rate_limit --jq");
    loopcommand_add(&work->command, core_str_from_cstr(loopwork_left_to_ask));
    if (loopwork_call(work)) {
        out = core_str_trim(work->answer.out);
        if (!looptext_take_number(&out, &left)) left = 0;
    }
    looptext_fit(work->trouble, sizeof work->trouble, core_str_from_cstr(refused));
    return left > 0;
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
    return loopwork_no_more(work, ticket, core_buf_str(&work->words));
}
