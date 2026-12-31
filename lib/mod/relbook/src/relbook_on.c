#include <stddef.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/mod/relbook/src/relbook_glue.h"

enum { ACTIONS_MOST = EV_MAX_MOST - 1 };

typedef struct relbook_work {
    relbook_desk *desk;
    const relbook_table *table;
    const ev_head *head;
    ev_out *out;
    uint64_t ready;
    uint32_t ready_project;
    uint32_t acts;
} relbook_work;

static bool open_work(relbook_work *work, const ev_view *view, const ev_head *head, ev_out *out) {
    const relbook_book *book = relbook_read_book(view);
    uint32_t bytes = 0;
    *work = (relbook_work){.desk = ev_scratch(out, &bytes), .table = relbook_read_table(view), .head = head, .out = out};
    if (book == NULL || work->table == NULL || work->desk == NULL || bytes < sizeof *work->desk) return false;
    work->desk->after = *book;
    return true;
}

static bool ask(relbook_work *work, const relbook_row *row, bool words) {
    release_figures_wanted event = relbook_question(row, words);
    if (!relbook_emit_figures_wanted(work->out, &event)) return false;
    relbook_book_on_figures_wanted(&work->desk->after, work->head, &event);
    return true;
}

static bool tell(relbook_work *work, const relbook_row *row, uint8_t why) {
    release_yes_wanted event = {.release = row->release, .project = row->project, .round = row->round,
                                .step = core_at_most_u16(row->step + 1u, RELEASE_STEPS_MOST), .reach = relbook_reach(row),
                                .now_at = row->stage, .why = why};
    if (!relbook_emit_yes_wanted(work->out, &event)) return false;
    relbook_book_on_yes_wanted(&work->desk->after, work->head, &event);
    return true;
}

static bool move(relbook_work *work, const relbook_row *row) {
    release_moved event = relbook_move(row, work->table);
    if (!relbook_emit_moved(work->out, &event)) return false;
    relbook_book_on_moved(&work->desk->after, work->head, &event);
    work->ready = 0;
    return true;
}

static bool end(relbook_work *work, const release_ended *event) {
    if (!relbook_emit_ended(work->out, event)) return false;
    relbook_book_on_ended(&work->desk->after, work->head, event);
    return true;
}

static bool end_row(relbook_work *work, const relbook_row *row, relbook_next next) {
    release_ended event = {.release = row->release, .project = row->project, .compared = row->compared, .wanted = row->wanted,
                           .wrong = row->wrong, .result = next.result, .reason = next.reason};
    return end(work, &event);
}

static bool act_on(relbook_work *work, uint32_t place, relbook_next next) {
    const relbook_row *row = &work->desk->after.rows[place];
    work->acts++;
    if (next.what == RELBOOK_TELL) return tell(work, row, next.why);
    if (next.what == RELBOOK_MOVE) return move(work, row);
    if (next.what == RELBOOK_END) return end_row(work, row, next);
    return ask(work, row, next.what == RELBOOK_ASK_WORDS);
}

static bool end_live(relbook_work *work, const relbook_system *system) {
    const relbook_ended *entry = relbook_end_of(&work->desk->after, system->project, system->now.release);
    release_ended event = {.release = system->now.release, .project = system->project,
                           .result = system->now.result, .reason = system->now.reason};
    if (entry != NULL) {
        event.compared = entry->end.compared;
        event.wanted = entry->end.wanted;
        event.wrong = entry->end.wrong;
    }
    return end(work, &event);
}

static bool end_stopped(relbook_work *work) {
    const relbook_book *book = &work->desk->after;
    uint32_t place = relbook_stopped_live(book);
    while (place < RELBOOK_SYSTEMS && work->acts < ACTIONS_MOST) {
        work->acts++;
        if (!end_live(work, &book->systems[place])) return false;
        place = relbook_stopped_live(book);
    }
    return true;
}

static bool is_ready(const relbook_work *work, const relbook_row *row) {
    return work->ready != 0u && work->ready == row->release && work->ready_project == row->project;
}

static bool act_and_end(relbook_work *work, uint32_t place, relbook_next next) {
    return act_on(work, place, next) && (next.what != RELBOOK_END || end_stopped(work));
}

static void settle(relbook_work *work) {
    const relbook_book *book = &work->desk->after;
    uint32_t place = 0;
    if (!end_stopped(work)) return;
    while (place < book->count && work->acts < ACTIONS_MOST) {
        relbook_next next = relbook_next_of(book, place, work->head->time_us, is_ready(work, &book->rows[place]));
        if (next.what == RELBOOK_REST || next.what == RELBOOK_WAIT) {
            place++;
            continue;
        }
        if (!act_and_end(work, place, next)) return;
        if (next.what == RELBOOK_END) place = 0;
    }
}

static void settle_and_wake(relbook_work *work, const ev_view *view) {
    const relbook_clock *clock = relbook_read_clock(view);
    settle(work);
    if (clock == NULL) return;
    clockwake_after_step(work->out, RELBOOK_SLOT_WAKE, relbook_need(&work->desk->after, work->head->time_us), clock->wake_s);
}

