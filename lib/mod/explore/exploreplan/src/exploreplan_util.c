#include <stddef.h>
#include <string.h>

#include "lib/fmt/nameno/nameno.h"
#include "lib/mod/explore/exploreplan/src/exploreplan_part.h"

void exploreplan_state_init(exploreplan_state *state) {
    if (state == NULL) return;
    memset(state, 0, sizeof *state);
}

static size_t append_decimal(char *buf, size_t pos, uint32_t value) {
    static const char digit_chars[11] = "0123456789";
    char digits[16];
    size_t count = 0;
    if (value == 0) {
        buf[pos] = '0';
        return pos + 1;
    }
    while (value > 0) {
        digits[count] = digit_chars[value % 10u];
        count++;
        value /= 10u;
    }
    while (count > 0) {
        count--;
        buf[pos] = digits[count];
        pos++;
    }
    return pos;
}

bool exploreplan_name_key(const exploreplan_target_ref *ref, uint64_t *number) {
    char buf[EXPLORE_NAME_MOST + 32];
    size_t pos = 0;
    if (ref == NULL || number == NULL || ref->name == NULL) return false;
    if (ref->name_bytes == 0 || ref->name_bytes > EXPLORE_NAME_MOST) return false;
    pos = append_decimal(buf, pos, ref->project);
    buf[pos] = '\n';
    pos++;
    pos = append_decimal(buf, pos, ref->kind);
    buf[pos] = '\n';
    pos++;
    memcpy(buf + pos, ref->name, ref->name_bytes);
    pos += ref->name_bytes;
    return nameno_cause((core_str_t){.ptr = buf, .len = pos}, number);
}

bool exploreplan_elapsed_s(int64_t now_us, int64_t start_us, uint64_t span_s) {
    uint64_t span_us = span_s * (uint64_t)EXPLOREPLAN_MICROS_PER_S;
    if (now_us < start_us) return false;
    return ((uint64_t)now_us - (uint64_t)start_us) >= span_us;
}

int64_t exploreplan_left_s(int64_t now_us, int64_t start_us, uint64_t span_s) {
    uint64_t span_us = span_s * (uint64_t)EXPLOREPLAN_MICROS_PER_S;
    if (now_us < start_us) return span_s > INT64_MAX ? INT64_MAX : (int64_t)span_s;
    uint64_t elapsed_us = (uint64_t)now_us - (uint64_t)start_us;
    if (elapsed_us >= span_us) return 0;
    uint64_t left_us = span_us - elapsed_us;
    uint64_t left_s = (left_us - 1u) / (uint64_t)EXPLOREPLAN_MICROS_PER_S + 1u;
    return left_s > INT64_MAX ? INT64_MAX : (int64_t)left_s;
}

static uint8_t rank_from(uint8_t has_changed, uint8_t in_step, uint8_t live) {
    if (has_changed != 0) return EXPLORE_RANK_NEW;
    if (in_step != 0) return EXPLORE_RANK_RELEASE;
    if (live != 0) return EXPLORE_RANK_LIVE;
    return EXPLORE_RANK_REST;
}

uint8_t exploreplan_row_rank(const exploreplan_row *row) {
    return rank_from(row->has_changed, row->in_step, row->live);
}

explorepick_rank exploreplan_pick_rank(uint8_t rank) {
    if (rank == EXPLORE_RANK_NEW) return EXPLOREPICK_CHANGED;
    if (rank == EXPLORE_RANK_RELEASE) return EXPLOREPICK_RELEASING;
    if (rank == EXPLORE_RANK_LIVE) return EXPLOREPICK_LIVE;
    return EXPLOREPICK_REST;
}

static bool day_is_over(const exploreplan_row *row, int64_t now_us, bool time_known) {
    return time_known && row->changed_known != 0 && exploreplan_elapsed_s(now_us, row->changed_us, EXPLOREPLAN_DAY_S);
}

