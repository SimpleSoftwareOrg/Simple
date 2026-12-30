#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/base/core/units.h"
#include "systems/factory_crew/work/costs/src/costs_glue.h"

static const int64_t reset_moved_us = (int64_t)COSTS_RESET_MOVED_S * CORE_MICROS_PER_SECOND;

void costs_clear_work(costs_book *book) {
    memset(&book->work, 0, sizeof book->work);
}

bool costs_run_fills(const costs_run *run, const costs_window *window) {
    if (run->run == 0 || run->account != window->account) return false;
    return run->limit_group == CREW_LIMIT_WHOLE_ACCOUNT || run->limit_group == window->limit_group;
}

bool costs_split_gives_share(const costs_split_note *note, const costs_run *run) {
    return note->is_week && run->limit_group == note->limit_group;
}

static bool is_next_window(const costs_window *window, const crew_limit_seen *event) {
    if ((event->known & CREW_LIMIT_KNOWN_RESET) == 0 || window->last_resets_us == 0) return false;
    return event->resets_us - window->last_resets_us >= reset_moved_us;
}

static uint32_t first_sample(costs_window *window, const crew_limit_seen *event) {
    bool fell = window->highest_ppm >= event->used_ppm + SHARESPLIT_POINT_PPM;
    uint32_t first_ppm = fell ? window->highest_ppm : 0;
    if (!fell && !is_next_window(window, event)) return window->before_ppm;
    window->not_explained_ppm =
        costs_sat_add_u64(window->not_explained_ppm, window->highest_ppm - window->before_ppm);
    window->before_ppm = 0;
    window->highest_ppm = 0;
    window->last_resets_us = 0;
    return first_ppm;
}

static void learn_reset(costs_window *window, const crew_limit_seen *event) {
    int64_t moved_us = event->resets_us - window->last_resets_us;
    if ((event->known & CREW_LIMIT_KNOWN_RESET) == 0) return;
    if (window->last_resets_us == 0 || moved_us > -reset_moved_us) window->last_resets_us = event->resets_us;
}

static void note_baseline(costs_window *window, const crew_limit_seen *event) {
    window->has_before = 1;
    window->before_ppm = event->used_ppm;
    window->highest_ppm = event->used_ppm;
    learn_reset(window, event);
}

static bool add_pending(costs_work *work, const costs_run *run, uint32_t place, uint64_t *price_sum) {
    bool price_known = (run->figures.known & CREW_COST_KNOWN_PRICE) != 0 &&
                       run->figures.list_price <= SHARESPLIT_PRICE_MOST;
    uint64_t list_price = price_known ? run->figures.list_price : 0;
    if (list_price > SHARESPLIT_PRICE_MOST - *price_sum) return false;
    *price_sum += list_price;
    work->runs[place] = (sharesplit_run){.run = run->run, .list_price = list_price, .price_known = price_known};
    return true;
}

static uint32_t gather_pending(costs_book *book, uint32_t window_index) {
    uint64_t bit = UINT64_C(1) << window_index;
    uint64_t price_sum = 0;
    uint32_t count = 0;
    for (uint32_t index = 0; index < COSTS_RUNS && count < COSTS_BATCH_MOST; index++) {
        const costs_run *run = &book->runs[index];
        if (run->run == 0 || (run->pending_mask & bit) == 0) continue;
        if (!add_pending(&book->work, run, count, &price_sum)) break;
        book->work.indices[count] = index & UINT16_MAX;
        count++;
    }
    return count;
}

static bool has_running_run(const costs_book *book, const costs_window *window) {
    for (uint32_t index = 0; index < COSTS_RUNS; index++) {
        if (book->runs[index].ended == 0 && costs_run_fills(&book->runs[index], window)) return true;
    }
    return false;
}

static void finish_pending_batch(costs_book *book, const costs_split_note *note) {
    uint64_t bit = UINT64_C(1) << note->window_index;
    for (uint32_t index = 0; index < note->count; index++) {
        costs_run *run = &book->runs[book->work.indices[index]];
        run->pending_mask &= ~bit;
        if (!book->work.parts[index].known && costs_split_gives_share(note, run)) run->share_missing = 1;
    }
}

static void note_highest(costs_window *window, uint32_t used_ppm) {
    if (used_ppm > window->highest_ppm) window->highest_ppm = used_ppm;
}

static void record_split_answer(costs_book *book, uint32_t used_ppm, const sharesplit_answer *answer,
                                costs_split_note *note) {
    costs_window *window = &book->windows[note->window_index];
    note->moved = answer->moved;
    if (!answer->moved) {
        note_highest(window, used_ppm);
        return;
    }
    window->before_ppm = used_ppm;
    window->highest_ppm = used_ppm;
    window->not_explained_ppm = costs_sat_add_u64(window->not_explained_ppm, answer->not_explained_ppm);
    window->runs_without_price = costs_sat_add_u32(window->runs_without_price, answer->runs_without_price);
    finish_pending_batch(book, note);
}

static void run_split_on_window(costs_book *book, costs_window *window, const crew_limit_seen *event,
                                costs_split_note *note) {
    sharesplit_question question = {.runs = book->work.runs, .after_ppm = event->used_ppm};
    sharesplit_answer answer;
    question.before_ppm = first_sample(window, event);
    learn_reset(window, event);
    note->count = gather_pending(book, note->window_index);
    question.count = note->count;
    if (note->count == 0 && has_running_run(book, window)) {
        note_highest(window, event->used_ppm);
        return;
    }
    if (!sharesplit_add(&window->split, &question, book->work.parts, &answer)) return;
    record_split_answer(book, event->used_ppm, &answer, note);
}

static bool sample_valid(costs_book *book, const crew_limit_seen *event) {
    if ((event->known & CREW_LIMIT_KNOWN_USED) == 0) return false;
    if (event->used_ppm > SHARESPLIT_USED_MOST_PPM) {
        book->refused_splits = costs_sat_add_u32(book->refused_splits, 1);
        return false;
    }
    return true;
}

void costs_split_run_event(costs_book *book, const crew_limit_seen *event, costs_split_note *note, bool keep_work) {
    costs_window_key key = {.account = event->account, .window = event->window, .limit_group = event->limit_group};
    costs_window *window = NULL;
    *note = (costs_split_note){0};
    if (!sample_valid(book, event)) return;
    window = costs_window_slot(book, key, &note->window_index);
    if (window == NULL) {
        book->dropped_windows = costs_sat_add_u32(book->dropped_windows, 1);
        return;
    }
    note->is_week = event->window == CREW_WINDOW_WEEK;
    note->limit_group = event->limit_group;
    if (window->has_before == 0) {
        note_baseline(window, event);
        return;
    }
    run_split_on_window(book, window, event, note);
    if (!keep_work) costs_clear_work(book);
}
