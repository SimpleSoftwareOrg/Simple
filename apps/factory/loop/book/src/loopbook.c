#include "apps/factory/loop/book/loopbook.h"

#include <string.h>

#include "apps/factory/loop/book/src/loopbook_ask.h"
#include "apps/factory/loop/read/looptext.h"

enum { LOOPBOOK_MINUTE = 60 };

typedef bool (*loopbook_step)(loopbook *book, loopbook_ticket *ticket, const loopevent *event);

static const char *const loopbook_names[LOOPBOOK_STATES] = {
    [LOOPBOOK_NEW] = "new",         [LOOPBOOK_ASKED] = "asked",     [LOOPBOOK_WORKS] = "works",
    [LOOPBOOK_AGAIN] = "again",     [LOOPBOOK_ASIDE] = "aside",     [LOOPBOOK_READING] = "reading",
    [LOOPBOOK_YES] = "yes",         [LOOPBOOK_NO] = "no",           [LOOPBOOK_PRESSED] = "pressed",
    [LOOPBOOK_PULL] = "pull",       [LOOPBOOK_QUEUED] = "queued",   [LOOPBOOK_DONE] = "done",
    [LOOPBOOK_OTHER] = "other",
};

void loopbook_empty(loopbook *book) {
    book->rest = 0;
    book->seen_before = 0;
    book->starts = 0;
    book->seen_count = 0;
    book->tickets = 0;
    book->words = 0;
    book->trees = 0;
    book->olds = 0;
    book->results = 0;
    book->not_ready = 0;
    book->halt[0] = '\0';
}

const char *loopbook_state_name(loopbook_state state) {
    return loopbook_names[state < LOOPBOOK_STATES ? state : LOOPBOOK_OTHER];
}

loopbook_ticket *loopbook_find(loopbook *book, int64_t issue) {
    for (uint32_t index = 0; index < book->tickets; index++) {
        if (book->ticket[index].issue == issue) return &book->ticket[index];
    }
    return NULL;
}

static loopbook_ticket *loopbook_ticket_of(loopbook *book, int64_t issue) {
    loopbook_ticket *ticket = loopbook_find(book, issue);
    if (ticket != NULL || book->tickets == LOOPBOOK_TICKETS) return ticket;
    ticket = &book->ticket[book->tickets];
    memset(ticket, 0, sizeof *ticket);
    ticket->issue = issue;
    ticket->readers = 1;
    book->tickets++;
    return ticket;
}

bool loopbook_ended_often(const loopbook_ticket *ticket) {
    return ticket->ends >= LOOPBOOK_ENDS;
}

uint32_t loopbook_so_far(const loopbook_ticket *ticket, looprules_kind kind) {
    if (kind == LOOPRULES_LIMIT) return ticket->limits;
    if (kind != LOOPRULES_LOGIN && loopbook_ended_often(ticket)) return ticket->ends;
    if (looprules_together(kind)) return ticket->failures;
    if (kind == LOOPRULES_MACHINE) return ticket->machines;
    if (kind == LOOPRULES_STEPS) return ticket->steps;
    if (kind == LOOPRULES_CONFLICT) return ticket->conflicts;
    return ticket->kind == kind ? ticket->in_a_row : 0;
}

bool loopbook_too_many_bad(const loopbook *book) {
    uint32_t bad = 0;
    for (uint32_t index = 0; index < book->results; index++) bad += book->bad[index] ? 1u : 0u;
    return bad >= LOOPBOOK_TOO_MANY_BAD;
}

bool loopbook_has_seen(const loopbook *book, int64_t run) {
    const uint64_t kept = book->seen_count < LOOPBOOK_SEEN ? book->seen_count : LOOPBOOK_SEEN;
    if (run <= book->seen_before) return true;
    for (uint64_t index = 0; index < kept; index++) {
        if (book->seen[index] == run) return true;
    }
    return false;
}

uint32_t loopbook_starts_after(const loopbook *book, int64_t when) {
    const uint64_t kept = book->starts < LOOPBOOK_STARTS ? book->starts : LOOPBOOK_STARTS;
    uint32_t count = 0;
    for (uint64_t index = 0; index < kept; index++) count += book->start[index] > when ? 1u : 0u;
    return count;
}

int64_t loopbook_late(const loopbook *book, int64_t now, int64_t minutes) {
    int64_t late = 0;
    for (uint32_t index = 0; index < book->tickets; index++) {
        const loopbook_ticket *ticket = &book->ticket[index];
        if (ticket->state != LOOPBOOK_READING || ticket->since == 0) continue;
        if (loopbook_is_held(book, ticket->issue)) continue;
        if (now - ticket->since > minutes * LOOPBOOK_MINUTE && (late == 0 || ticket->run < late)) late = ticket->run;
    }
    return late;
}

