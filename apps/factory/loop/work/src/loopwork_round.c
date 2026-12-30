#include <string.h>

#include "apps/factory/loop/read/looptext.h"
#include "apps/factory/loop/work/src/loopwork_parts.h"

enum { LOOPWORK_TICKET_SAID = 150, LOOPWORK_ALL_SAID = 600, LOOPWORK_HANGS_MS = 1200000, LOOPWORK_UNTOLD_MS = 120000 };

typedef bool (*loopwork_step)(loopwork *work, loopbook_ticket *ticket);

static bool loopwork_at_asked(loopwork *work, loopbook_ticket *ticket) {
    for (uint32_t index = 0; index < work->rows.count; index++) {
        const loopread_row *row = &work->rows.row[index];
        if (row->issue != (uint64_t)ticket->issue || loopbook_has_seen(&work->book, (int64_t)row->run)) continue;
        if (row->run <= (uint64_t)work->conf.number[LOOPCONF_SINCE]) continue;
        loopwork_event(work, LOOPEVENT_STARTED, ticket)->number[LOOPEVENT_RUN] = (int64_t)row->run;
        return loopwork_tell(work);
    }
    return true;
}

static core_str_t loopwork_run_state(const loopwork *work) {
    return work->seen ? work->view.state : core_str_from_cstr("gone");
}

static bool loopwork_ask_aside(loopwork *work, const loopbook_ticket *ticket, looprules_kind kind) {
    loopwork_begin_ask(work, "ASIDE", ticket);
    looptext_put(&work->asks, " run ");
    core_buf_put_u64(&work->asks, (uint64_t)ticket->run);
    looptext_put(&work->asks, ": ");
    looptext_put(&work->asks, looprules_name(kind));
    looptext_put(&work->asks, " (");
    core_buf_put_str(&work->asks, loopwork_run_state(work));
    looptext_put(&work->asks, ")");
    if (ticket->ends > LOOPBOOK_ENDS) {
        looptext_put(&work->asks, ", ");
        core_buf_put_u64(&work->asks, ticket->ends);
        looptext_put(&work->asks, " runs of this ticket have ended, whatever their reasons");
    }
    return loopwork_ask(work);
}

static bool loopwork_say_halt(loopwork *work, const char *why) {
    loopwork_event(work, LOOPEVENT_HALT, NULL)->text[LOOPEVENT_WHY] = core_str_from_cstr(why);
    return loopwork_tell(work);
}

static bool loopwork_say_not_ready(loopwork *work, const loopbook_ticket *ticket) {
    static const char why[] = "three runs ended with 66 before their agent started and none between them reached its agent: "
                              "the machine is not ready for this project";
    if (work->book.halt[0] == '\0' && !loopwork_say_halt(work, why)) return false;
    loopwork_begin_ask(work, "PERSON", ticket);
    looptext_put(&work->asks, ": ");
    looptext_put(&work->asks, why);
    looptext_put(&work->asks, "; give it what the boxes of the project need, then `go`");
    return loopwork_ask(work);
}

static bool loopwork_ask_machine(loopwork *work, const loopbook_ticket *ticket) {
    loopwork_begin_ask(work, "PERSON", ticket);
    looptext_put(&work->asks, ": ");
    core_buf_put_u64(&work->asks, ticket->machines);
    looptext_put(&work->asks, " of its runs ended with 66 before their agent started, it is set aside; give the machine what its boxes need, then `retry ");
    core_buf_put_u64(&work->asks, (uint64_t)ticket->issue);
    core_buf_put_char(&work->asks, '`');
    return loopwork_ask(work);
}

static bool loopwork_after_66(loopwork *work, const loopbook_ticket *ticket, looprules_then then) {
    const bool machine = looprules_rule(LOOPRULES_MACHINE, ticket->machines - 1u).then == LOOPRULES_ASIDE;
    if (then == LOOPRULES_ASIDE && !(machine ? loopwork_ask_machine(work, ticket) : loopwork_ask_aside(work, ticket, LOOPRULES_MACHINE))) return false;
    return !loopbook_machine_is_down(&work->book) || loopwork_say_not_ready(work, ticket);
}

static bool loopwork_after_end(loopwork *work, const loopbook_ticket *ticket, looprules_kind kind, looprules_then then) {
    if (kind == LOOPRULES_MACHINE) return loopwork_after_66(work, ticket, then);
    if (then == LOOPRULES_STOP && !loopwork_say_halt(work, "the sign-in of the agent failed again and again")) return false;
    return (then != LOOPRULES_STOP && then != LOOPRULES_ASIDE) || loopwork_ask_aside(work, ticket, kind);
}

