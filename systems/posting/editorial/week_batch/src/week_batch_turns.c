#include <string.h>

#include "systems/posting/editorial/week_batch/src/week_batch_internal.h"

static bool is_later(const week_batch_turn *left, const week_batch_turn *right) {
    if (left->week_day != right->week_day) return left->week_day > right->week_day;
    return left->wanted_utc > right->wanted_utc;
}

static void mark_weeks(const week_batch_query *query, const week_batch_turns *asked) {
    for (uint32_t index = 0u; index < asked->count; index++) {
        week_batch_turn *turn = &asked->turns[index];
        const posts_entry *entry = posts_find(query->posts, turn->post_id);
        turn->week_day = 0;
        if (entry != NULL && !rules_week_day(query->rules, entry->event_start_utc, &turn->week_day)) turn->week_day = 0;
    }
}

static void order_turns(week_batch_turn *turns, uint32_t count) {
    for (uint32_t index = 1u; index < count; index++) {
        const week_batch_turn turn = turns[index];
        uint32_t place = index;
        for (; place > 0u && is_later(&turns[place - 1u], &turn); place--) {
            turns[place] = turns[place - 1u];
        }
        turns[place] = turn;
    }
}

static uint32_t list_turns(const week_batch_turns *asked) {
    uint32_t listed = 0u;
    for (uint32_t index = 0u; index < asked->count; index++) {
        if (asked->turns[index].out == WEEK_BATCH_OUT_NOT) {
            memcpy(asked->post_ids[listed], asked->turns[index].post_id, EDITORIAL_ID_BYTES);
            listed += 1u;
        }
    }
    return listed;
}

static uint8_t out_of(const rules_state *rules, const week_batch_outlook *outlook, week_batch_turn *turn) {
    const bool is_held = outlook->kind == WEEK_BATCH_OUTLOOK_HELD;
    const int64_t due_utc = is_held ? outlook->whole_utc : outlook->due_utc;
    int32_t day;
    if (due_utc == 0) {
        return turn->shown_day == 0 ? WEEK_BATCH_OUT_NOT : WEEK_BATCH_OUT_NO_TIME;
    }
    day = rules_local_day(&rules->zone, due_utc);
    turn->is_moved = day != turn->shown_day || due_utc != turn->wanted_utc ? 1u : 0u;
    return day < turn->shown_day ? WEEK_BATCH_OUT_SOONER : WEEK_BATCH_OUT_NOT;
}

static bool one_more_is_out(const week_batch_query *query, week_batch_approvals *together, const week_batch_turns *asked) {
    week_batch_query wish = *query;
    for (uint32_t index = 0u; index < asked->count; index++) {
        week_batch_turn *turn = &asked->turns[index];
        week_batch_outlook outlook;
        if (turn->has_time == 0u || turn->out != WEEK_BATCH_OUT_NOT) {
            continue;
        }
        wish.post_id = turn->post_id;
        week_batch_outlook_of(&wish, together, &outlook);
        turn->out = out_of(query->rules, &outlook, turn);
        if (turn->out != WEEK_BATCH_OUT_NOT) {
            return true;
        }
    }
    return false;
}

void week_batch_take_turns(const week_batch_query *query, const week_batch_approvals *approvals, const week_batch_turns *asked) {
    week_batch_approvals together = *approvals;
    mark_weeks(query, asked);
    order_turns(asked->turns, asked->count);
    together.post_ids = asked->post_ids;
    do {
        together.count = list_turns(asked);
    } while (one_more_is_out(query, &together, asked));
}