const loopbook_word *loopbook_word_of(const loopbook *book, int64_t issue) {
    for (uint32_t index = 0; index < book->words; index++) {
        if (book->word[index].issue == issue) return &book->word[index];
    }
    return NULL;
}

bool loopbook_is_held(const loopbook *book, int64_t issue) {
    const loopbook_word *word = loopbook_word_of(book, issue);
    return word != NULL && word->held;
}

static void loopbook_drop_word(loopbook *book, int64_t issue) {
    uint32_t kept = 0;
    for (uint32_t index = 0; index < book->words; index++) {
        if (book->word[index].issue == issue) continue;
        book->word[kept] = book->word[index];
        kept++;
    }
    book->words = kept;
}

static void loopbook_see(loopbook *book, int64_t run) {
    int64_t *place = &book->seen[book->seen_count % LOOPBOOK_SEEN];
    if (loopbook_has_seen(book, run)) return;
    if (book->seen_count >= LOOPBOOK_SEEN && *place > book->seen_before) book->seen_before = *place;
    *place = run;
    book->seen_count++;
}

static void loopbook_result(loopbook *book, bool bad) {
    if (book->results == LOOPBOOK_RESULTS) {
        memmove(book->bad, book->bad + 1, (LOOPBOOK_RESULTS - 1) * sizeof book->bad[0]);
        book->results--;
    }
    book->bad[book->results] = bad;
    book->results++;
}

static bool loopbook_asked(loopbook *book, loopbook_ticket *ticket, const loopevent *event) {
    (void)book;
    (void)event;
    ticket->before = ticket->state;
    ticket->state = LOOPBOOK_ASKED;
    return true;
}

static bool loopbook_refused(loopbook *book, loopbook_ticket *ticket, const loopevent *event) {
    (void)book;
    (void)event;
    ticket->state = ticket->before;
    ticket->before = LOOPBOOK_NEW;
    return true;
}

static void loopbook_forget_run(loopbook_ticket *ticket) {
    ticket->pull = 0;
    ticket->readers = 1;
    ticket->rerun_at = 0;
    ticket->presses = 0;
    ticket->queues = 0;
    ticket->reruns = 0;
    ticket->closes = false;
    ticket->stopping = false;
    ticket->read = false;
    ticket->red = false;
    ticket->kept = false;
    ticket->digest[0] = '\0';
    ticket->tree[0] = '\0';
    ticket->base[0] = '\0';
    ticket->head[0] = '\0';
    ticket->why[0] = '\0';
    ticket->note[0] = '\0';
}

static void loopbook_drop_tree(loopbook *book, int64_t run) {
    uint32_t kept = 0;
    for (uint32_t index = 0; index < book->trees; index++) {
        if (book->tree[index] == run) continue;
        book->tree[kept] = book->tree[index];
        kept++;
    }
    book->trees = kept;
}

static void loopbook_add_tree(loopbook *book, int64_t run) {
    loopbook_drop_tree(book, run);
    if (book->trees == LOOPBOOK_TREES) loopbook_drop_tree(book, book->tree[0]);
    book->tree[book->trees] = run;
    book->trees++;
}

static bool loopbook_tidied(loopbook *book, loopbook_ticket *ticket, const loopevent *event) {
    (void)ticket;
    loopbook_drop_tree(book, event->number[LOOPEVENT_RUN]);
    return true;
}

static void loopbook_drop_old(loopbook *book, int64_t run) {
    uint32_t kept = 0;
    for (uint32_t index = 0; index < book->olds; index++) {
        if (book->old[index].run == run) continue;
        book->old[kept] = book->old[index];
        kept++;
    }
    book->olds = kept;
}

static void loopbook_add_old(loopbook *book, const loopbook_ticket *ticket) {
    loopbook_drop_old(book, ticket->run);
    if (book->olds == LOOPBOOK_OLD) loopbook_drop_old(book, book->old[0].run);
    book->old[book->olds] = (loopbook_run){.run = ticket->run, .issue = ticket->issue};
    book->olds++;
}

static void loopbook_run_ends(loopbook *book, int64_t run, int64_t when) {
    for (uint32_t index = 0; index < book->olds; index++) {
        if (book->old[index].run == run) book->old[index].over = when;
    }
}

static bool loopbook_discarded(loopbook *book, loopbook_ticket *ticket, const loopevent *event) {
    (void)ticket;
    loopbook_drop_old(book, event->number[LOOPEVENT_RUN]);
    return true;
}

