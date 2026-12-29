#include "apps/factory/loop/book/looppick.h"

#include <stddef.h>
#include <string.h>

#include "apps/factory/loop/read/looptext.h"

enum { LOOPPICK_MINUTE = 60, LOOPPICK_DAY = 86400, LOOPPICK_RERUN_REST = 600, LOOPPICK_HOUR = 3600 };

typedef struct looppick_room {
    const char *before;
    int64_t amount;
    const char *after;
    bool open;
} looppick_room;

static bool looppick_refuse(core_buf_t *why, const looppick_room *room) {
    looptext_put(why, room->before);
    core_buf_put_u64(why, room->amount > 0 ? (uint64_t)room->amount : 0u);
    looptext_put(why, room->after);
    return false;
}

static int64_t looppick_at_work(const loopread_rows *rows) {
    int64_t count = 0;
    for (uint32_t index = 0; index < rows->count; index++) count += rows->row[index].works ? 1 : 0;
    return count;
}

static bool looppick_listed(const loopread_rows *rows, int64_t run) {
    for (uint32_t index = 0; index < rows->count; index++) {
        if (rows->row[index].run == (uint64_t)run) return true;
    }
    return false;
}

static bool looppick_is_newest(const loopread_rows *rows, int64_t run) {
    for (uint32_t index = 0; index < rows->count; index++) {
        if (rows->row[index].run > (uint64_t)run) return false;
    }
    return true;
}

static int64_t looppick_fresh(const loopread_rows *rows, const loopbook *book) {
    int64_t count = 0;
    for (uint32_t index = 0; index < book->tickets; index++) {
        const loopbook_ticket *ticket = &book->ticket[index];
        const bool is_new = ticket->state == LOOPBOOK_WORKS && !looppick_listed(rows, ticket->run);
        count += is_new && (!loopbook_is_held(book, ticket->issue) || looppick_is_newest(rows, ticket->run)) ? 1 : 0;
    }
    return count;
}

static bool looppick_is_checked(const loopread_rows *rows, const loopbook_ticket *ticket) {
    if (ticket->state != LOOPBOOK_WORKS) return false;
    for (uint32_t index = 0; index < rows->count; index++) {
        if (rows->row[index].run == (uint64_t)ticket->run) return !rows->row[index].works;
    }
    return false;
}

static int64_t looppick_checked(const loopread_rows *rows, const loopbook *book) {
    int64_t count = 0;
    for (uint32_t index = 0; index < book->tickets; index++) {
        const loopbook_ticket *ticket = &book->ticket[index];
        count += looppick_is_checked(rows, ticket) && !loopbook_is_held(book, ticket->issue) ? 1 : 0;
    }
    return count;
}

static int64_t looppick_waiting(const loopbook *book) {
    int64_t count = 0;
    for (uint32_t index = 0; index < book->tickets; index++) {
        const loopbook_state state = book->ticket[index].state;
        const bool lands = state == LOOPBOOK_PRESSED || state == LOOPBOOK_PULL || state == LOOPBOOK_QUEUED;
        const bool waits = lands || state == LOOPBOOK_READING || state == LOOPBOOK_YES;
        count += waits && !loopbook_is_held(book, book->ticket[index].issue) ? 1 : 0;
    }
    return count;
}

static int64_t looppick_unread(const loopbook *book) {
    int64_t count = 0;
    for (uint32_t index = 0; index < book->tickets; index++) {
        const loopbook_ticket *ticket = &book->ticket[index];
        count += ticket->state == LOOPBOOK_READING && !loopbook_is_held(book, ticket->issue) ? 1 : 0;
    }
    return count;
}

static int64_t looppick_today(const looppick_view *view, const loopbook *book) {
    return loopbook_starts_after(book, view->now - LOOPPICK_DAY);
}

