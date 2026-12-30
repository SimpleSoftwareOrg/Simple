#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "systems/factory_crew/work/limits/src/limits_glue.h"

static const char program[] = "crew-usage";
static const char folder[] = "usage";

static clockwake_need need_of_view(const ev_view *view, int64_t time_us) {
    const limits_book *book = limits_read_book(view);
    return book == NULL ? (clockwake_need){.seconds = 0} : limits_need(book, time_us);
}

const clockwake_probe limits_clock_probe = {
    .selector = "work.limits", .wake_offset = offsetof(limits_book, wake_s), .need = need_of_view};

static bool begin(const ev_view *view, const ev_head *head, ev_out *out, limits_turn *turn) {
    uint32_t bytes = 0;
    *turn = (limits_turn){.before = limits_read_book(view), .head = head, .out = out};
    turn->after = ev_scratch(out, &bytes);
    if (turn->before == NULL || turn->after == NULL || bytes < sizeof *turn->after) return false;
    memcpy(turn->after, turn->before, sizeof *turn->after);
    return true;
}

static void end_step(const limits_turn *turn) {
    clockwake_need need = limits_need(turn->after, turn->head->time_us);
    clockwake_after_step(turn->out, CREW_KIND_CLOCK_WAKE, need, turn->before->wake_s);
}

static void stop_run(const limits_turn *turn, uint64_t run) {
    proc_kill_wanted wanted = {.starts = turn->after->starts, .run_id = run, .grace_ms = LIMITS_GRACE_MS,
                               .reason = PROC_KILL_CANCEL};
    if (limits_emit_kill(turn->out, &wanted)) limits_book_on_killed(turn->after, turn->head, &wanted);
}

static void read_table(const ev_view *view, limits_turn *turn, const proc_output_stored *event) {
    uint32_t bytes = 0;
    const unsigned char *text = ev_view_blob(view, event->hash, &bytes);
    core_str_t table = {(const char *)text, text == NULL ? 0 : bytes};
    if (!limits_is_whole(table)) {
        stop_run(turn, event->run_id);
        return;
    }
    limits_take_table(turn, table);
    limits_say(turn);
}

void limits_on_stored(const ev_view *view, const ev_head *head, const proc_output_stored *event, ev_out *out) {
    limits_turn turn;
    if (!begin(view, head, out, &turn)) return;
    limits_book_on_stored(turn.after, head, event);
    if (turn.after->run.has_table != turn.before->run.has_table && ev_time_known(head)) read_table(view, &turn, event);
    end_step(&turn);
}

static void ask(const limits_turn *turn) {
    proc_start_wanted wanted = {.starts = turn->after->starts, .run_id = turn->head->seq,
                                .wall_limit_ms = LIMITS_WALL_MS, .output_limit_bytes = LIMITS_TABLE_MOST,
                                .output_limit_chunks = 1, .program_bytes = sizeof program - 1,
                                .cwd_bytes = sizeof folder - 1, .stream_mask = PROC_STREAM_STDOUT};
    unsigned char *tail = limits_emit_wanted(turn->out, &wanted, (sizeof program - 1) + (sizeof folder - 1));
    if (tail == NULL) return;
    memcpy(tail, program, sizeof program - 1);
    memcpy(tail + sizeof program - 1, folder, sizeof folder - 1);
    ev_commit(turn->out);
    limits_book_on_wanted(turn->after, turn->head, &wanted);
}

void limits_on_tick(const ev_view *view, const ev_head *head, const clock_tick *event, ev_out *out) {
    limits_turn turn;
    if (!begin(view, head, out, &turn)) return;
    if (ev_time_known(head) && limits_is_due(turn.before, head->time_us)) {
        ask(&turn);
        limits_say(&turn);
    }
    clockwake_after_tick(out, CREW_KIND_CLOCK_WAKE, limits_need(turn.after, head->time_us), event);
}

void limits_on_started(const ev_view *view, const ev_head *head, const ev_started *event, ev_out *out) {
    const limits_book *book = limits_read_book(view);
    (void)event;
    if (book == NULL) return;
    clockwake_after_start(out, CREW_KIND_CLOCK_WAKE, limits_need(book, head->time_us));
}

void limits_on_seat_ended(const ev_view *view, const ev_head *head, const crew_seat_ended *event, ev_out *out) {
    limits_turn turn;
    if (!begin(view, head, out, &turn)) return;
    if (event->verdict == CREW_ENDED_LIMIT && ev_time_known(head)) {
        limits_take_refusal(&turn, event);
        limits_say(&turn);
    }
    end_step(&turn);
}

static uint8_t held_refusal(const limits_account *account, const crew_asked *asked, const ev_head *head) {
    if (account == NULL || account->owner != asked->person) return CREW_NOT_YOURS;
    if (asked->caller != CREW_CALLER_PERSON) return CREW_NOT_AGREED;
    if (account->is_closed != 0) return CREW_NOT_FOUND;
    if (asked->value > CREW_RESETS_MOST) return CREW_BAD_VALUE;
    if (asked->value == 0 || asked->until_us == 0) return CREW_DONE;
    return asked->until_us > head->time_us ? CREW_DONE : CREW_BAD_VALUE;
}

static void note_held(const limits_turn *turn, const limits_account *account, const crew_asked *asked) {
    crew_reset_held held = {.account = account->number, .person = asked->person,
                            .valid_until_us = asked->value == 0 ? 0 : asked->until_us, .count = core_at_most_u8(asked->value, CREW_RESETS_MOST)};
    bool is_same = account->held.count == held.count && account->held.until_us == held.valid_until_us;
    if (!is_same && limits_emit_held(turn->out, &held)) limits_book_on_held(turn->after, turn->head, &held);
}

void limits_on_asked(const ev_view *view, const ev_head *head, const crew_asked *event, ev_out *out) {
    limits_turn turn;
    crew_answered answered = {.asked = head->seq};
    const limits_account *account;
    if (!begin(view, head, out, &turn)) return;
    if (event->what == CREW_ASK_RESET_HELD) {
        account = limits_find(turn.after, event->about);
        answered.result = held_refusal(account, event, head);
        if (answered.result == CREW_DONE) note_held(&turn, account, event);
        limits_emit_answered(out, &answered);
    }
    end_step(&turn);
}