static void loopbook_keep_old(loopbook_ticket *ticket) {
    if (ticket->state != LOOPBOOK_NO || !ticket->red) return;
    ticket->leaves = ticket->pull;
    ticket->leaving = false;
    memcpy(ticket->leaves_head, ticket->head, sizeof ticket->leaves_head);
}

static bool loopbook_started(loopbook *book, loopbook_ticket *ticket, const loopevent *event) {
    if (ticket->state != LOOPBOOK_NO || event->flag[LOOPEVENT_FOUND] == LOOPEVENT_TRUE) ticket->wish[0] = '\0';
    loopbook_keep_old(ticket);
    loopbook_forget_run(ticket);
    ticket->state = LOOPBOOK_WORKS;
    ticket->run = event->number[LOOPEVENT_RUN];
    ticket->found = event->flag[LOOPEVENT_FOUND] == LOOPEVENT_TRUE;
    ticket->tries++;
    book->start[book->starts % LOOPBOOK_STARTS] = event->when;
    book->starts++;
    if (event->flag[LOOPEVENT_FOUND] == LOOPEVENT_TRUE) return true;
    loopbook_add_tree(book, ticket->run);
    loopbook_add_old(book, ticket);
    return true;
}

static loopbook_state loopbook_state_of(core_str_t name) {
    loopbook_state state = LOOPBOOK_NEW;
    while (state < LOOPBOOK_OTHER && !looptext_is(name, loopbook_names[state])) state++;
    return state;
}

bool loopbook_machine_is_down(const loopbook *book) {
    return book->not_ready >= LOOPBOOK_NOT_READY;
}

static void loopbook_rests(loopbook *book, int64_t until) {
    if (until > book->rest) book->rest = until;
}

static void loopbook_note(loopbook_ticket *ticket, const loopevent *event) {
    if (event->text[LOOPEVENT_NOTE].ptr != NULL) looptext_fit(ticket->note, sizeof ticket->note, event->text[LOOPEVENT_NOTE]);
}

static void loopbook_count_end(loopbook_ticket *ticket, looprules_kind kind) {
    ticket->in_a_row = ticket->kind == kind ? ticket->in_a_row + 1u : 1u;
    ticket->kind = kind;
    ticket->machines += kind == LOOPRULES_MACHINE ? 1u : 0u;
    ticket->failures += looprules_together(kind) ? 1u : 0u;
    ticket->conflicts += kind == LOOPRULES_CONFLICT ? 1u : 0u;
    ticket->steps += kind == LOOPRULES_STEPS ? 1u : 0u;
    ticket->limits += kind == LOOPRULES_LIMIT ? 1u : 0u;
    ticket->ends += kind == LOOPRULES_LIMIT ? 0u : 1u;
}

static bool loopbook_ended(loopbook *book, loopbook_ticket *ticket, const loopevent *event) {
    const looprules_kind kind = looprules_kind_of(event->text[LOOPEVENT_KIND]);
    loopbook_count_end(ticket, kind);
    if (event->flag[LOOPEVENT_AGENT] == LOOPEVENT_TRUE) book->not_ready = 0;
    book->not_ready += kind == LOOPRULES_MACHINE ? 1u : 0u;
    ticket->state = loopbook_state_of(event->text[LOOPEVENT_THEN]);
    loopbook_see(book, event->number[LOOPEVENT_RUN]);
    loopbook_run_ends(book, event->number[LOOPEVENT_RUN], event->when);
    loopbook_rests(book, event->when + event->number[LOOPEVENT_WAIT]);
    if (event->flag[LOOPEVENT_BAD] == LOOPEVENT_TRUE) loopbook_result(book, true);
    looptext_fit(ticket->why, sizeof ticket->why, event->text[LOOPEVENT_KIND]);
    loopbook_note(ticket, event);
    return true;
}

static loopbook_state loopbook_step_state(loopevent_what what) {
    switch (what) {
        case LOOPEVENT_ASKED_READING: return LOOPBOOK_READING;
        case LOOPEVENT_ASIDE: return LOOPBOOK_ASIDE;
        case LOOPEVENT_DONE: return LOOPBOOK_DONE;
        case LOOPEVENT_YES: return LOOPBOOK_YES;
        case LOOPEVENT_NO: return LOOPBOOK_NO;
        case LOOPEVENT_PRESSED: return LOOPBOOK_PRESSED;
        case LOOPEVENT_QUEUED: return LOOPBOOK_QUEUED;
        default: return LOOPBOOK_PULL;
    }
}