static bool looppick_has_room(const looppick_view *view, const loopbook *book, core_buf_t *why) {
    const int64_t *limit = view->conf->number;
    const int64_t checked = looppick_checked(view->rows, book);
    const int64_t unread = looppick_unread(book) + checked;
    const int64_t waiting = looppick_waiting(book) + checked;
    const int64_t at_work = looppick_at_work(view->rows) + looppick_fresh(view->rows, book);
    const looppick_room rooms[] = {
        {"only ", view->disk_gb, " GB free on the disk", view->disk_gb >= limit[LOOPCONF_DISK_FLOOR]},
        {"only ", view->memory_gb, " GB of memory free", view->memory_gb >= limit[LOOPCONF_MEMORY_FLOOR]},
        {"all places are taken: ", limit[LOOPCONF_RUNS_AT_ONCE], "", at_work < limit[LOOPCONF_RUNS_AT_ONCE]},
        {"the factory has ", 0, " free places, it is asked again when a run has ended or after a short wait", view->now >= view->full_until},
        {"the budget of ", limit[LOOPCONF_STARTS_A_DAY], " runs in 24 hours is used", looppick_today(view, book) < limit[LOOPCONF_STARTS_A_DAY]},
        {"", unread, " patches wait for their reading", unread < view->conf->unread_at_once},
        {"", waiting, " finished pieces wait to be read or to land", waiting < limit[LOOPCONF_OPEN_AT_ONCE]},
    };
    for (size_t index = 0; index < sizeof rooms / sizeof rooms[0]; index++) {
        if (!rooms[index].open) return looppick_refuse(why, &rooms[index]);
    }
    return true;
}

bool looppick_may_start(const looppick_view *view, const loopbook *book, core_buf_t *why) {
    if (view->hold.len > 0) {
        looptext_put(why, "on hold: ");
        core_buf_put_str(why, view->hold);
        return false;
    }
    if (book->halt[0] != '\0') {
        looptext_put(why, "stopped by itself: ");
        looptext_put(why, book->halt);
        return false;
    }
    if (view->now < book->rest) {
        const looppick_room rest = {"rests for ", (book->rest - view->now + LOOPPICK_MINUTE - 1) / LOOPPICK_MINUTE, " min", false};
        return looppick_refuse(why, &rest);
    }
    return looppick_has_room(view, book, why);
}

static bool looppick_before(core_str_t left, core_str_t right) {
    const size_t length = left.len < right.len ? left.len : right.len;
    const int32_t order = length > 0 ? memcmp(left.ptr, right.ptr, length) : 0;
    return order < 0 || (order == 0 && left.len < right.len);
}

bool looppick_may_land(const loopconf *conf, core_str_t local, core_str_t deploy, core_buf_t *why) {
    for (uint32_t index = 0; index < conf->quiet_count; index++) {
        const loopconf_time *quiet = &conf->quiet[index];
        if (looppick_before(local, quiet->begin) || !looppick_before(local, quiet->end)) continue;
        looptext_put(why, "nothing lands from ");
        core_buf_put_str(why, quiet->begin);
        looptext_put(why, " to ");
        core_buf_put_str(why, quiet->end);
        return false;
    }
    if (conf->deploy.len == 0 || looptext_is(deploy, "success")) return true;
    if (looptext_is(deploy, "failure")) {
        looptext_put(why, "the last deploy is red");
        return false;
    }
    looptext_put(why, "the last deploy is not known to be good: ");
    if (deploy.len > 0) core_buf_put_str(why, deploy);
    else looptext_put(why, "no answer");
    return false;
}

typedef enum looppick_turn { LOOPPICK_BEGUN = 0, LOOPPICK_FIRST, LOOPPICK_FRESH, LOOPPICK_TURNS } looppick_turn;

static looppick_turn looppick_turn_of(loopbook *book, int64_t issue) {
    const loopbook_ticket *ticket = loopbook_find(book, issue);
    const loopbook_word *word = loopbook_word_of(book, issue);
    const loopbook_state state = ticket == NULL ? LOOPBOOK_NEW : ticket->state;
    if (word != NULL && !word->first) return LOOPPICK_TURNS;
    if (state == LOOPBOOK_AGAIN || state == LOOPBOOK_ASKED) return LOOPPICK_BEGUN;
    if (state != LOOPBOOK_NEW) return LOOPPICK_TURNS;
    return word != NULL ? LOOPPICK_FIRST : LOOPPICK_FRESH;
}

static bool looppick_taken(const loopread_rows *rows, int64_t issue) {
    for (uint32_t index = 0; rows != NULL && index < rows->count; index++) {
        if (rows->row[index].works && rows->row[index].issue == (uint64_t)issue) return true;
    }
    return false;
}

static void looppick_add(const looppick_view *view, loopbook *book, looppick_turn turn, looppick_list *list) {
    const int64_t issue = list->issue[list->count];
    if (looppick_turn_of(book, issue) == turn && !looppick_taken(view->rows, issue)) list->count++;
}