static const char *loopwork_then(looprules_then then) {
    if (then == LOOPRULES_ON) return "no";
    return then == LOOPRULES_STOP || then == LOOPRULES_ASIDE ? "aside" : "again";
}

static bool loopwork_say_ended(loopwork *work, const loopbook_ticket *ticket, looprules_kind kind) {
    const looprules_next after = looprules_rule(kind, loopbook_so_far(ticket, kind));
    core_buf_t note;
    loopevent *event;
    if (after.then == LOOPRULES_ON && !loopwork_steps_note(work, ticket, &note)) return loopwork_no_issue(work, ticket);
    event = loopwork_event(work, LOOPEVENT_ENDED, ticket);
    if (after.then == LOOPRULES_ON) event->text[LOOPEVENT_NOTE] = core_buf_str(&note);
    event->number[LOOPEVENT_RUN] = ticket->run;
    event->number[LOOPEVENT_WAIT] = after.wait;
    event->number[LOOPEVENT_SECONDS] = work->seen ? (int64_t)work->view.seconds : 0;
    event->text[LOOPEVENT_KIND] = core_str_from_cstr(looprules_name(kind));
    event->text[LOOPEVENT_THEN] = core_str_from_cstr(loopwork_then(after.then));
    event->text[LOOPEVENT_STATE] = loopwork_run_state(work);
    event->text[LOOPEVENT_CAUSE] = work->seen ? work->view.cause : core_str_from_cstr("");
    event->flag[LOOPEVENT_BAD] = loopevent_flag_of(after.bad);
    if (work->seen && work->view.agent) event->flag[LOOPEVENT_AGENT] = LOOPEVENT_TRUE;
    return loopwork_tell(work) && loopwork_after_end(work, ticket, kind, after.then);
}

static void loopwork_note_end(loopwork *work, const loopbook_ticket *ticket) {
    loopwork_clock *clock = &work->ended[ticket - work->book.ticket];
    const int64_t now = work->world->ops->now_ms(work->world->context);
    if (clock->run != ticket->run) *clock = (loopwork_clock){.run = ticket->run, .from_ms = now};
    clock->last_ms = now;
}

int64_t loopwork_since_end(loopwork *work, const loopbook_ticket *ticket) {
    const loopwork_clock *clock = &work->ended[ticket - work->book.ticket];
    loopwork_note_end(work, ticket);
    return clock->last_ms - clock->from_ms;
}

void loopwork_wait_on(loopwork *work, const loopbook_ticket *ticket) {
    loopwork_clock *clock = &work->ended[ticket - work->book.ticket];
    const loopwork_clock before = *clock;
    loopwork_note_end(work, ticket);
    if (before.run == ticket->run) clock->from_ms += clock->last_ms - before.last_ms;
}

static bool loopwork_is_untold(loopwork *work, const loopbook_ticket *ticket) {
    return work->seen && work->view.untold && loopwork_since_end(work, ticket) < LOOPWORK_UNTOLD_MS;
}

static bool loopwork_has_patch(looprules_kind kind) {
    return kind == LOOPRULES_PUBLISHED || kind == LOOPRULES_GOOD || kind == LOOPRULES_PUBLISH;
}

static bool loopwork_at_works(loopwork *work, loopbook_ticket *ticket) {
    looprules_kind kind;
    if (!loopwork_look_at(work, ticket->run)) return false;
    if (loopwork_is_untold(work, ticket)) return true;
    kind = loopwork_ending(work);
    if (kind == LOOPRULES_PERSON && ticket->stopping) kind = LOOPRULES_LOST;
    if (kind == LOOPRULES_WORKS) return true;
    if (kind == LOOPRULES_PUBLISHED && !loopwork_checks_first(work, ticket)) return loopwork_ask_reading(work, ticket);
    if (loopwork_has_patch(kind)) return loopwork_check(work, ticket);
    return loopwork_say_ended(work, ticket, kind);
}

static bool loopwork_at_aside(loopwork *work, loopbook_ticket *ticket) {
    return loopwork_mark(work, ticket, false);
}

static const loopwork_step loopwork_steps[LOOPBOOK_STATES] = {
    [LOOPBOOK_ASKED] = loopwork_at_asked,     [LOOPBOOK_WORKS] = loopwork_at_works, [LOOPBOOK_ASIDE] = loopwork_at_aside,
    [LOOPBOOK_READING] = loopwork_at_reading, [LOOPBOOK_NO] = loopwork_at_no,       [LOOPBOOK_YES] = loopwork_at_yes,
    [LOOPBOOK_PRESSED] = loopwork_at_pressed, [LOOPBOOK_PULL] = loopwork_at_pull,   [LOOPBOOK_QUEUED] = loopwork_at_pull,
};

