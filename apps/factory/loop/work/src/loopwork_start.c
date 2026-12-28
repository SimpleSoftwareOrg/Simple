#include <string.h>

#include "apps/factory/loop/read/looptext.h"
#include "apps/factory/loop/work/src/loopwork_parts.h"

enum { LOOPWORK_LATER_SECONDS = 600, LOOPWORK_SOON_SECONDS = 60, LOOPWORK_WAITS = 3, LOOPWORK_FAILURES = 2 };

typedef enum loopwork_turn { LOOPWORK_NEXT = 0, LOOPWORK_BEGIN, LOOPWORK_BROKEN } loopwork_turn;

typedef struct loopwork_waits {
    core_buf_t text;
    uint32_t count;
    uint32_t failures;
} loopwork_waits;

static void loopwork_add_wait(loopwork_waits *waits, int64_t issue, const char *why) {
    if (waits->count < LOOPWORK_WAITS) {
        looptext_put(&waits->text, waits->count == 0 ? "no ticket can start; " : "; ");
        loopwork_put_issue(&waits->text, issue);
        looptext_put(&waits->text, ": ");
        looptext_put(&waits->text, why);
    }
    waits->count++;
}

static bool loopwork_is_open(loopwork *work, const loopissue_need *need, bool *open) {
    core_str_t state;
    loopwork_github(work, "issue view");
    loopcommand_add_number(&work->command, "", (int64_t)need->number);
    loopcommand_add_words(&work->command, "-R");
    loopcommand_add(&work->command, need->repo);
    loopcommand_add_words(&work->command, "--json state");
    if (!loopwork_call(work)) return false;
    if (!loopgithub_read_state(loopwork_arena(work, LOOPWORK_SMALL), work->answer.out, &state)) {
        return loopwork_fail(work, "the answer of GitHub cannot be read", core_str_from_cstr("state"));
    }
    *open = looptext_is(state, "OPEN");
    return true;
}

static void loopwork_say_need(loopwork *work, const loopissue_need *need) {
    loopwork_begin_words(work, "it comes after ");
    if (!core_str_eq(need->repo, work->conf.text[LOOPCONF_REPO])) core_buf_put_str(&work->words, need->repo);
    loopwork_put_issue(&work->words, (int64_t)need->number);
}

static bool loopwork_waits_for(loopwork *work, loopissue_fit *fit) {
    loopissue_read_needs(work->issue.body, work->conf.text[LOOPCONF_REPO], &work->needs);
    for (uint32_t index = 0; index < work->needs.count; index++) {
        bool open = false;
        if (!loopwork_is_open(work, &work->needs.need[index], &open)) return false;
        if (!open) continue;
        loopwork_say_need(work, &work->needs.need[index]);
        *fit = LOOPISSUE_LATER;
        return true;
    }
    if (!work->needs.cut) return true;
    loopwork_begin_words(work, "it names too many tickets that come first");
    *fit = LOOPISSUE_LATER;
    return true;
}

static bool loopwork_is_beside(loopwork *work) {
    const loopissue_neighbours neighbours = {work->neighbour, work->neighbours};
    const loopissue_pull *pull = loopissue_waits_for_pull(&work->issue, &work->pulls, &work->words);
    const loopissue_neighbour *neighbour;
    if (pull != NULL) {
        work->cause = loopwork_cause_of_pull(work, pull);
        return true;
    }
    neighbour = loopissue_waits_for_neighbour(&work->issue, &neighbours, &work->words);
    if (neighbour == NULL) return false;
    work->cause = loopwork_cause_of_ticket(work, neighbour->issue);
    return true;
}

static bool loopwork_fits(loopwork *work, int64_t issue, loopissue_fit *fit) {
    const loopbook_ticket *ticket = loopbook_find(&work->book, issue);
    const bool ours = ticket != NULL && (ticket->ours || ticket->labels);
    work->cause = (loopwork_cause){0};
    loopwork_read_neighbours(work);
    if (!loopwork_read_issue(work, issue)) return false;
    loopwork_begin_words(work, "");
    *fit = loopissue_judge(&work->issue, &work->conf, ours, &work->words);
    if (*fit != LOOPISSUE_FITS) return true;
    if (!loopwork_is_beside(work)) return loopwork_waits_for(work, fit);
    *fit = LOOPISSUE_LATER;
    return true;
}

