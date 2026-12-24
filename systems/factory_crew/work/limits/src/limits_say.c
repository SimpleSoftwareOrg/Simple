#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/factory_crew/work/limits/src/limits_glue.h"

static uint32_t forecast_of(const paceline_rule *rule, const limits_row *row, int64_t now_us) {
    paceline_reading reading = limits_reading(row);
    paceline_forecast forecast = paceline_forecast_of(rule, &reading, now_us);
    if (!forecast.known) return UINT32_MAX;
    return forecast.at_reset_ppm < UINT32_MAX ? forecast.at_reset_ppm & UINT32_MAX : UINT32_MAX - 1;
}

static bool say_pace(const limits_turn *turn, const limits_account *account, const limits_row *row) {
    int64_t now_us = turn->head->time_us;
    paceline_rule rule = limits_rule(account);
    uint8_t pace = limits_pace(account, row, now_us);
    bool is_apart = pace == CREW_PACE_FAST || pace == CREW_PACE_SLOW;
    crew_pace_changed changed = {.account = account->number, .owner = account->owner,
                                 .since_us = is_apart ? row->line.since_us : now_us, .resets_us = row->seen.resets_us,
                                 .forecast_ppm = forecast_of(&rule, row, now_us), .goal_ppm = rule.goal_ppm,
                                 .window = row->seen.window, .state = pace, .limit_group = row->seen.limit_group};
    if (pace == row->pace || !limits_emit_pace(turn->out, &changed)) return false;
    limits_book_on_pace(turn->after, turn->head, &changed);
    return true;
}

static void say_paces(const limits_turn *turn) {
    uint32_t said = 0;
    for (uint32_t index = 0; index < LIMITS_ACCOUNTS * LIMITS_ROWS && said < LIMITS_SENT_MOST; index++) {
        const limits_account *account = &turn->after->accounts[index / LIMITS_ROWS];
        const limits_row *row = &account->rows[index % LIMITS_ROWS];
        if (row->seen.account != 0 && say_pace(turn, account, row)) said++;
    }
}

static bool is_to_say(const limits_account *account, int64_t now_us) {
    const limits_held *held = &account->held;
    if (held->count == 0 || (held->until_us != 0 && now_us >= held->until_us)) return false;
    if (limits_held_ends(held, now_us) && held->said_end == 0) return true;
    return limits_is_empty(account, now_us) && held->said_empty == 0;
}

void limits_say(const limits_turn *turn) {
    say_paces(turn);
    for (uint32_t index = 0; index < LIMITS_ACCOUNTS; index++) {
        const limits_account *account = &turn->after->accounts[index];
        crew_reset_held held = {.account = account->number, .person = account->owner,
                                .valid_until_us = account->held.until_us, .count = account->held.count};
        if (!is_to_say(account, turn->head->time_us) || !limits_emit_held(turn->out, &held)) continue;
        limits_book_on_held(turn->after, turn->head, &held);
    }
}
