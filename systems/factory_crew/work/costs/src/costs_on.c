#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "systems/factory_crew/work/costs/src/costs_glue.h"

static bool begin(const ev_view *view, const ev_head *head, ev_out *out, costs_turn *turn) {
    uint32_t bytes = 0;
    *turn = (costs_turn){.before = costs_read_book(view), .head = head, .out = out};
    turn->after = ev_scratch(out, &bytes);
    if (turn->before == NULL || turn->after == NULL || bytes < sizeof *turn->after) return false;
    memcpy(turn->after, turn->before, sizeof *turn->after);
    return true;
}

static uint8_t price_result(const costs_turn *turn, const crew_asked *event) {
    const costs_goal *existing = NULL;
    if (event->about == 0 || event->about > (uint64_t)INT64_MAX || event->value > UINT32_MAX) return CREW_BAD_VALUE;
    if (costs_is_talk(turn->before, event->about)) return CREW_BAD_VALUE;
    existing = costs_find_goal(turn->before, event->about);
    if (existing != NULL && existing->over != 0 && event->caller != CREW_CALLER_PERSON) return CREW_NOT_AGREED;
    if (existing == NULL && costs_goal_slot(turn->after, event->about, turn->head->seq) == NULL) return CREW_FULL;
    return CREW_DONE;
}

static void maybe_emit_goal_over(const costs_turn *turn, uint64_t goal_id, uint32_t *over_emitted) {
    const costs_goal *goal = costs_find_goal(turn->after, goal_id);
    crew_goal_over over;
    if (goal == NULL || goal->priced == 0 || goal->over != 0) return;
    if (*over_emitted >= COSTS_EMIT_MOST) return;
    if (!costs_is_over_price(goal->used_ppm, goal->used_ppm_high, goal->used_overflow, goal->price_ppm)) return;
    over = (crew_goal_over){
        .goal = goal->goal,
        .used_ppm = (goal->used_overflow != 0 || goal->used_ppm_high != 0 || goal->used_ppm > UINT32_MAX)
                        ? UINT32_MAX
                        : goal->used_ppm & UINT32_MAX,
        .price_ppm = goal->price_ppm};
    if (costs_emit_goal_over(turn->out, &over)) {
        costs_book_on_goal_over(turn->after, turn->head, &over);
        (*over_emitted)++;
    }
}

void costs_on_asked(const ev_view *view, const ev_head *head, const crew_asked *event, ev_out *out) {
    costs_turn turn;
    crew_answered answered = {.asked = head->seq};
    crew_goal_priced priced;
    uint32_t over_emitted = 0;
    if (!begin(view, head, out, &turn)) return;
    if (event->what != CREW_ASK_PRICE) return;
    answered.result = price_result(&turn, event);
    if (answered.result == CREW_DONE) {
        priced = (crew_goal_priced){.goal = event->about, .person = event->person,
                                    .price_ppm = core_at_most_u32(event->value, UINT32_MAX)};
        if (costs_emit_goal_priced(out, &priced)) {
            costs_book_on_goal_priced(turn.after, head, &priced);
            maybe_emit_goal_over(&turn, event->about, &over_emitted);
        }
    }
    costs_emit_answered(out, &answered);
}

void costs_on_seat_ended(const ev_view *view, const ev_head *head, const crew_seat_ended *event, ev_out *out) {
    costs_turn turn;
    const costs_run *run = NULL;
    crew_seat_cost cost;
    uint32_t over_emitted = 0;
    if (!begin(view, head, out, &turn)) return;
    run = costs_find_run(turn.before, event->run);
    if (run == NULL || run->ended != 0) return;
    costs_book_on_seat_ended(turn.after, head, event);
    run = costs_find_run(turn.after, event->run);
    costs_row_to_cost_event(run, &cost);
    costs_emit_seat_cost(out, &cost);
    costs_book_on_cost(turn.after, head, &cost);
    maybe_emit_goal_over(&turn, run->goal, &over_emitted);
}

typedef struct costs_emitted {
    uint32_t costs;
    uint32_t overs;
} costs_emitted;

static void apply_split_part(const costs_turn *turn, const costs_split_note *note, uint32_t part_index,
                             costs_emitted *emitted) {
    sharesplit_part part = turn->after->work.parts[part_index];
    uint16_t run_index = turn->after->work.indices[part_index];
    costs_run *run = &turn->after->runs[run_index];
    uint32_t share_ppm = part.share_ppm > UINT32_MAX - 1 ? UINT32_MAX - 1 : part.share_ppm & UINT32_MAX;
    crew_seat_cost cost;
    if (!part.known || !costs_split_gives_share(note, run)) return;
    costs_apply_share(turn->after, run, share_ppm);
    if (emitted->costs >= COSTS_EMIT_MOST) return;
    costs_row_to_cost_event(run, &cost);
    costs_emit_seat_cost(turn->out, &cost);
    emitted->costs++;
    maybe_emit_goal_over(turn, run->goal, &emitted->overs);
}

void costs_on_limit_seen(const ev_view *view, const ev_head *head, const crew_limit_seen *event, ev_out *out) {
    costs_turn turn;
    costs_split_note note;
    costs_emitted emitted = {0};
    if (!begin(view, head, out, &turn)) return;
    costs_split_run_event(turn.after, event, &note, true);
    if (note.moved) {
        for (uint32_t index = 0; index < note.count; index++) {
            apply_split_part(&turn, &note, index, &emitted);
        }
    }
    costs_clear_work(turn.after);
}

static bool run_money_changed(const costs_run *after_run, bool was_known, uint64_t old_money) {
    bool now_known = (after_run->figures.known & CREW_COST_KNOWN_MONEY) != 0 && after_run->money_overflow == 0;
    if (was_known != now_known) return true;
    return now_known && after_run->figures.money_paid != old_money;
}

void costs_on_purse_used(const ev_view *view, const ev_head *head, const crew_purse_used *event, ev_out *out) {
    costs_turn turn;
    const costs_run *before_run = NULL;
    const costs_run *after_run = NULL;
    bool was_known = false;
    uint64_t old_money = 0;
    crew_seat_cost cost;
    if (!begin(view, head, out, &turn)) return;
    before_run = costs_find_run(turn.before, event->run);
    was_known = before_run != NULL && (before_run->figures.known & CREW_COST_KNOWN_MONEY) != 0;
    old_money = before_run == NULL ? 0 : before_run->figures.money_paid;
    costs_book_on_purse_used(turn.after, head, event);
    if (event->run == 0 || event->basis == CREW_AMOUNT_BILL) return;
    after_run = costs_find_run(turn.after, event->run);
    if (after_run == NULL || after_run->ended == 0 || !run_money_changed(after_run, was_known, old_money)) return;
    costs_row_to_cost_event(after_run, &cost);
    costs_emit_seat_cost(out, &cost);
}