static bool loopwork_aside_issue(loopwork *work, int64_t issue) {
    loopevent *event = loopwork_event(work, LOOPEVENT_ASIDE, NULL);
    event->number[LOOPEVENT_ISSUE] = issue;
    event->text[LOOPEVENT_WHY] = core_buf_str(&work->words);
    return loopwork_tell(work);
}

static loopwork_turn loopwork_try_later(loopwork *work, int64_t issue, int64_t seconds, loopwork_waits *waits) {
    loopwork_set_wait(work, issue, seconds, core_buf_str(&work->words));
    loopwork_waiting(work, issue)->cause = work->cause;
    loopwork_add_wait(waits, issue, core_buf_cstr(&work->words));
    return LOOPWORK_NEXT;
}

static loopwork_turn loopwork_try_failed(loopwork *work, int64_t issue, loopwork_waits *waits) {
    waits->failures += work->unreadable ? 0u : 1u;
    if (waits->failures > LOOPWORK_FAILURES) return LOOPWORK_BROKEN;
    loopwork_begin_words(work, work->trouble);
    return loopwork_try_later(work, issue, work->unreadable ? LOOPWORK_LATER_SECONDS : LOOPWORK_SOON_SECONDS, waits);
}

static bool loopwork_goes_on_waiting(loopwork *work, loopwork_wait *wait) {
    if (!loopwork_is_not_listed(work, &wait->cause)) return false;
    loopwork_meet_cause(work, &wait->cause);
    return true;
}

static loopwork_turn loopwork_try_waits(const loopwork_wait *wait, loopwork_waits *waits) {
    loopwork_add_wait(waits, wait->issue, wait->why);
    return LOOPWORK_NEXT;
}

static loopwork_turn loopwork_try_anew(loopwork *work, int64_t issue, loopwork_waits *waits) {
    loopissue_fit fit = LOOPISSUE_FITS;
    work->unreadable = false;
    if (!loopwork_fits(work, issue, &fit)) return loopwork_try_failed(work, issue, waits);
    if (fit == LOOPISSUE_FITS) return LOOPWORK_BEGIN;
    if (fit == LOOPISSUE_NEVER) return loopwork_aside_issue(work, issue) ? LOOPWORK_NEXT : LOOPWORK_BROKEN;
    return loopwork_try_later(work, issue, LOOPWORK_LATER_SECONDS, waits);
}

static loopwork_turn loopwork_try(loopwork *work, int64_t issue, loopwork_waits *waits) {
    loopwork_wait *wait = loopwork_waiting(work, issue);
    const bool kept = wait->issue == issue && wait->until > loopwork_now(work);
    if (kept && !loopwork_has_moved(work, &wait->cause)) return loopwork_try_waits(wait, waits);
    if (!loopwork_see_pulls(work)) return LOOPWORK_BROKEN;
    if (kept && loopwork_goes_on_waiting(work, wait)) return loopwork_try_waits(wait, waits);
    return loopwork_try_anew(work, issue, waits);
}

static bool loopwork_say_waits(loopwork *work, loopwork_waits *waits) {
    if (waits->count == 0) looptext_put(&waits->text, "the list is empty");
    looptext_fit(work->why, sizeof work->why, core_buf_str(&waits->text));
    return true;
}

bool loopwork_start(loopwork *work) {
    loopwork_waits waits = {.count = 0, .failures = 0};
    core_buf_t why;
    (void)core_buf_init(&why, work->why, sizeof work->why);
    if (!looppick_may_start(&work->state, &work->book, &why)) return true;
    (void)core_buf_init(&waits.text, work->patch, sizeof work->patch);
    work->pulls_known = false;
    work->neighbours_known = false;
    looppick_next(&work->state, &work->book, &work->next);
    for (uint32_t index = 0; index < work->next.count; index++) {
        const loopwork_turn turn = loopwork_try(work, work->next.issue[index], &waits);
        if (turn == LOOPWORK_BROKEN) return false;
        if (turn == LOOPWORK_BEGIN) return loopwork_begin(work, work->next.issue[index]);
    }
    return loopwork_say_waits(work, &waits);
}