uint8_t exploreplan_rank_of(const exploreplan_row *row, int64_t now_us, bool time_known) {
    if (row == NULL || row->used == 0) return EXPLORE_RANK_REST;
    return rank_from(day_is_over(row, now_us, time_known) ? 0 : row->has_changed, row->in_step, row->live);
}

bool exploreplan_row_is_rested(const exploreplan_row *row, int64_t now_us, bool time_known) {
    if (row == NULL || row->used == 0 || row->rested_until_us == 0) return false;
    if (!time_known) return true;
    return now_us < row->rested_until_us;
}

bool exploreplan_target_is_held(const exploreplan_book *book, uint32_t target) {
    uint32_t idx = book == NULL ? EXPLOREPLAN_NO_INDEX : exploreplan_target_index_by_id(book, target);
    if (idx == EXPLOREPLAN_NO_INDEX) return false;
    return book->targets[idx].person_held != 0 || book->targets[idx].open_cases != 0;
}

const exploreplan_target *exploreplan_find_target_by_id(const exploreplan_book *book, uint32_t target) {
    uint32_t idx = book == NULL ? EXPLOREPLAN_NO_INDEX : exploreplan_target_index_by_id(book, target);
    return idx == EXPLOREPLAN_NO_INDEX ? NULL : &book->targets[idx];
}

const exploreplan_target *exploreplan_find_target_by_ref(const exploreplan_book *book,
                                                         const exploreplan_target_ref *ref) {
    uint64_t name_no = 0;
    if (book == NULL || !exploreplan_name_key(ref, &name_no)) return NULL;
    uint32_t idx = exploreplan_target_index_by_ref(book, ref, name_no);
    return idx == EXPLOREPLAN_NO_INDEX ? NULL : &book->targets[idx];
}

const exploreplan_row *exploreplan_find_row_by_version(const exploreplan_book *book, uint64_t version) {
    uint32_t idx = book == NULL ? EXPLOREPLAN_NO_INDEX : exploreplan_row_index_by_version(book, version);
    return idx == EXPLOREPLAN_NO_INDEX ? NULL : &book->rows[idx];
}

const exploreplan_row *exploreplan_find_row(const exploreplan_book *book, uint32_t target, uint64_t version) {
    uint32_t idx = book == NULL ? EXPLOREPLAN_NO_INDEX : exploreplan_row_index_by_target_version(book, target, version);
    return idx == EXPLOREPLAN_NO_INDEX ? NULL : &book->rows[idx];
}

uint32_t exploreplan_row_count(const exploreplan_book *book) {
    uint32_t count = 0;
    if (book == NULL) return 0;
    for (uint32_t idx = 0; idx < EXPLOREPLAN_MAX_ROWS; idx++) {
        if (book->rows[idx].used != 0) count++;
    }
    return count;
}

uint32_t exploreplan_target_count(const exploreplan_book *book) {
    uint32_t count = 0;
    if (book == NULL) return 0;
    for (uint32_t idx = 0; idx < EXPLOREPLAN_MAX_TARGETS; idx++) {
        if (book->targets[idx].used != 0) count++;
    }
    return count;
}

uint32_t exploreplan_stop_count(const exploreplan_book *book) {
    uint32_t count = 0;
    if (book == NULL) return 0;
    for (uint32_t idx = 0; idx < EXPLOREPLAN_MAX_STOPS; idx++) {
        if (book->stops[idx].used != 0) count++;
    }
    return count;
}