static bool loopbook_is_over(loopevent_what what) {
    return what == LOOPEVENT_ASIDE || what == LOOPEVENT_DONE || what == LOOPEVENT_NO;
}

static bool loopbook_is_seen(loopevent_what what) {
    return what == LOOPEVENT_ASIDE || what == LOOPEVENT_NO;
}

static void loopbook_count(loopbook *book, loopbook_ticket *ticket, const loopevent *event) {
    const loopevent_what what = event->what;
    if (what == LOOPEVENT_PRESSED) ticket->presses++;
    if (what == LOOPEVENT_QUEUED) ticket->queues++;
    if (what == LOOPEVENT_NO) ticket->nos++;
    if (what == LOOPEVENT_YES) ticket->read = true;
    if (what == LOOPEVENT_YES || event->flag[LOOPEVENT_BAD] == LOOPEVENT_TRUE) loopbook_result(book, what != LOOPEVENT_YES);
    if (loopbook_is_over(what)) loopbook_run_ends(book, ticket->run, event->when);
    if (loopbook_is_seen(what) && ticket->run > 0) loopbook_see(book, ticket->run);
}

static void loopbook_saw_work(loopbook *book, const loopbook_ticket *ticket, loopevent_what what) {
    const bool judged = what == LOOPEVENT_ASKED_READING || what == LOOPEVENT_NO || what == LOOPEVENT_ASIDE;
    if (judged && ticket->state == LOOPBOOK_WORKS) book->not_ready = 0;
}

static void loopbook_wish(loopbook_ticket *ticket, const loopevent *event) {
    if (event->what == LOOPEVENT_NO) looptext_fit(ticket->wish, sizeof ticket->wish, event->text[LOOPEVENT_NOTE]);
}

static bool loopbook_moved(loopbook *book, loopbook_ticket *ticket, const loopevent *event) {
    if (event->number[LOOPEVENT_PULL_NUMBER] > 0) ticket->pull = event->number[LOOPEVENT_PULL_NUMBER];
    if (event->number[LOOPEVENT_READERS] > 0) ticket->readers = event->number[LOOPEVENT_READERS];
    if (event->flag[LOOPEVENT_CLOSES] != LOOPEVENT_NOT_SAID) ticket->closes = event->flag[LOOPEVENT_CLOSES] == LOOPEVENT_TRUE;
    if (event->text[LOOPEVENT_WHY].ptr != NULL) looptext_fit(ticket->why, sizeof ticket->why, event->text[LOOPEVENT_WHY]);
    loopbook_note(ticket, event);
    loopbook_wish(ticket, event);
    loopbook_answers(ticket, event);
    loopbook_saw_work(book, ticket, event->what);
    if (event->what == LOOPEVENT_NO) ticket->red = false;
    if (event->what == LOOPEVENT_DONE && loopbook_is_held(book, ticket->issue)) loopbook_drop_word(book, ticket->issue);
    ticket->state = loopbook_step_state(event->what);
    loopbook_count(book, ticket, event);
    return loopbook_take_names(ticket, event);
}

static bool loopbook_published(loopbook *book, loopbook_ticket *ticket, const loopevent *event) {
    (void)book;
    ticket->pull = event->number[LOOPEVENT_PULL_NUMBER];
    return true;
}

static bool loopbook_red(loopbook *book, loopbook_ticket *ticket, const loopevent *event) {
    loopevent told = *event;
    told.what = LOOPEVENT_NO;
    if (!loopbook_moved(book, ticket, &told)) return false;
    ticket->red = true;
    return true;
}

static bool loopbook_leaves(loopbook *book, loopbook_ticket *ticket, const loopevent *event) {
    (void)book;
    (void)event;
    ticket->leaving = true;
    return true;
}

static bool loopbook_left(loopbook *book, loopbook_ticket *ticket, const loopevent *event) {
    (void)book;
    (void)event;
    ticket->leaves = 0;
    return true;
}

static bool loopbook_rerun(loopbook *book, loopbook_ticket *ticket, const loopevent *event) {
    (void)book;
    ticket->reruns++;
    ticket->rerun_at = event->when;
    return true;
}

static bool loopbook_stopping(loopbook *book, loopbook_ticket *ticket, const loopevent *event) {
    (void)book;
    (void)event;
    ticket->stopping = true;
    return true;
}

static bool loopbook_retry(loopbook *book, loopbook_ticket *ticket, const loopevent *event) {
    const bool ours = ticket->ours;
    const int64_t open_run = ticket->open_run;
    (void)book;
    memset(ticket, 0, sizeof *ticket);
    ticket->issue = event->number[LOOPEVENT_ISSUE];
    ticket->readers = 1;
    ticket->ours = ours;
    ticket->open_run = open_run;
    return true;
}

