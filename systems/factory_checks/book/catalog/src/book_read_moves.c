#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "systems/factory_checks/book/catalog/book_read.h"
#include "systems/factory_checks/book/catalog/src/book_rules.h"

static const book_move allowed[] = {
    {BOOK_MOVED_QUIET, BOOK_ALWAYS, BOOK_DRAWN, BOOK_BY_RULE},
    {BOOK_MOVED_MISSED, BOOK_DRAWN, BOOK_ALWAYS, BOOK_BY_RULE},
    {BOOK_MOVED_RED_BEFORE_GOOD, BOOK_DRAWN, BOOK_ALWAYS, BOOK_BY_RULE},
    {BOOK_MOVED_RED_DRAWN, BOOK_DRAWN, BOOK_ALWAYS, BOOK_BY_RULE},
    {BOOK_MOVED_TRIAL_GOOD, BOOK_TRIAL, BOOK_ALWAYS, BOOK_BY_RULE},
    {BOOK_MOVED_LIST, BOOK_TRIAL, BOOK_REMOVED, BOOK_BY_LIST},
    {BOOK_MOVED_LIST, BOOK_ALWAYS, BOOK_REMOVED, BOOK_BY_LIST},
    {BOOK_MOVED_LIST, BOOK_DRAWN, BOOK_REMOVED, BOOK_BY_LIST},
    {BOOK_MOVED_LIST, BOOK_ALWAYS, BOOK_TRIAL, BOOK_BY_LIST},
    {BOOK_MOVED_LIST, BOOK_REMOVED, BOOK_TRIAL, BOOK_BY_LIST},
    {BOOK_MOVED_LIST, BOOK_DRAWN, BOOK_TRIAL, BOOK_BY_LIST},
    {BOOK_MOVED_LIST, BOOK_TRIAL, BOOK_ALWAYS, BOOK_BY_LIST},
    {BOOK_MOVED_LIST, BOOK_REMOVED, BOOK_ALWAYS, BOOK_BY_LIST},
    {BOOK_MOVED_SET_BACK, BOOK_DRAWN, BOOK_ALWAYS, BOOK_BY_HAND},
    {BOOK_MOVED_OTHER_VERSION, BOOK_DRAWN, BOOK_ALWAYS, BOOK_BY_RULE},
    {BOOK_MOVED_PROTECTED, BOOK_DRAWN, BOOK_ALWAYS, BOOK_BY_RULE},
    {BOOK_MOVED_OTHER_SHARE, BOOK_DRAWN, BOOK_DRAWN, BOOK_BY_RULE},
    {BOOK_MOVED_SHARE_REFUSED, BOOK_DRAWN, BOOK_ALWAYS, BOOK_BY_RULE},
};

bool book_move_allowed(const book_move *move) {
    for (size_t index = 0; index < sizeof allowed / sizeof allowed[0]; index++) {
        const book_move *row = &allowed[index];
        if (row->why == move->why && row->from == move->from && row->to_state == move->to_state && row->by_whom == move->by_whom) return true;
    }
    return false;
}

static bool share_sound(const book_moved *moved) {
    if (moved->to_state == BOOK_REMOVED) return moved->share == 0;
    if (moved->to_state == BOOK_DRAWN) return moved->share != 0 && moved->share <= BOOK_EVERY_EDIT;
    return moved->share == BOOK_EVERY_EDIT;
}

static bool yes_sound(const book_moved *moved) {
    bool is_removed = moved->to_state == BOOK_REMOVED;
    if (!book_yes_fits(moved->yes, moved->yes_form) || book_digest_set(moved->proof) != is_removed) return false;
    return moved->yes == 0 ? !is_removed : moved->why == BOOK_MOVED_LIST;
}

static bool cause_sound(const book_moved *moved) {
    bool has_person = moved->run != 0 || moved->person != 0;
    if ((moved->rule != 0) != (moved->by_whom == BOOK_BY_RULE) || (has_person && moved->by_whom != BOOK_BY_HAND)) return false;
    return (moved->corner != BOOK_EVERY_CORNER) == (moved->to_state == BOOK_DRAWN);
}

static bool figures_sound(const book_moved *moved) {
    book_sums sums = {.wait_ms = moved->wait_ms,
                      .cpu_ms = moved->cpu_ms,
                      .ended = (uint64_t)moved->catches + moved->false_alarms + moved->unsteady,
                      .wait_timed = moved->wait_timed,
                      .cpu_timed = moved->cpu_timed,
                      .runs = moved->runs,
                      .reds = moved->reds,
                      .began = moved->began};
    if (!book_sums_sound(&sums) || (moved->most != 0) != (moved->runs != 0)) return false;
    if (moved->why == BOOK_MOVED_OTHER_VERSION) return moved->runs == 0;
    return moved->why != BOOK_MOVED_MISSED || moved->misses != 0;
}

bool book_moved_sound(const book_moved *moved) {
    book_move move = {.why = moved->why, .from = moved->from, .to_state = moved->to_state, .by_whom = moved->by_whom};
    if (moved->check == 0 || !book_move_allowed(&move)) return false;
    return share_sound(moved) && yes_sound(moved) && cause_sound(moved) && figures_sound(moved);
}

bool book_noisy_sound(const book_noisy *noisy) {
    uint64_t noise = (uint64_t)noisy->false_alarms + noisy->unsteady;
    if (noisy->check == 0 || noise > noisy->ended || noisy->ended > noisy->reds) return false;
    if (noisy->why == BOOK_NOISY_FALSE_ALARMS) return noise != 0 && noisy->false_alarms >= noisy->unsteady;
    return noisy->why == BOOK_NOISY_TRIAL || (noisy->why == BOOK_NOISY_UNSTEADY && noisy->unsteady > noisy->false_alarms);
}

bool book_stage_set_sound(const book_stage_set *stage) {
    return stage->yes != 0 && book_yes_fits(stage->yes, stage->yes_form);
}

static bool held_sound(ev_bytes rows) {
    for (size_t place = 0; place < rows.len; place += sizeof(book_held_row)) {
        book_held_row row;
        memcpy(&row, rows.bytes + place, sizeof row);
        if (row.check == 0) return false;
    }
    return true;
}

bool book_looked_sound(const book_looked *looked, ev_bytes rows) {
    if (rows.len != looked->held * sizeof(book_held_row) || !held_sound(rows)) return false;
    if (looked->next != 0 && looked->next < looked->looked) return false;
    return (uint64_t)looked->moved + looked->held <= looked->looked && looked->noisy <= looked->looked;
}
