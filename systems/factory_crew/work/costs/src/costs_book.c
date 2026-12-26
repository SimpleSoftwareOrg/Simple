#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_crew/work/costs/src/costs_glue.h"

static const int64_t day_micros = INT64_C(86400000000);

uint64_t costs_sat_add_u64(uint64_t left, uint64_t right) {
    return right > UINT64_MAX - left ? UINT64_MAX : left + right;
}

uint32_t costs_sat_add_u32(uint32_t left, uint32_t right) {
    return right > UINT32_MAX - left ? UINT32_MAX : left + right;
}

bool costs_is_over_price(uint64_t used_ppm, uint64_t used_ppm_high, uint8_t used_overflow, uint32_t price_ppm) {
    uint64_t threshold = (uint64_t)price_ppm * COSTS_GOAL_OVER_NUM;
    if (price_ppm == 0) return false;
    if (used_overflow != 0 || used_ppm_high != 0) return true;
    if (used_ppm > UINT64_MAX / COSTS_GOAL_OVER_DEN) return true;
    return used_ppm * COSTS_GOAL_OVER_DEN >= threshold;
}

const costs_run *costs_find_run(const costs_book *book, uint64_t run) {
    if (book == NULL || run == 0) return NULL;
    for (uint32_t index = 0; index < COSTS_RUNS; index++) {
        if (book->runs[index].run == run) return &book->runs[index];
    }
    return NULL;
}

costs_run *costs_run_slot(costs_book *book, uint64_t run) {
    costs_run *slot = &book->runs[book->run_next % COSTS_RUNS];
    book->run_next++;
    memset(slot, 0, sizeof *slot);
    slot->run = run;
    slot->day = COSTS_DAY_UNKNOWN;
    return slot;
}

const costs_goal *costs_find_goal(const costs_book *book, uint64_t goal) {
    if (book == NULL || goal == 0) return NULL;
    for (uint32_t index = 0; index < COSTS_GOALS; index++) {
        if (book->goals[index].goal == goal) return &book->goals[index];
    }
    return NULL;
}

costs_goal *costs_goal_get(costs_book *book, uint64_t goal) {
    const costs_goal *found = costs_find_goal(book, goal);
    return found == NULL ? NULL : &book->goals[found - book->goals];
}

costs_goal *costs_goal_of_run(costs_book *book, const costs_run *run) {
    costs_goal *goal = costs_goal_get(book, run->goal);
    return goal != NULL && run->run >= goal->since ? goal : NULL;
}

static bool goal_is_running(const costs_book *book, uint64_t goal) {
    for (uint32_t index = 0; index < COSTS_RUNS; index++) {
        const costs_run *run = &book->runs[index];
        if (run->run != 0 && run->ended == 0 && run->is_talk == 0 && run->goal == goal) return true;
    }
    return false;
}

static costs_goal *goal_place(costs_book *book) {
    costs_goal *oldest = NULL;
    for (uint32_t index = 0; index < COSTS_GOALS; index++) {
        costs_goal *goal = &book->goals[index];
        if (goal->goal == 0) return goal;
        if (goal->priced != 0 || (oldest != NULL && oldest->touched <= goal->touched)) continue;
        if (!goal_is_running(book, goal->goal)) oldest = goal;
    }
    return oldest;
}

costs_goal *costs_goal_slot(costs_book *book, uint64_t goal, uint64_t seq) {
    costs_goal *slot = costs_goal_get(book, goal);
    if (slot == NULL) {
        slot = goal_place(book);
        if (slot == NULL) return NULL;
        *slot = (costs_goal){.goal = goal, .since = seq};
    }
    slot->touched = seq;
    return slot;
}

bool costs_goal_waits(const costs_book *book, uint64_t goal) {
    const costs_goal *found = costs_find_goal(book, goal);
    return found != NULL && found->over != 0;
}

static bool window_matches(const costs_window *row, costs_window_key key) {
    return row->account == key.account && row->window == key.window && row->limit_group == key.limit_group;
}