static bool loopbook_labels(loopbook *book, loopbook_ticket *ticket, const loopevent *event) {
    (void)book;
    (void)event;
    ticket->labels = true;
    return true;
}

static bool loopbook_labelled(loopbook *book, loopbook_ticket *ticket, const loopevent *event) {
    (void)book;
    ticket->ours = event->flag[LOOPEVENT_ON] == LOOPEVENT_TRUE;
    ticket->labels = false;
    return true;
}

static bool loopbook_said(loopbook *book, loopbook_ticket *ticket, const loopevent *event) {
    const core_str_t word = event->text[LOOPEVENT_WORD_TEXT];
    const int64_t issue = event->number[LOOPEVENT_FOR];
    const bool frees = looptext_is(word, "free");
    (void)ticket;
    if (loopbook_is_held(book, issue) && !frees) return true;
    loopbook_drop_word(book, issue);
    if (frees) return true;
    if (book->words == LOOPBOOK_WORDS) return false;
    book->word[book->words] = (loopbook_word){.issue = issue, .first = looptext_is(word, "first"), .held = looptext_is(word, "hold")};
    book->words++;
    return true;
}

static bool loopbook_halt(loopbook *book, loopbook_ticket *ticket, const loopevent *event) {
    (void)ticket;
    looptext_fit(book->halt, sizeof book->halt, event->text[LOOPEVENT_WHY]);
    return true;
}

static bool loopbook_go(loopbook *book, loopbook_ticket *ticket, const loopevent *event) {
    (void)ticket;
    (void)event;
    book->halt[0] = '\0';
    book->results = 0;
    book->not_ready = 0;
    book->rest = 0;
    return true;
}

static bool loopbook_rest(loopbook *book, loopbook_ticket *ticket, const loopevent *event) {
    (void)ticket;
    if (event->number[LOOPEVENT_UNTIL] > book->rest) book->rest = event->number[LOOPEVENT_UNTIL];
    return true;
}

static const loopbook_step loopbook_steps[LOOPEVENT_WHATS] = {
    [LOOPEVENT_ASKED] = loopbook_asked,
    [LOOPEVENT_REFUSED] = loopbook_refused,
    [LOOPEVENT_STARTED] = loopbook_started,
    [LOOPEVENT_ENDED] = loopbook_ended,
    [LOOPEVENT_ASKED_READING] = loopbook_moved,
    [LOOPEVENT_ASIDE] = loopbook_moved,
    [LOOPEVENT_DONE] = loopbook_moved,
    [LOOPEVENT_YES] = loopbook_moved,
    [LOOPEVENT_NO] = loopbook_moved,
    [LOOPEVENT_PRESSED] = loopbook_moved,
    [LOOPEVENT_QUEUED] = loopbook_moved,
    [LOOPEVENT_PULL] = loopbook_moved,
    [LOOPEVENT_PUBLISHED] = loopbook_published,
    [LOOPEVENT_RERUN] = loopbook_rerun,
    [LOOPEVENT_STOPPING] = loopbook_stopping,
    [LOOPEVENT_RETRY] = loopbook_retry,
    [LOOPEVENT_LABELS] = loopbook_labels,
    [LOOPEVENT_LABELLED] = loopbook_labelled,
    [LOOPEVENT_WORD] = loopbook_said,
    [LOOPEVENT_HALT] = loopbook_halt,
    [LOOPEVENT_GO] = loopbook_go,
    [LOOPEVENT_REST] = loopbook_rest,
    [LOOPEVENT_TIDIED] = loopbook_tidied,
    [LOOPEVENT_DISCARDED] = loopbook_discarded,
    [LOOPEVENT_RED] = loopbook_red,
    [LOOPEVENT_LEAVES] = loopbook_leaves,
    [LOOPEVENT_LEFT] = loopbook_left,
    [LOOPEVENT_BESIDE] = loopbook_beside,
    [LOOPEVENT_KEPT] = loopbook_kept,
    [LOOPEVENT_TAKEN_BACK] = loopbook_taken_back,
};

bool loopbook_fold(loopbook *book, const loopevent *event) {
    const int64_t issue = event->number[LOOPEVENT_ISSUE];
    loopbook_ticket *ticket = issue > 0 ? loopbook_ticket_of(book, issue) : NULL;
    if (issue > 0 && ticket == NULL) return false;
    if (event->what >= LOOPEVENT_WHATS) return true;
    return loopbook_steps[event->what](book, ticket, event);
}