void looppick_next(const looppick_view *view, loopbook *book, looppick_list *list) {
    list->count = 0;
    for (looppick_turn turn = LOOPPICK_BEGUN; turn < LOOPPICK_TURNS; turn++) {
        for (uint32_t index = 0; index < view->order->count; index++) {
            list->issue[list->count] = view->order->ticket[index].issue;
            looppick_add(view, book, turn, list);
        }
        for (uint32_t index = 0; index < book->words; index++) {
            list->issue[list->count] = book->word[index].issue;
            if (book->word[index].first && !loopconf_in_order(view->order, book->word[index].issue)) looppick_add(view, book, turn, list);
        }
    }
}

static bool looppick_may_go(const looppick_view *view, loopbook *book, looppick_old *old) {
    const loopbook_ticket *ticket = loopbook_find(book, old->run->issue);
    const bool is_short = view->disk_gb < view->conf->old_run_disk_gb;
    bool newer;
    if (ticket == NULL || loopbook_is_held(book, ticket->issue)) return false;
    if (old->run->over == 0 || old->run->later > view->now) return false;
    if (!is_short && view->now - old->run->over < view->conf->old_run_hours * LOOPPICK_HOUR) return false;
    newer = ticket->run > old->run->run;
    old->needs_a_closed_issue = !newer && ticket->state == LOOPBOOK_ASIDE;
    return newer || ticket->state == LOOPBOOK_ASIDE || ticket->state == LOOPBOOK_DONE;
}

static bool looppick_is_older(const loopbook_run *run, const loopbook_run *best) {
    return run->over < best->over || (run->over == best->over && run->run < best->run);
}

bool looppick_old_run(const looppick_view *view, loopbook *book, looppick_old *old) {
    old->run = NULL;
    for (uint32_t index = 0; index < book->olds; index++) {
        looppick_old one = {.run = &book->old[index]};
        if (looppick_may_go(view, book, &one) && (old->run == NULL || looppick_is_older(one.run, old->run))) *old = one;
    }
    return old->run != NULL;
}

static uint32_t looppick_readers(const looppick_verdicts *verdicts) {
    uint32_t count = 0;
    for (uint32_t index = 0; index < verdicts->count; index++) {
        const core_str_t reader = verdicts->verdict[index].reader;
        bool counts = looptext_is_name(reader);
        for (uint32_t before = 0; before < index; before++) counts = counts && !core_str_eq(reader, verdicts->verdict[before].reader);
        count += counts ? 1u : 0u;
    }
    return count;
}

looppick_answer looppick_verdict_step(const loopbook_ticket *ticket, const looppick_verdicts *verdicts) {
    for (uint32_t index = 0; index < verdicts->count; index++) {
        if (ticket->digest[0] == '\0' || !looptext_is(verdicts->verdict[index].digest, ticket->digest)) return LOOPPICK_OTHER;
    }
    for (uint32_t index = 0; index < verdicts->count; index++) {
        if (!looptext_is(verdicts->verdict[index].word, "yes")) return LOOPPICK_NO;
    }
    return verdicts->count > 0 && looppick_readers(verdicts) >= ticket->readers ? LOOPPICK_YES : LOOPPICK_WAIT;
}

static bool looppick_moved(const loopbook_ticket *ticket, const loopgithub_pull *pull) {
    if (ticket->tree[0] != '\0') {
        if (!looptext_is(pull->tree, ticket->tree)) return true;
        if (pull->parents != 1u || !looptext_is(pull->parent[0], ticket->base)) return true;
    }
    return ticket->head[0] != '\0' && !looptext_is(pull->head, ticket->head);
}

looppick_step looppick_pull_step(const loopbook_ticket *ticket, const loopgithub_pull *pull, int64_t reruns, int64_t now) {
    if (looptext_is(pull->state, "MERGED")) return LOOPPICK_DONE;
    if (looptext_is(pull->state, "CLOSED")) return LOOPPICK_PERSON;
    if (looppick_moved(ticket, pull)) return LOOPPICK_MOVED;
    if (pull->conflict) return LOOPPICK_CONFLICT;
    if (pull->red) {
        if (now - ticket->rerun_at < LOOPPICK_RERUN_REST) return LOOPPICK_STAY;
        return ticket->reruns < reruns ? LOOPPICK_RERUN : LOOPPICK_RED;
    }
    return pull->green && !pull->queued ? LOOPPICK_QUEUE : LOOPPICK_STAY;
}
