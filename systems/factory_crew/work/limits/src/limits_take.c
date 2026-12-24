#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/parse.h"
#include "systems/factory_crew/work/limits/src/limits_glue.h"

enum { TOLD_BITS = CREW_LIMIT_KNOWN_USED | CREW_LIMIT_KNOWN_RESET };

enum { FIT_ENDS_LATER = 1, FIT_ENDS_BEFORE, FIT_OTHER_RESET, FIT_SHARE, FIT_CLOSED };

typedef struct limits_fit {
    uint64_t weight;
    uint32_t rank;
} limits_fit;

static uint64_t apart(int64_t left, int64_t right) {
    return left > right ? (uint64_t)left - (uint64_t)right : (uint64_t)right - (uint64_t)left;
}

static bool is_old(const crew_limit_seen *seen, int64_t now_us) {
    return seen->read_us > now_us || now_us - seen->read_us >= LIMITS_AGAIN_S * LIMITS_SECOND_US;
}

static bool has_changed(const crew_limit_seen *seen, const crew_limit_seen *next) {
    if (next->state != seen->state || (next->known & TOLD_BITS) != (seen->known & TOLD_BITS)) return true;
    if (apart(next->resets_us, seen->resets_us) >= LIMITS_RESET_MOVED_S * LIMITS_SECOND_US) return true;
    return apart(next->used_ppm, seen->used_ppm) >= LIMITS_POINT_PPM;
}

static bool is_news(const limits_row *row, const crew_limit_seen *next, int64_t now_us) {
    if (row == NULL) return true;
    if (next->read_us < row->seen.read_us && row->seen.read_us <= now_us) return false;
    return has_changed(&row->seen, next) || (next->read_us != row->seen.read_us && is_old(&row->seen, now_us));
}

static void send_seen(limits_turn *turn, const crew_limit_seen *seen) {
    if (turn->sent == LIMITS_SENT_MOST || !limits_emit_seen(turn->out, seen)) return;
    turn->sent++;
    limits_book_on_seen(turn->after, turn->head, seen);
}

static const limits_account *account_of(const limits_turn *turn, core_str_t label) {
    uint64_t number = 0;
    const limits_account *account = core_parse_u64(label, &number) ? limits_find(turn->after, number) : NULL;
    return account == NULL || account->is_closed != 0 ? NULL : account;
}

static bool has_time(crew_limit_seen *seen, int64_t now_us) {
    if (seen->read_us == 0 && seen->state == CREW_LIMIT_EMPTY) seen->read_us = now_us;
    return seen->read_us != 0 && seen->read_us <= now_us;
}

static void take_line(limits_turn *turn, const limits_line *line, bool is_first_round) {
    const limits_account *account = account_of(turn, line->account);
    const limits_row *row;
    crew_limit_seen seen = line->seen;
    limits_name name;
    if (account == NULL || !limits_name_of(account->vendor, line->window, &name)) return;
    if (!has_time(&seen, turn->head->time_us)) return;
    seen.account = account->number;
    seen.window = name.window;
    seen.limit_group = name.group;
    row = limits_row_of(account, name.window, name.group);
    if (is_first_round != (row == NULL || is_old(&row->seen, turn->head->time_us))) return;
    if (limits_place(account, name.window, name.group) == LIMITS_ROWS) return;
    if (is_news(row, &seen, turn->head->time_us)) send_seen(turn, &seen);
}

static void take_round(limits_turn *turn, core_str_t table, bool is_first_round) {
    core_str_t rest = table;
    limits_line line;
    while (limits_next_line(&rest, &line)) take_line(turn, &line, is_first_round);
}

void limits_take_table(limits_turn *turn, core_str_t table) {
    take_round(turn, table, true);
    take_round(turn, table, false);
}

static uint64_t distance_of(const limits_row *row, int64_t resets_us) {
    if (row->seen.account == 0 || (row->seen.known & CREW_LIMIT_KNOWN_RESET) == 0 || resets_us == 0) return UINT64_MAX;
    return apart(row->seen.resets_us, resets_us);
}

static uint64_t nearest_of(const limits_account *account, int64_t resets_us) {
    uint64_t nearest_us = UINT64_MAX;
    for (uint32_t index = 0; index < LIMITS_ROWS; index++) {
        uint64_t distance_us = distance_of(&account->rows[index], resets_us);
        if (distance_us < nearest_us) nearest_us = distance_us;
    }
    return nearest_us;
}

static uint8_t window_for(int64_t left_us) {
    if (left_us <= LIMITS_HOURS_MOST_S * LIMITS_SECOND_US) return CREW_WINDOW_HOURS;
    return left_us <= LIMITS_WEEK_MOST_S * LIMITS_SECOND_US ? CREW_WINDOW_WEEK : CREW_WINDOW_MONTH;
}

