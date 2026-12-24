#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/factory_crew/work/limits/src/limits_glue.h"

enum { PPM_IN_MILLI = 1000 };

static const uint64_t lengths_h[] = {[CREW_WINDOW_HOURS] = 5, [CREW_WINDOW_WEEK] = 168, [CREW_WINDOW_MONTH] = 744};

const limits_account *limits_find(const limits_book *book, uint64_t number) {
    for (uint32_t index = 0; index < LIMITS_ACCOUNTS; index++) {
        if (number != 0 && book->accounts[index].number == number) return &book->accounts[index];
    }
    return NULL;
}

const limits_row *limits_row_of(const limits_account *account, uint8_t window, uint8_t group) {
    for (uint32_t index = 0; index < LIMITS_ROWS; index++) {
        const limits_row *row = &account->rows[index];
        if (row->seen.account != 0 && row->seen.window == window && row->seen.limit_group == group) return row;
    }
    return NULL;
}

paceline_rule limits_rule(const limits_account *account) {
    paceline_rule rule = paceline_usual();
    rule.goal_ppm = (uint32_t)account->goal_milli * PPM_IN_MILLI;
    return rule;
}

static uint64_t length_of(uint8_t window) {
    return window < sizeof lengths_h / sizeof lengths_h[0] ? lengths_h[window] * PACELINE_HOUR_US : 0;
}

paceline_reading limits_reading(const limits_row *row) {
    const crew_limit_seen *seen = &row->seen;
    bool is_empty = seen->state == CREW_LIMIT_EMPTY;
    paceline_reading reading = {.sampled_us = seen->read_us, .reset_us = seen->resets_us,
                                .length_us = length_of(seen->window),
                                .pace_ppm_per_hour = is_empty ? 0 : seen->pace_ppm_per_hour, .used_ppm = seen->used_ppm,
                                .used_known = (seen->known & CREW_LIMIT_KNOWN_USED) != 0,
                                .reset_known = (seen->known & CREW_LIMIT_KNOWN_RESET) != 0,
                                .pace_known = is_empty || (seen->known & CREW_LIMIT_KNOWN_PACE) != 0};
    if (is_empty && reading.used_ppm < PACELINE_WHOLE_PPM) reading.used_ppm = PACELINE_WHOLE_PPM;
    if (is_empty) reading.used_known = true;
    if (seen->state == CREW_LIMIT_STALE) reading.used_known = false;
    return reading;
}

paceline_limit limits_refusal(const limits_row *row) {
    return (paceline_limit){.answered_us = row->refused_us, .reset_us = row->refused_until_us,
                            .answered = row->refused_us != 0, .reset_known = row->refused_until_us != 0};
}

static uint8_t word_of(const limits_account *account, int64_t now_us) {
    bool is_over = account->word_until_us != 0 && now_us >= account->word_until_us;
    return is_over ? CREW_NO_WORD : account->word;
}

uint8_t limits_pace(const limits_account *account, const limits_row *row, int64_t now_us) {
    paceline_rule rule;
    paceline_reading reading;
    if (row == NULL || account->is_closed != 0) return CREW_PACE_NOT_KNOWN;
    rule = limits_rule(account);
    reading = limits_reading(row);
    if (!paceline_forecast_of(&rule, &reading, now_us).known) return CREW_PACE_NOT_KNOWN;
    if (row->line.pace == PACELINE_SLOW && word_of(account, now_us) == CREW_WORD_STOP) return CREW_PACE_FITS;
    return row->line.pace & UINT8_MAX;
}

bool limits_is_empty_row(const limits_row *row, int64_t now_us) {
    if (row->refused_until_us > now_us) return true;
    if (row->seen.state != CREW_LIMIT_EMPTY || row->seen.read_us > now_us) return false;
    if ((row->seen.known & CREW_LIMIT_KNOWN_RESET) != 0) return row->seen.resets_us > now_us;
    return (uint64_t)(now_us - row->seen.read_us) < length_of(row->seen.window);
}

bool limits_is_empty(const limits_account *account, int64_t now_us) {
    for (uint32_t index = 0; index < LIMITS_ROWS; index++) {
        if (limits_is_empty_row(&account->rows[index], now_us)) return true;
    }
    return false;
}

bool limits_is_due(const limits_book *book, int64_t now_us) {
    int64_t asked_us = book->run.asked_us;
    return asked_us == 0 || now_us < asked_us || now_us - asked_us >= LIMITS_ASK_S * LIMITS_SECOND_US;
}

clockwake_need limits_need(const limits_book *book, int64_t now_us) {
    if (now_us < 0) return clockwake_data(0, false);
    if (limits_is_due(book, now_us)) return clockwake_data(0, true);
    return clockwake_data(LIMITS_ASK_S - (now_us - book->run.asked_us) / LIMITS_SECOND_US, true);
}

bool limits_held_ends(const limits_held *held, int64_t now_us) {
    return held->until_us != 0 && now_us >= held->until_us - LIMITS_HELD_AHEAD_S * LIMITS_SECOND_US;
}