const costs_window *costs_find_window(const costs_book *book, costs_window_key key) {
    if (book == NULL || key.account == 0 || key.window == 0) return NULL;
    for (uint32_t index = 0; index < COSTS_WINDOWS; index++) {
        if (window_matches(&book->windows[index], key)) return &book->windows[index];
    }
    return NULL;
}

costs_window *costs_window_find_mut(costs_book *book, costs_window_key key, uint32_t *index_out) {
    if (book == NULL || key.account == 0 || key.window == 0) return NULL;
    for (uint32_t index = 0; index < COSTS_WINDOWS; index++) {
        if (window_matches(&book->windows[index], key)) {
            if (index_out != NULL) *index_out = index;
            return &book->windows[index];
        }
    }
    return NULL;
}

costs_window *costs_window_slot(costs_book *book, costs_window_key key, uint32_t *index_out) {
    costs_window *existing = costs_window_find_mut(book, key, index_out);
    if (existing != NULL) return existing;
    for (uint32_t index = 0; index < COSTS_WINDOWS; index++) {
        if (book->windows[index].account == 0) {
            memset(&book->windows[index], 0, sizeof book->windows[index]);
            book->windows[index].account = key.account;
            book->windows[index].window = key.window;
            book->windows[index].limit_group = key.limit_group;
            if (index_out != NULL) *index_out = index;
            return &book->windows[index];
        }
    }
    return NULL;
}

uint64_t costs_not_explained_ppm(const costs_book *book, costs_window_key key) {
    const costs_window *found = costs_find_window(book, key);
    return found == NULL ? UINT64_MAX : found->not_explained_ppm;
}

static const costs_person *find_person(const costs_book *book, uint64_t person) {
    if (book == NULL || person == 0) return NULL;
    for (uint32_t index = 0; index < COSTS_PERSONS; index++) {
        if (book->persons[index].person == person) return &book->persons[index];
    }
    return NULL;
}

static costs_person *person_slot(costs_book *book, uint64_t person) {
    const costs_person *existing = find_person(book, person);
    if (existing != NULL) return &book->persons[existing - book->persons];
    for (uint32_t index = 0; index < COSTS_PERSONS; index++) {
        if (book->persons[index].person == 0) {
            memset(&book->persons[index], 0, sizeof book->persons[index]);
            book->persons[index].person = person;
            return &book->persons[index];
        }
    }
    book->dropped_persons = costs_sat_add_u32(book->dropped_persons, 1);
    return NULL;
}

static costs_day_slot *oldest_day_slot(costs_person *person) {
    costs_day_slot *oldest = &person->days[0];
    for (uint32_t index = 0; index < COSTS_DAYS; index++) {
        if (person->days[index].used == 0) return &person->days[index];
        if (person->days[index].day < oldest->day) oldest = &person->days[index];
    }
    return oldest;
}

costs_day_slot *costs_day_find_mut(costs_book *book, uint64_t person, uint32_t day) {
    const costs_person *found = find_person(book, person);
    costs_person *row = NULL;
    if (found == NULL) return NULL;
    row = &book->persons[found - book->persons];
    for (uint32_t index = 0; index < COSTS_DAYS; index++) {
        if (row->days[index].used != 0 && row->days[index].day == day) return &row->days[index];
    }
    return NULL;
}

costs_day_slot *costs_day_get(costs_book *book, uint64_t person, uint32_t day) {
    costs_person *row = person_slot(book, person);
    costs_day_slot *slot = NULL;
    if (row == NULL) return NULL;
    for (uint32_t index = 0; index < COSTS_DAYS; index++) {
        if (row->days[index].used != 0 && row->days[index].day == day) return &row->days[index];
    }
    slot = oldest_day_slot(row);
    memset(slot, 0, sizeof *slot);
    slot->day = day;
    slot->used = 1;
    return slot;
}