static int64_t known_end(const limits_row *row, int64_t now_us) {
    if (row->refused_until_us > now_us) return row->refused_until_us;
    return (row->seen.known & CREW_LIMIT_KNOWN_RESET) != 0 ? row->seen.resets_us : 0;
}

static bool has_other_end(const limits_row *row, int64_t resets_us, int64_t now_us) {
    int64_t end_us = known_end(row, now_us);
    if (resets_us == 0 || end_us <= now_us) return false;
    return apart(end_us, resets_us) >= (uint64_t)(LIMITS_SAME_RESET_S * LIMITS_SECOND_US);
}

static limits_fit fit_of(const limits_row *row, int64_t resets_us, int64_t now_us) {
    bool is_empty = limits_is_empty_row(row, now_us);
    int64_t end_us = known_end(row, now_us);
    if (!has_other_end(row, resets_us, now_us)) {
        return (limits_fit){.weight = is_empty ? 0 : row->seen.used_ppm, .rank = is_empty ? FIT_CLOSED : FIT_SHARE};
    }
    if (distance_of(row, resets_us) < (uint64_t)(LIMITS_SAME_RESET_S * LIMITS_SECOND_US)) {
        return (limits_fit){.weight = row->seen.used_ppm, .rank = FIT_SHARE};
    }
    if (!is_empty) return (limits_fit){.weight = row->seen.used_ppm, .rank = FIT_OTHER_RESET};
    if (end_us > resets_us) return (limits_fit){.rank = FIT_ENDS_LATER};
    return (limits_fit){.weight = (uint64_t)end_us, .rank = FIT_ENDS_BEFORE};
}

static bool is_better(const limits_fit *fit, const limits_fit *best) {
    return fit->rank != best->rank ? fit->rank > best->rank : fit->weight > best->weight;
}

static const limits_row *refused_row(const limits_account *account, int64_t resets_us, int64_t now_us) {
    uint64_t nearest_us = nearest_of(account, resets_us);
    bool is_near = nearest_us < (uint64_t)(LIMITS_SAME_RESET_S * LIMITS_SECOND_US);
    uint8_t window = window_for(resets_us - now_us);
    const limits_row *meant = NULL;
    limits_fit best = {0};
    for (uint32_t index = 0; index < LIMITS_ROWS; index++) {
        const limits_row *row = &account->rows[index];
        limits_fit fit = fit_of(row, resets_us, now_us);
        if (row->seen.account == 0) continue;
        if (is_near && distance_of(row, resets_us) - nearest_us >= LIMITS_RESET_MOVED_S * LIMITS_SECOND_US) continue;
        if (!is_near && resets_us != 0 && row->seen.window != window) continue;
        if (!is_better(&fit, &best)) continue;
        meant = row;
        best = fit;
    }
    return meant;
}

static int64_t end_of(const limits_row *row, int64_t resets_us, int64_t now_us) {
    bool is_kept = resets_us == 0 && row != NULL && row->refused_until_us > now_us;
    return is_kept ? row->refused_until_us : resets_us;
}

static crew_limit_seen refused_sample(const limits_row *row, uint64_t account, int64_t resets_us, int64_t now_us) {
    return (crew_limit_seen){.account = account, .read_us = now_us, .resets_us = resets_us, .state = CREW_LIMIT_EMPTY,
                             .known = resets_us == 0 ? 0 : CREW_LIMIT_KNOWN_RESET, .source = CREW_FROM_REFUSAL,
                             .window = row == NULL ? window_for(resets_us - now_us) : row->seen.window,
                             .limit_group = row == NULL ? CREW_LIMIT_WHOLE_ACCOUNT : row->seen.limit_group};
}

void limits_take_refusal(limits_turn *turn, const crew_seat_ended *event) {
    const limits_account *account = limits_find(turn->after, event->account);
    int64_t now_us = turn->head->time_us;
    int64_t resets_us = event->resets_us > now_us ? event->resets_us : 0;
    const limits_row *row;
    crew_limit_seen seen;
    if (account == NULL || account->is_closed != 0) return;
    row = refused_row(account, resets_us, now_us);
    if (row == NULL && !limits_has_whole(account->vendor)) return;
    if (row != NULL && fit_of(row, resets_us, now_us).rank == FIT_ENDS_LATER) return;
    seen = refused_sample(row, event->account, end_of(row, resets_us, now_us), now_us);
    if (is_news(row, &seen, now_us)) send_seen(turn, &seen);
}