static bool loopwork_is_order(loopevent_what what) {
    return what == LOOPEVENT_WORD || what == LOOPEVENT_RETRY || what == LOOPEVENT_GO;
}

static bool loopwork_take_orders(loopwork *work, core_str_t text) {
    core_str_t line;
    bool good = true;
    while (looptext_line(&text, &line)) {
        if (core_str_trim(line).len == 0) continue;
        if (!loopevent_read_order(loopwork_arena(work, LOOPWORK_EVENT), line, &work->event) || !loopwork_is_order(work->event.what)) {
            good = loopwork_fail(work, "an order cannot be read", line);
        } else if (!loopwork_tell(work)) {
            return false;
        }
    }
    return work->world->home.ops->remove(work->world->home.ctx, core_str_from_cstr("orders.now")) == PORTS_KFS_OK && good;
}

static bool loopwork_read_orders(loopwork *work, core_str_t *text) {
    if (!loopwork_file(work, &work->world->home, "orders.now", text)) return false;
    if (text->ptr == NULL) return true;
    if (looptext_copy(work->patch, sizeof work->patch, *text)) {
        text->ptr = work->patch;
        return true;
    }
    return loopwork_fail(work, "too many orders", (core_str_t){NULL, 0});
}

static bool loopwork_orders(loopwork *work) {
    core_str_t text;
    if (!loopwork_read_orders(work, &text)) return false;
    if (text.ptr != NULL && !loopwork_take_orders(work, text)) return false;
    if (!loopwork_file(work, &work->world->home, "orders", &text)) return false;
    if (text.ptr == NULL) return true;
    if (!work->world->ops->move(work->world->context, "orders", "orders.now")) return loopwork_fail(work, "cannot take the orders", text);
    return loopwork_read_orders(work, &text) && (text.ptr == NULL || loopwork_take_orders(work, text));
}

static bool loopwork_read_rows(loopwork *work) {
    const loopwork_wish wish = {0};
    if (!loopwork_factory(work, "runs", &wish)) return false;
    if (work->answer.code != 0) return loopwork_fail(work, "runs", work->answer.out);
    if (!looptext_copy(work->runs_text, sizeof work->runs_text, work->answer.out)) return loopwork_fail(work, "runs", core_str_from_cstr("too long"));
    return loopread_runs((core_str_t){work->runs_text, work->answer.out.len}, (uint64_t)work->conf.project, &work->rows)
           || loopwork_fail(work, "runs", core_str_from_cstr("too many lines"));
}

static looppick_view loopwork_view(const loopwork *work) {
    const uint32_t at_work = loopread_count_working(core_str_from_cstr(work->runs_text));
    const int64_t full_until = at_work < work->state.at_work ? 0 : work->state.full_until;
    return (looppick_view){.conf = &work->conf,
                           .order = &work->order,
                           .rows = &work->rows,
                           .hold = core_str_from_cstr(work->hold),
                           .now = loopwork_now(work),
                           .full_until = full_until,
                           .at_work = at_work};
}

static bool loopwork_look(loopwork *work) {
    loopworld_room room;
    core_str_t text;
    if (!loopwork_read_rows(work) || !loopwork_file(work, &work->world->home, "tickets.json", &text)) return false;
    if (!loopconf_read_order(loopwork_arena(work, LOOPWORK_ORDER), text, &work->order)) {
        return loopwork_fail(work, "cannot be read", core_str_from_cstr("tickets.json"));
    }
    if (!work->world->ops->room(work->world->context, work->conf.text[LOOPCONF_DISK], &room)) {
        return loopwork_fail(work, "the room is not known", work->conf.text[LOOPCONF_DISK]);
    }
    loopwork_note_hold(work);
    work->state = loopwork_view(work);
    work->state.disk_gb = room.disk_gb;
    work->state.memory_gb = room.memory_gb;
    return true;
}

static int64_t loopwork_newest(const loopwork *work, uint64_t issue) {
    uint64_t newest = 0;
    for (uint32_t index = 0; index < work->rows.count; index++) {
        if (work->rows.row[index].issue == issue && work->rows.row[index].run > newest) newest = work->rows.row[index].run;
    }
    return (int64_t)newest;
}