static const costs_talk *find_talk(const costs_book *book, uint64_t talk) {
    if (book == NULL || talk == 0) return NULL;
    for (uint32_t index = 0; index < COSTS_TALKS; index++) {
        if (book->talks[index].talk == talk) return &book->talks[index];
    }
    return NULL;
}

costs_talk *costs_talk_of_run(costs_book *book, const costs_run *run) {
    const costs_talk *found = find_talk(book, run->goal);
    return found != NULL && run->run >= found->since ? &book->talks[found - book->talks] : NULL;
}

static costs_talk *talk_place(costs_book *book) {
    costs_talk *oldest = &book->talks[0];
    for (uint32_t index = 0; index < COSTS_TALKS; index++) {
        if (book->talks[index].talk == 0) return &book->talks[index];
        if (book->talks[index].touched < oldest->touched) oldest = &book->talks[index];
    }
    return oldest;
}

costs_talk *costs_talk_slot(costs_book *book, const costs_run *run) {
    const costs_talk *found = find_talk(book, run->goal);
    costs_talk *slot = found != NULL ? &book->talks[found - book->talks] : talk_place(book);
    if (found == NULL) {
        memset(slot, 0, sizeof *slot);
        slot->talk = run->goal;
        slot->person = run->person;
        slot->since = run->run;
    }
    slot->touched = run->run;
    return slot;
}

bool costs_is_talk(const costs_book *book, uint64_t number) {
    if (find_talk(book, number) != NULL) return true;
    for (uint32_t index = 0; index < COSTS_RUNS; index++) {
        if (book->runs[index].is_talk != 0 && book->runs[index].goal == number) return true;
    }
    return false;
}

static costs_bill *bill_place(costs_book *book, uint32_t year_month) {
    costs_bill *oldest = &book->bills[0];
    for (uint32_t index = 0; index < COSTS_BILLS; index++) {
        if (book->bills[index].used == 0) return &book->bills[index];
        if (book->bills[index].year_month < oldest->year_month) oldest = &book->bills[index];
    }
    return oldest->year_month < year_month ? oldest : NULL;
}

costs_bill *costs_bill_get(costs_book *book, uint64_t purse, uint32_t year_month) {
    costs_bill *place = NULL;
    for (uint32_t index = 0; index < COSTS_BILLS; index++) {
        costs_bill *bill = &book->bills[index];
        if (bill->used != 0 && bill->purse == purse && bill->year_month == year_month) return bill;
    }
    place = bill_place(book, year_month);
    if (place == NULL) {
        book->dropped_bills = costs_sat_add_u32(book->dropped_bills, 1);
        return NULL;
    }
    *place = (costs_bill){.purse = purse, .year_month = year_month, .used = 1};
    return place;
}

uint32_t costs_bill_month_lookup(const costs_book *book, uint64_t ask_seq) {
    for (uint32_t index = 0; index < COSTS_BILL_ASKS; index++) {
        if (book->bill_asks[index].seq == ask_seq) return costs_month_from_us(book->bill_asks[index].until_us);
    }
    return COSTS_MONTH_UNKNOWN;
}

bool costs_answer_seen_before(const costs_book *book, uint64_t purse, uint64_t run, uint64_t answer) {
    for (uint32_t index = 0; index < COSTS_ANSWERS_SEEN; index++) {
        const costs_answer_seen *seen = &book->seen_answers[index];
        if (seen->purse == purse && seen->run == run && seen->answer == answer) return true;
    }
    return false;
}

void costs_answer_mark_seen(costs_book *book, uint64_t purse, uint64_t run, uint64_t answer) {
    costs_answer_seen *slot = &book->seen_answers[book->answer_next % COSTS_ANSWERS_SEEN];
    book->answer_next++;
    *slot = (costs_answer_seen){.purse = purse, .run = run, .answer = answer};
}

static uint32_t clamp_u32(uint64_t value) {
    return value > UINT32_MAX ? UINT32_MAX : value & UINT32_MAX;
}