void relbook_on_ordered(const ev_view *view, const ev_head *head, const release_ordered *event, ev_out *out) {
    relbook_order order = {.event = event};
    release_ended refused = {0};
    relbook_work work;
    bool good;
    order.tail.bytes = ev_view_tail(view, &order.tail.len);
    if (!open_work(&work, view, head, out) || order.tail.bytes == NULL) return;
    good = relbook_check(work.desk, work.table, &order, &refused);
    relbook_book_on_ordered(&work.desk->after, head, event, order.tail);
    if (!good && !end(&work, &refused)) return;
    settle_and_wake(&work, view);
}

void relbook_on_person_found(const ev_view *view, const ev_head *head, const release_person_found *event, ev_out *out) {
    relbook_work work;
    if (!open_work(&work, view, head, out)) return;
    relbook_book_on_person_found(&work.desk->after, head, event);
    settle_and_wake(&work, view);
}

void relbook_on_copy_ready(const ev_view *view, const ev_head *head, const release_copy_ready *event, ev_out *out) {
    relbook_work work;
    if (!open_work(&work, view, head, out)) return;
    relbook_book_on_copy_ready(&work.desk->after, head, event);
    settle_and_wake(&work, view);
}

void relbook_on_agreed(const ev_view *view, const ev_head *head, const release_agreed *event, ev_out *out) {
    relbook_work work;
    if (!open_work(&work, view, head, out)) return;
    relbook_book_on_agreed(&work.desk->after, head, event);
    settle_and_wake(&work, view);
}

static bool stop_nothing(relbook_work *work, const release_ended *found, uint8_t reason) {
    release_ended event = *found;
    event.result = RELEASE_NOT_STOPPED;
    event.reason = relbook_version_of(&work->desk->after, found->project, found->release) == NULL ? RELEASE_NO_SUCH_VERSION : reason;
    return end(work, &event);
}

void relbook_on_stop_asked(const ev_view *view, const ev_head *head, const release_stop_asked *event, ev_out *out) {
    release_ended found = {.release = event->release, .project = event->project};
    uint8_t reason = event->from_whom == RELEASE_FROM_PERSON && event->person == 0u ? RELEASE_WITHOUT_PERSON : RELEASE_A_WORD;
    relbook_work work;
    bool stops;
    if (!open_work(&work, view, head, out)) return;
    stops = relbook_may_stop(&work.desk->after, event);
    relbook_book_on_stop_asked(&work.desk->after, head, event);
    if (!stops && !stop_nothing(&work, &found, reason)) return;
    settle_and_wake(&work, view);
}

void relbook_on_stopped(const ev_view *view, const ev_head *head, const release_stopped *event, ev_out *out) {
    release_ended found = {.release = event->release, .project = event->project};
    relbook_work work;
    bool stops;
    if (!open_work(&work, view, head, out)) return;
    stops = relbook_runs(&work.desk->after, event->project, event->release);
    relbook_book_on_stopped(&work.desk->after, head, event);
    if (!stops && !stop_nothing(&work, &found, RELEASE_THE_GUARD)) return;
    settle_and_wake(&work, view);
}

void relbook_on_frozen(const ev_view *view, const ev_head *head, const release_frozen *event, ev_out *out) {
    relbook_work work;
    if (!open_work(&work, view, head, out)) return;
    relbook_book_on_frozen(&work.desk->after, head, event);
    settle_and_wake(&work, view);
}

static bool is_the_answer(const relbook_book *book, const release_figures *event) {
    uint32_t place = relbook_place(book, event->project, event->release);
    if (place == book->count || event->ready == 0u) return false;
    return book->rows[place].asked != RELBOOK_NOT_ASKED && book->rows[place].step == event->step && book->rows[place].round == event->round;
}

void relbook_on_figures(const ev_view *view, const ev_head *head, const release_figures *event, ev_out *out) {
    relbook_work work;
    if (!open_work(&work, view, head, out)) return;
    if (is_the_answer(&work.desk->after, event)) {
        work.ready = event->release;
        work.ready_project = event->project;
    }
    relbook_book_on_figures(&work.desk->after, head, event);
    settle_and_wake(&work, view);
}

void relbook_on_found_live(const ev_view *view, const ev_head *head, const release_found_live *event, ev_out *out) {
    relbook_work work;
    ev_bytes tail = {0};
    tail.bytes = ev_view_tail(view, &tail.len);
    if (!open_work(&work, view, head, out)) return;
    relbook_book_on_found_live(&work.desk->after, head, event, tail);
    settle_and_wake(&work, view);
}

void relbook_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    relbook_work work;
    if (!open_work(&work, view, head, out)) return;
    relbook_book_on_tick(&work.desk->after, head, event);
    settle(&work);
    clockwake_after_tick(out, RELBOOK_SLOT_WAKE, relbook_need(&work.desk->after, head->time_us), event);
}

void relbook_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out) {
    relbook_work work;
    if (!open_work(&work, view, head, out)) return;
    relbook_book_on_started(&work.desk->after, head, event);
    settle(&work);
    clockwake_after_start(out, RELBOOK_SLOT_WAKE, relbook_need(&work.desk->after, head->time_us));
}