bool exploreplan_take_seeds(const exploreplan_book *book, const exploreplan_seed_ask *ask,
                            exploreplan_seed_range *result) {
    int64_t hour_us = (int64_t)EXPLOREPLAN_SEED_HOUR_S * EXPLOREPLAN_MICROS_PER_S;
    if (book == NULL || ask == NULL || result == NULL) return false;
    if (ask->node == 0 || ask->node > EXPLOREPLAN_SEED_NODES) return false;
    if (ask->now_us < 0 || ask->now_us > INT64_MAX - hour_us) return false;
    uint32_t idx = exploreplan_row_index_by_version(book, ask->version);
    if (idx == EXPLOREPLAN_NO_INDEX) return false;
    int64_t hour = ask->now_us / hour_us;
    uint64_t turn = ((uint64_t)hour + book->starts % EXPLOREPLAN_SEED_HOURS) % EXPLOREPLAN_SEED_HOURS;
    memset(result, 0, sizeof *result);
    result->version = ask->version;
    result->first_piece = (turn * EXPLOREPLAN_SEED_NODES + ask->node - 1u) * EXPLOREPLAN_SEED_STEP;
    result->count = EXPLOREPLAN_SEED_STEP;
    result->until_us = (hour + 1) * hour_us;
    result->target = book->rows[idx].target;
    result->node = ask->node;
    return true;
}

static bool row_is_paused(const exploreplan_book *book, const exploreplan_row *row,
                          int64_t now_us, bool time_known) {
    if (book->search_on == 0 || book->targets[row->target_idx].person_held != 0) return true;
    return exploreplan_row_is_rested(row, now_us, time_known);
}

uint32_t exploreplan_fill_pick(const exploreplan_book *book, const exploreplan_pick_out *pick) {
    uint32_t count = 0;
    if (book == NULL || pick == NULL || pick->rows == NULL) return 0;
    for (uint32_t idx = 0; idx < EXPLOREPLAN_MAX_ROWS && count < pick->cap; idx++) {
        const exploreplan_row *row = &book->rows[idx];
        if (row->used == 0) continue;
        pick->rows[count] = row->pick;
        pick->rows[count].rank = exploreplan_pick_rank(exploreplan_rank_of(row, pick->now_us, pick->time_known));
        pick->rows[count].paused = row_is_paused(book, row, pick->now_us, pick->time_known);
        count++;
    }
    return count;
}

typedef struct exploreplan_now {
    int64_t now_us;
    bool time_known;
} exploreplan_now;

static clockwake_need emit_need(const exploreplan_now *now, uint8_t has_emitted, int64_t last_emit_us) {
    if (!now->time_known || has_emitted == 0 || last_emit_us == INT64_MIN) return clockwake_data(0, now->time_known);
    return clockwake_data(exploreplan_left_s(now->now_us, last_emit_us, EXPLOREPLAN_TARGET_GAP_S), true);
}

static clockwake_need day_need(const exploreplan_now *now, const exploreplan_row *row) {
    if (row->changed_known == 0 || !now->time_known) return clockwake_data(0, now->time_known);
    return clockwake_data(exploreplan_left_s(now->now_us, row->changed_us, EXPLOREPLAN_DAY_S), true);
}

clockwake_need exploreplan_need(const exploreplan_book *book, int64_t now_us, bool time_known) {
    clockwake_need need = {0, false};
    exploreplan_now now = {.now_us = now_us, .time_known = time_known};
    if (book == NULL) return need;
    for (uint32_t idx = 0; idx < EXPLOREPLAN_MAX_ROWS; idx++) {
        const exploreplan_row *row = &book->rows[idx];
        if (row->used == 0) continue;
        const exploreplan_target *target = &book->targets[row->target_idx];
        if (row->dirty != 0) need = clockwake_least(need, emit_need(&now, target->has_emitted, target->last_emit_us));
        if (row->has_changed != 0) need = clockwake_least(need, day_need(&now, row));
    }
    for (uint32_t idx = 0; idx < EXPLOREPLAN_MAX_STOPS; idx++) {
        const exploreplan_pending_stop *stop = &book->stops[idx];
        if (stop->used != 0) need = clockwake_least(need, emit_need(&now, stop->has_emitted, stop->last_emit_us));
    }
    return need;
}