static void fill_run_view(const costs_run *found, const costs_figures_view *figures, costs_run_view *view_out) {
    *view_out = (costs_run_view){.run = found->run, .item = found->item, .goal = found->goal,
                                 .account = found->account, .person = found->person, .tokens = figures->tokens,
                                 .list_price = figures->list_price, .money_paid = figures->money_paid,
                                 .share_ppm = clamp_u32(figures->share_ppm), .day = found->day,
                                 .known = found->figures.known, .ended_tokens_known = found->figures.ended_tokens_known,
                                 .ended = found->ended, .is_talk = found->is_talk,
                                 .money_whole = found->money_whole, .share_missing = found->share_missing};
}

bool costs_run_view_of(const costs_book *book, uint64_t run, costs_run_view *out) {
    const costs_run *found = costs_find_run(book, run);
    costs_figures_view figures;
    if (found == NULL || out == NULL) return false;
    costs_figures_to_view(&found->figures, NULL, &figures);
    fill_run_view(found, &figures, out);
    return true;
}

bool costs_person_day_of(const costs_book *book, uint64_t person, uint32_t day, costs_figures_view *out) {
    const costs_person *found = find_person(book, person);
    if (found == NULL || out == NULL) return false;
    for (uint32_t index = 0; index < COSTS_DAYS; index++) {
        if (found->days[index].used != 0 && found->days[index].day == day) {
            costs_figures_to_view(&found->days[index].figures, &found->days[index].high, out);
            return true;
        }
    }
    return false;
}

bool costs_talk_of(const costs_book *book, uint64_t talk, costs_figures_view *out) {
    const costs_talk *found = find_talk(book, talk);
    if (found == NULL || out == NULL) return false;
    costs_figures_to_view(&found->figures, &found->high, out);
    return true;
}

uint64_t costs_bill_of(const costs_book *book, uint64_t purse, uint32_t year_month) {
    if (book == NULL || purse == 0) return UINT64_MAX;
    for (uint32_t index = 0; index < COSTS_BILLS; index++) {
        const costs_bill *bill = &book->bills[index];
        if (bill->used != 0 && bill->purse == purse && bill->year_month == year_month) {
            return bill->overflow != 0 ? UINT64_MAX : bill->amount;
        }
    }
    return UINT64_MAX;
}

uint32_t costs_day_from_us(int64_t time_us) {
    int64_t days = 0;
    uint32_t result = 0;
    if (time_us < 0) return COSTS_DAY_UNKNOWN;
    days = time_us / day_micros;
    if (days >= (int64_t)UINT32_MAX) return COSTS_DAY_UNKNOWN;
    result = days & UINT32_MAX;
    return result;
}

static uint32_t civil_month_of(int64_t days) {
    int64_t shifted = days + 719468;
    int64_t era = (shifted >= 0 ? shifted : shifted - 146096) / 146097;
    uint64_t day_of_era = (uint64_t)(shifted - era * 146097);
    uint64_t year_of_era = (day_of_era - day_of_era / 1460 + day_of_era / 36524 - day_of_era / 146096) / 365;
    int64_t year = (int64_t)year_of_era + era * 400;
    uint64_t day_of_year = day_of_era - (365 * year_of_era + year_of_era / 4 - year_of_era / 100);
    uint64_t month_part = (5 * day_of_year + 2) / 153;
    uint64_t month = month_part < 10 ? month_part + 3 : month_part - 9;
    uint32_t packed = 0;
    if (month <= 2) year++;
    if (year < 0 || year > 40000000) return COSTS_MONTH_UNKNOWN;
    packed = (year * 100 + (int64_t)month) & UINT32_MAX;
    return packed;
}

uint32_t costs_month_from_us(int64_t time_us) {
    if (time_us <= 0) return COSTS_MONTH_UNKNOWN;
    return civil_month_of(time_us / day_micros);
}