static bool loopwork_adopt(loopwork *work) {
    for (uint32_t index = work->rows.count; index > 0; index--) {
        const loopread_row *row = &work->rows.row[index - 1u];
        const int64_t issue = (int64_t)row->issue;
        if (row->run <= (uint64_t)work->conf.number[LOOPCONF_SINCE] || !loopconf_in_order(&work->order, issue)) continue;
        if (loopbook_find(&work->book, issue) != NULL || loopbook_has_seen(&work->book, (int64_t)row->run)) continue;
        loopwork_event(work, LOOPEVENT_STARTED, NULL)->number[LOOPEVENT_ISSUE] = issue;
        work->event.number[LOOPEVENT_RUN] = loopwork_newest(work, row->issue);
        work->event.flag[LOOPEVENT_FOUND] = LOOPEVENT_TRUE;
        if (!loopwork_tell(work)) return false;
    }
    return true;
}

static bool loopwork_end_runs(loopwork *work) {
    if (!looptext_is(work->state.hold, looprules_ends_runs)) return true;
    for (uint32_t index = 0; index < work->book.tickets; index++) {
        const loopbook_ticket *ticket = &work->book.ticket[index];
        const loopwork_wish wish = {.run = ticket->run};
        if (ticket->state != LOOPBOOK_WORKS || ticket->stopping) continue;
        if (!loopwork_tell_plain(work, LOOPEVENT_STOPPING, ticket) || !loopwork_factory(work, "stop", &wish)) return false;
    }
    return true;
}

static const size_t LOOPWORK_TROUBLE_RESERVE_FACTOR = 2u;

static void loopwork_add_trouble(loopwork *work, core_buf_t *troubles, int64_t issue) {
    if (core_buf_len(troubles) + LOOPWORK_TROUBLE_RESERVE_FACTOR * LOOPWORK_WHY_BYTES > sizeof work->troubles) return;
    looptext_put(troubles, "; #");
    core_buf_put_u64(troubles, (uint64_t)issue);
    looptext_put(troubles, ": ");
    core_buf_put_str(troubles, looptext_cut(core_str_from_cstr(work->trouble), LOOPWORK_TICKET_SAID));
}

static void loopwork_say_looks(loopwork *work, int64_t issue) {
    loopwork_begin_words(work, "looks at #");
    core_buf_put_u64(&work->words, (uint64_t)issue);
    loopwork_alive(work, "on", core_buf_str(&work->words));
}

static void loopwork_add_clean(loopwork *work, core_buf_t *troubles, const char *words) {
    looptext_put(troubles, words);
    core_buf_put_str(troubles, looptext_cut(core_str_from_cstr(work->trouble), LOOPWORK_TICKET_SAID));
}

static bool loopwork_ask_hang(loopwork *work, const loopbook_ticket *ticket) {
    loopwork_begin_ask(work, "HANG", ticket);
    looptext_put(&work->asks, ": ");
    core_buf_put_str(&work->asks, looptext_cut(core_str_from_cstr(work->trouble), LOOPWORK_TICKET_SAID));
    return loopwork_ask(work);
}

static void loopwork_mark_stuck(loopwork *work, uint32_t index, bool goes_on) {
    if (goes_on) {
        work->stuck_ms[index] = 0;
        work->said_stuck[index] = false;
    } else if (work->stuck_ms[index] == 0) {
        work->stuck_ms[index] = work->world->ops->now_ms(work->world->context);
    }
}

static bool loopwork_is_stuck(const loopwork *work, uint32_t index) {
    const int64_t now = work->world->ops->now_ms(work->world->context);
    return work->stuck_ms[index] != 0 && now - work->stuck_ms[index] >= LOOPWORK_HANGS_MS;
}

static void loopwork_watch(loopwork *work, uint32_t index, bool goes_on) {
    const bool looked = goes_on ? !work->rested : !work->quiet;
    if (looked) loopwork_mark_stuck(work, index, goes_on);
    if (!loopwork_is_stuck(work, index) || (!looked && !work->said_stuck[index])) return;
    if (work->hangs == 0) work->hangs = work->book.ticket[index].issue;
    if (!work->said_stuck[index]) work->said_stuck[index] = loopwork_ask_hang(work, &work->book.ticket[index]);
}

static bool loopwork_go_on(loopwork *work, loopbook_ticket *ticket) {
    loopbook_state state;
    if (loopwork_steps[ticket->state] == NULL) return true;
    if (!loopwork_leave_pull(work, ticket)) return false;
    state = ticket->state;
    return loopwork_steps[state] == NULL || loopwork_steps[state](work, ticket);
}

static bool loopwork_visit(loopwork *work, loopbook_ticket *ticket) {
    bool goes_on;
    if (loopbook_is_held(&work->book, ticket->issue)) {
        return ticket->state == LOOPBOOK_ASKED ? loopwork_at_asked(work, ticket) : loopwork_at_held(work, ticket);
    }
    goes_on = loopwork_go_on(work, ticket) || work->held;
    return loopwork_withdraw(work, ticket) && goes_on;
}

