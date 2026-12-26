#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_crew/talk/catalog/crew_said.h"
#include "systems/factory_crew/talk/waits/src/waits_glue.h"

static clockwake_need need_of_view(const ev_view *view, int64_t time_us) {
    const waits_book *book = waits_read_book(view);
    return book == NULL ? (clockwake_need){0} : waits_need(book, time_us);
}

const clockwake_probe waits_clock_probe = {
    .selector = "talk.waits", .wake_offset = offsetof(waits_book, wake_s), .need = need_of_view};

static bool begin(const ev_view *view, const ev_head *head, ev_out *out, waits_turn *turn) {
    uint32_t bytes = 0;
    *turn = (waits_turn){.before = waits_read_book(view), .head = head, .out = out};
    turn->after = ev_scratch(out, &bytes);
    if (turn->before == NULL || turn->after == NULL || bytes < sizeof *turn->after) return false;
    memcpy(turn->after, turn->before, sizeof *turn->after);
    return true;
}

static void end_step(const waits_turn *turn) {
    clockwake_need need = waits_need(turn->after, turn->head->time_us);
    (void)clockwake_after_step(turn->out, CREW_KIND_TALK_CLOCK_WAKE, need, turn->before->wake_s);
}

static bool send_over(waits_turn *turn, uint64_t run, uint64_t key, uint64_t result) {
    crew_wait_over over = {.run = run, .key = key, .result = result, .why = CREW_WAIT_HAPPENED};
    if (turn->sent >= WAITS_EMIT_MOST || !waits_emit_over(turn->out, &over)) return false;
    turn->sent++;
    waits_book_on_over(turn->after, turn->head, &over);
    return true;
}

static bool send_reason(waits_turn *turn, uint64_t run, uint64_t key, uint8_t why) {
    crew_wait_over over = {.run = run, .key = key, .result = 0, .why = why};
    if (turn->sent >= WAITS_EMIT_MOST || !waits_emit_over(turn->out, &over)) return false;
    turn->sent++;
    waits_book_on_over(turn->after, turn->head, &over);
    return true;
}

static void emit_all_matches(waits_turn *turn) {
    waits_match found;
    while (turn->sent < WAITS_EMIT_MOST && waits_find_open_match(turn->after, &found)) {
        if (!send_over(turn, found.entry->run, found.slot->key, found.result)) return;
    }
}

static void answer_new_wait(waits_turn *turn, const crew_wait_asked *event) {
    const waits_run *entry = waits_find_run(turn->after, event->run);
    const waits_slot *slot = waits_find_slot(turn->after, event->run, event->key);
    const waits_happened *row;
    waitrule_answer answer;
    if (entry == NULL || slot == NULL || slot->state != WAITS_STATE_OPEN) return;
    row = waits_find_match(turn->after, entry, slot);
    if (row != NULL) {
        (void)send_over(turn, event->run, event->key, row->seq);
        return;
    }
    answer = waits_ask_rule(slot, turn->head->time_us);
    if (answer.verdict == WAITRULE_REST) (void)send_reason(turn, event->run, event->key, CREW_WAIT_REST);
    if (answer.verdict == WAITRULE_STILL) (void)send_reason(turn, event->run, event->key, CREW_WAIT_STILL);
}

static bool is_refused_now(const waits_turn *turn) {
    return turn->after->dropped_waits != turn->before->dropped_waits ||
           turn->after->dropped_runs != turn->before->dropped_runs;
}

void waits_on_asked(const ev_view *view, const ev_head *head, const crew_wait_asked *event, ev_out *out) {
    waits_turn turn;
    if (!begin(view, head, out, &turn)) return;
    if (waits_asked_before(turn.before, event->run, event->key)) {
        end_step(&turn);
        return;
    }
    waits_book_on_asked(turn.after, head, event);
    if (is_refused_now(&turn)) (void)send_reason(&turn, event->run, event->key, CREW_WAIT_GONE);
    answer_new_wait(&turn, event);
    end_step(&turn);
}

void waits_on_said(const ev_view *view, const ev_head *head, const crew_talk_said *event, ev_out *out) {
    waits_turn turn;
    if (!crew_talk_said_holds(event) || !begin(view, head, out, &turn)) return;
    waits_book_on_said(turn.after, head, event);
    emit_all_matches(&turn);
    end_step(&turn);
}

void waits_on_given(const ev_view *view, const ev_head *head, const crew_talk_given *event, ev_out *out) {
    waits_turn turn;
    if (!begin(view, head, out, &turn)) return;
    waits_book_on_given(turn.after, head, event);
    emit_all_matches(&turn);
    end_step(&turn);
}

void waits_on_answered(const ev_view *view, const ev_head *head, const crew_talk_answered *event, ev_out *out) {
    waits_turn turn;
    if (!waits_answer_holds(event) || !begin(view, head, out, &turn)) return;
    waits_book_on_answered(turn.after, head, event);
    emit_all_matches(&turn);
    end_step(&turn);
}

static void expire_due(waits_turn *turn) {
    waits_match due;
    while (turn->sent < WAITS_EMIT_MOST && waits_find_earliest_due(turn->after, turn->head->time_us, &due)) {
        waitrule_answer answer = waits_ask_rule(due.slot, turn->head->time_us);
        uint8_t why = answer.verdict == WAITRULE_REST ? CREW_WAIT_REST : CREW_WAIT_STILL;
        if (answer.verdict == WAITRULE_HOLD) return;
        if (!send_reason(turn, due.entry->run, due.slot->key, why)) return;
    }
}

void waits_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    waits_turn turn;
    if (!begin(view, head, out, &turn)) return;
    waits_book_on_tick(turn.after, head, event);
    if (ev_time_known(head)) {
        emit_all_matches(&turn);
        expire_due(&turn);
    }
    (void)clockwake_after_tick(out, CREW_KIND_TALK_CLOCK_WAKE, waits_need(turn.after, head->time_us), event);
}

void waits_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out) {
    const waits_book *book = waits_read_book(view);
    (void)event;
    if (book == NULL) return;
    (void)clockwake_after_start(out, CREW_KIND_TALK_CLOCK_WAKE, waits_need(book, head->time_us));
}