static bool loopwork_hears(loopwork *work, core_buf_t *troubles) {
    if (loopwork_orders(work)) return true;
    loopwork_add_clean(work, troubles, "; orders: ");
    return false;
}

static bool loopwork_needs_a_visit(const loopwork *work, const loopbook_ticket *ticket) {
    return loopwork_steps[ticket->state] != NULL || ticket->open_run != 0 || loopbook_is_held(&work->book, ticket->issue);
}

static void loopwork_walk(loopwork *work, core_buf_t *troubles) {
    const uint32_t count = work->book.tickets;
    work->hangs = 0;
    work->unchecked = 0;
    for (uint32_t index = 0; index < count; index++) {
        loopbook_ticket *ticket = &work->book.ticket[index];
        bool goes_on;
        work->held = false;
        work->rested = false;
        work->quiet = false;
        work->box.said[0] = '\0';
        if (!loopwork_needs_a_visit(work, ticket)) continue;
        if (!loopwork_hears(work, troubles)) return;
        loopwork_say_looks(work, ticket->issue);
        goes_on = loopwork_visit(work, ticket);
        if (!goes_on) loopwork_add_trouble(work, troubles, ticket->issue);
        loopwork_watch(work, index, goes_on);
    }
}

static void loopwork_name_state(loopwork *work, core_buf_t *into) {
    const int64_t late = loopbook_late(&work->book, loopwork_now(work), work->conf.reading_minutes);
    if (work->book.halt[0] != '\0') {
        looptext_put(into, "stopped");
    } else if (loopwork_read_hold(work)) {
        looptext_put(into, "hold");
    } else if (late > 0) {
        looptext_put(into, "late: run ");
        core_buf_put_u64(into, (uint64_t)late);
        looptext_put(into, " waits for its reading");
    } else if (work->hangs > 0) {
        looptext_put(into, "hangs: ");
        loopwork_put_issue(into, work->hangs);
    } else {
        looptext_put(into, "on");
    }
}

static void loopwork_put_unknown(const loopwork *work, core_buf_t *into) {
    if (work->unknown_neighbour == 0) return;
    looptext_put(into, "; the files are not known of ");
    loopwork_put_issue(into, work->unknown_neighbour);
}

static void loopwork_put_unchecked(const loopwork *work, core_buf_t *into) {
    if (work->unchecked == 0) return;
    looptext_put(into, "; finished runs that wait for their checks: ");
    core_buf_put_u64(into, work->unchecked);
}

static void loopwork_put_clearing(const loopwork *work, core_buf_t *into) {
    if (work->clean.clearing == 0) return;
    looptext_put(into, "; clears the build output of run ");
    core_buf_put_u64(into, (uint64_t)work->clean.clearing);
}

static void loopwork_finish(loopwork *work, core_str_t troubles) {
    core_buf_t into;
    core_buf_t state;
    core_str_t all;
    char name[LOOPBOOK_ID_BYTES];
    work->held = false;
    work->unknown_neighbour = 0;
    if (!loopwork_orders(work) || !loopwork_start(work)) looptext_fit(work->why, sizeof work->why, core_str_from_cstr(work->held ? "on hold" : work->trouble));
    CORE_BUF_START(&into, work->patch);
    looptext_put(&into, work->why);
    loopwork_put_unknown(work, &into);
    loopwork_put_unchecked(work, &into);
    loopwork_put_clearing(work, &into);
    core_buf_put_str(&into, troubles);
    all = core_buf_str(&into);
    if (looptext_begins(all, "; ")) all = looptext_rest(all, strlen("; "));
    CORE_BUF_START(&state, name);
    loopwork_name_state(work, &state);
    loopwork_alive(work, core_buf_cstr(&state), looptext_cut(all, LOOPWORK_ALL_SAID));
}

void loopwork_round(loopwork *work) {
    core_buf_t troubles;
    if (!loopwork_orders(work) || !loopwork_look(work) || !loopwork_adopt(work) || !loopwork_end_runs(work)) {
        loopwork_alive(work, "waits", core_str_from_cstr(work->trouble));
        return;
    }
    CORE_BUF_START(&troubles, work->troubles);
    if (!loopwork_clean(work)) loopwork_add_clean(work, &troubles, "; clean-up: ");
    work->held = false;
    if (!loopwork_drop_run(work) && !work->held) loopwork_add_clean(work, &troubles, "; old runs: ");
    loopwork_walk(work, &troubles);
    loopwork_finish(work, core_buf_str(&troubles));
}
