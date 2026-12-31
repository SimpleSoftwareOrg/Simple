#include <string.h>

#include "lib/mod/explore/catalog/explore_read.h"
#include "lib/mod/explore/exploreplan/src/exploreplan_part.h"

typedef struct exploreplan_word {
    const ev_head *head;
    const explore_version_told *event;
    exploreplan_target_ref ref;
    uint64_t name_no;
    uint32_t target_idx;
    uint8_t has_screen;
} exploreplan_word;

void exploreplan_mark_row(exploreplan_row *row, uint64_t told, uint8_t why) {
    row->told = told;
    row->dirty = 1;
    if (row->announced != 0) row->why = why;
}

void exploreplan_pass_time(exploreplan_book *book, const ev_head *head) {
    if (!ev_time_known(head)) return;
    for (uint32_t idx = 0; idx < EXPLOREPLAN_MAX_ROWS; idx++) {
        exploreplan_row *row = &book->rows[idx];
        if (row->used == 0 || row->has_changed == 0) continue;
        if (row->changed_known == 0) {
            row->changed_known = 1;
            row->changed_us = head->time_us;
        } else if (exploreplan_elapsed_s(head->time_us, row->changed_us, EXPLOREPLAN_DAY_S)) {
            row->has_changed = 0;
            row->pick.rank = exploreplan_pick_rank(exploreplan_row_rank(row));
            exploreplan_mark_row(row, 0, EXPLORE_TARGET_OTHER_RANK);
        }
    }
}

static void apply_word(exploreplan_row *row, const exploreplan_word *word) {
    uint8_t what = word->event->what;
    if (what == EXPLORE_TOLD_CHANGED) {
        row->has_changed = 1;
        row->changed_known = ev_time_known(word->head) ? 1 : 0;
        row->changed_us = ev_time_known(word->head) ? word->head->time_us : 0;
    }
    if (what == EXPLORE_TOLD_RELEASE) row->in_step = 1;
    if (what == EXPLORE_TOLD_LIVE) row->live = 1;
    if (what == EXPLORE_TOLD_NOT_LIVE) row->live = 0;
    if (what == EXPLORE_TOLD_LIVE || what == EXPLORE_TOLD_NOT_LIVE) row->in_step = 0;
    if (word->event->good_version != 0) row->good_version = word->event->good_version;
    row->pick.rank = exploreplan_pick_rank(exploreplan_row_rank(row));
}

static void change_row(exploreplan_row *row, const exploreplan_word *word) {
    explorepick_rank rank = row->pick.rank;
    uint64_t good_version = row->good_version;
    uint8_t live = row->live;
    uint8_t why = 0;
    apply_word(row, word);
    if (row->good_version != good_version) why = EXPLORE_TARGET_OTHER_WEIGHT;
    if (row->pick.rank != rank) why = EXPLORE_TARGET_OTHER_RANK;
    if (row->live != live) why = EXPLORE_TARGET_LIVE;
    if (why != 0) exploreplan_mark_row(row, word->head->seq, why);
}

static void set_side(exploreplan_book *book, exploreplan_row *row, uint8_t has_screen) {
    row->has_screen = has_screen;
    row->screens_first = 0;
    memset(row->screens_digest, 0, EXPLORE_DIGEST_BYTES);
    if (has_screen != EXPLORE_SCREEN_YES) return;
    if (book->screens_first == 0) book->screens_first = row->pick.version;
    row->screens_first = book->screens_first;
    memcpy(row->screens_digest, book->screens_digest, EXPLORE_DIGEST_BYTES);
}

static void renew_row(exploreplan_book *book, exploreplan_row *row, uint8_t has_screen, uint64_t told) {
    exploreplan_off off = {.told = told, .why = EXPLORE_TARGET_OTHER_SCREENS};
    if (row->announced != 0) exploreplan_add_stop(book, row, &off);
    book->next_version++;
    explorepick_renew(&row->pick, book->next_version);
    set_side(book, row, has_screen);
    row->rested_until_us = 0;
    row->announced = 0;
    row->told = told;
    row->why = EXPLORE_TARGET_OTHER_SCREENS;
    row->dirty = 1;
}

static bool is_older(const exploreplan_row *row, const exploreplan_row *best) {
    if (best == NULL || row->app_first < best->app_first) return true;
    return row->app_first == best->app_first && row->pick.version < best->pick.version;
}

static exploreplan_row *oldest_with_screen(exploreplan_book *book, uint64_t last_version) {
    exploreplan_row *best = NULL;
    for (uint32_t idx = 0; idx < EXPLOREPLAN_MAX_ROWS; idx++) {
        exploreplan_row *row = &book->rows[idx];
        if (row->used == 0 || row->has_screen != EXPLORE_SCREEN_YES || row->pick.version > last_version) continue;
        if (is_older(row, best)) best = row;
    }
    return best;
}

static bool stops_have_room(const exploreplan_book *book) {
    uint32_t needed = exploreplan_stop_count(book);
    for (uint32_t idx = 0; idx < EXPLOREPLAN_MAX_ROWS; idx++) {
        const exploreplan_row *row = &book->rows[idx];
        if (row->used != 0 && row->has_screen == EXPLORE_SCREEN_YES && row->announced != 0) needed++;
    }
    return needed <= EXPLOREPLAN_MAX_STOPS;
}

static void apply_screens(exploreplan_book *book, const ev_head *head, const explore_version_told *event) {
    uint64_t last_version = book->next_version;
    book->has_screens = 1;
    book->screens_first = 0;
    memcpy(book->screens_digest, event->screens_digest, EXPLORE_DIGEST_BYTES);
    exploreplan_row *row = oldest_with_screen(book, last_version);
    while (row != NULL) {
        renew_row(book, row, EXPLORE_SCREEN_YES, head->seq);
        row = oldest_with_screen(book, last_version);
    }
}

static bool same_screens(const exploreplan_book *book, const explore_version_told *event) {
    return book->has_screens != 0 && memcmp(book->screens_digest, event->screens_digest, EXPLORE_DIGEST_BYTES) == 0;
}

static uint8_t take_screens(exploreplan_book *book, const ev_head *head, const explore_version_told *event) {
    if (same_screens(book, event)) return 0;
    if (!stops_have_room(book)) return EXPLORE_REFUSED_VERSIONS_FULL;
    apply_screens(book, head, event);
    return 0;
}

static void fold_screens(exploreplan_book *book, const ev_head *head, const explore_version_told *event) {
    if (!same_screens(book, event) && stops_have_room(book)) apply_screens(book, head, event);
}

static void open_target(exploreplan_book *book, uint32_t target_idx, const exploreplan_word *word) {
    exploreplan_target *target = &book->targets[target_idx];
    memset(target, 0, sizeof *target);
    book->next_target++;
    target->name_no = word->name_no;
    target->last_emit_us = INT64_MIN;
    target->target = book->next_target;
    target->project = word->ref.project;
    target->name_bytes = word->ref.name_bytes;
    target->kind = word->ref.kind;
    target->used = 1;
    memcpy(target->name, word->ref.name, word->ref.name_bytes);
}

static bool same_side(const exploreplan_book *book, const exploreplan_hist_entry *entry, uint8_t has_screen) {
    if (has_screen != EXPLORE_SCREEN_YES) return entry->last_screens_first == 0;
    return book->screens_first != 0 && entry->last_screens_first == book->screens_first;
}

static void number_row(exploreplan_book *book, exploreplan_row *row, const exploreplan_word *word) {
    exploreplan_target *target = &book->targets[row->target_idx];
    uint32_t place = exploreplan_hist_find(target, row->app_digest);
    bool is_known = place != EXPLOREPLAN_NO_INDEX;
    if (is_known && same_side(book, &target->hist[place], word->has_screen)) {
        row->pick.version = target->hist[place].last_version;
        row->announced = exploreplan_has_stop(book, row->target, row->pick.version) ? 1 : 0;
        exploreplan_remove_stop(book, row->target, row->pick.version);
        row->why = word->event->what == EXPLORE_TOLD_LIVE ? EXPLORE_TARGET_LIVE : EXPLORE_TARGET_OTHER_RANK;
    } else {
        book->next_version++;
        row->pick.version = book->next_version;
        row->why = word->target_idx == EXPLOREPLAN_NO_INDEX ? EXPLORE_TARGET_FIRST_SEEN : EXPLORE_TARGET_OTHER_APP;
    }
    bool is_lost = target->hist_lost != 0 && word->event->what != EXPLORE_TOLD_CHANGED;
    row->app_first = is_lost ? 0 : row->pick.version;
    if (!is_known) return;
    row->app_first = target->hist[place].app_first;
    exploreplan_hist_drop(target, place);
}

static void open_row(exploreplan_book *book, exploreplan_row *row, uint32_t target_idx, const exploreplan_word *word) {
    exploreplan_target *target = &book->targets[target_idx];
    memset(row, 0, sizeof *row);
    row->target_idx = target_idx;
    row->target = target->target;
    row->pick.number = target->target;
    row->pick.kind = target->kind;
    row->pick.weight = EXPLOREPLAN_DEFAULT_WEIGHT;
    row->told = word->head->seq;
    row->dirty = 1;
    row->used = 1;
    memcpy(row->app_digest, word->event->app_digest, EXPLORE_DIGEST_BYTES);
    number_row(book, row, word);
    set_side(book, row, word->has_screen);
    apply_word(row, word);
    target->row_count++;
}

static uint32_t find_row_place(const exploreplan_book *book) {
    uint32_t row_idx = exploreplan_find_free_row(book);
    if (row_idx != EXPLOREPLAN_NO_INDEX) return row_idx;
    row_idx = exploreplan_find_evict_row(book);
    if (row_idx == EXPLOREPLAN_NO_INDEX || !exploreplan_can_leave(book, &book->rows[row_idx])) return EXPLOREPLAN_NO_INDEX;
    return row_idx;
}

typedef struct exploreplan_place {
    uint32_t row_idx;
    uint32_t target_idx;
} exploreplan_place;

static bool resolve_add_place(const exploreplan_book *book, const exploreplan_word *word, exploreplan_place *place) {
    place->row_idx = find_row_place(book);
    if (place->row_idx == EXPLOREPLAN_NO_INDEX) return false;
    place->target_idx = word->target_idx;
    if (place->target_idx == EXPLOREPLAN_NO_INDEX) {
        bool is_full = book->rows[place->row_idx].used != 0;
        uint32_t releasing = is_full ? book->rows[place->row_idx].target_idx : EXPLOREPLAN_NO_INDEX;
        place->target_idx = exploreplan_find_free_target(book, releasing);
    }
    return place->target_idx != EXPLOREPLAN_NO_INDEX;
}

static void commit_add_row(exploreplan_book *book, const exploreplan_word *word, const exploreplan_place *place) {
    exploreplan_off off = {.told = word->head->seq, .why = EXPLORE_TARGET_PLACE_NEEDED};
    if (book->rows[place->row_idx].used != 0) exploreplan_drop_row(book, place->row_idx, &off);
    if (word->target_idx == EXPLOREPLAN_NO_INDEX) open_target(book, place->target_idx, word);
    open_row(book, &book->rows[place->row_idx], place->target_idx, word);
}

static uint8_t add_row(exploreplan_book *book, const exploreplan_word *word) {
    exploreplan_place place;
    if (!resolve_add_place(book, word, &place)) return EXPLORE_REFUSED_VERSIONS_FULL;
    commit_add_row(book, word, &place);
    return 0;
}

static void commit_end_row(exploreplan_book *book, uint32_t row_idx, const exploreplan_word *word) {
    exploreplan_off off = {.told = word->head->seq, .why = EXPLORE_TARGET_GONE};
    exploreplan_row *row = &book->rows[row_idx];
    if (word->event->good_version != 0) row->good_version = word->event->good_version;
    exploreplan_drop_row(book, row_idx, &off);
}

static uint8_t end_row(exploreplan_book *book, uint32_t row_idx, const exploreplan_word *word) {
    if (!exploreplan_can_leave(book, &book->rows[row_idx])) return EXPLORE_REFUSED_VERSIONS_FULL;
    commit_end_row(book, row_idx, word);
    return 0;
}

static bool has_other_side(const exploreplan_row *row, const exploreplan_word *word) {
    if (word->event->has_screen == EXPLORE_SCREEN_NOT_KNOWN || word->event->what == EXPLORE_TOLD_NOT_LIVE) return false;
    return (row->has_screen == EXPLORE_SCREEN_YES) != (word->has_screen == EXPLORE_SCREEN_YES);
}

static uint8_t tell_row(exploreplan_book *book, exploreplan_row *row, const exploreplan_word *word) {
    if (has_other_side(row, word)) {
        if (!exploreplan_can_leave(book, row)) return EXPLORE_REFUSED_VERSIONS_FULL;
        renew_row(book, row, word->has_screen, word->head->seq);
    }
    change_row(row, word);
    return 0;
}

static uint32_t existing_row(const exploreplan_book *book, const exploreplan_word *word) {
    if (word->target_idx == EXPLOREPLAN_NO_INDEX) return EXPLOREPLAN_NO_INDEX;
    return exploreplan_row_index_by_app(book, word->target_idx, word->event->app_digest);
}

static uint8_t place_word(exploreplan_book *book, const exploreplan_word *word) {
    uint8_t what = word->event->what;
    uint32_t row_idx = existing_row(book, word);
    if (row_idx == EXPLOREPLAN_NO_INDEX) {
        return what == EXPLORE_TOLD_GONE || what == EXPLORE_TOLD_NOT_LIVE ? 0 : add_row(book, word);
    }
    if (what == EXPLORE_TOLD_GONE) return end_row(book, row_idx, word);
    return tell_row(book, &book->rows[row_idx], word);
}

static void fold_tell_row(exploreplan_book *book, exploreplan_row *row, const exploreplan_word *word) {
    if (has_other_side(row, word)) {
        if (!exploreplan_can_leave(book, row)) return;
        renew_row(book, row, word->has_screen, word->head->seq);
    }
    change_row(row, word);
}

static void fold_word(exploreplan_book *book, const exploreplan_word *word) {
    uint8_t what = word->event->what;
    uint32_t row_idx = existing_row(book, word);
    exploreplan_place place;
    if (row_idx == EXPLOREPLAN_NO_INDEX) {
        if (what != EXPLORE_TOLD_GONE && what != EXPLORE_TOLD_NOT_LIVE && resolve_add_place(book, word, &place)) {
            commit_add_row(book, word, &place);
        }
    } else if (what == EXPLORE_TOLD_GONE) {
        if (exploreplan_can_leave(book, &book->rows[row_idx])) commit_end_row(book, row_idx, word);
    } else {
        fold_tell_row(book, &book->rows[row_idx], word);
    }
}

static uint8_t prepare_program(const exploreplan_book *book, exploreplan_word *word) {
    if (!exploreplan_name_key(&word->ref, &word->name_no)) return EXPLORE_REFUSED_CONTRADICTS;
    word->target_idx = exploreplan_target_index_by_ref(book, &word->ref, word->name_no);
    word->has_screen = word->event->has_screen;
    if (word->has_screen == EXPLORE_SCREEN_NOT_KNOWN && word->target_idx != EXPLOREPLAN_NO_INDEX) {
        word->has_screen = book->targets[word->target_idx].has_screen;
    }
    if (word->has_screen == EXPLORE_SCREEN_YES && book->has_screens == 0) return EXPLORE_REFUSED_VERSION_NOT_KNOWN;
    return 0;
}

static void store_has_screen(exploreplan_book *book, const exploreplan_word *word) {
    uint32_t target_idx;
    if (word->event->has_screen == EXPLORE_SCREEN_NOT_KNOWN) return;
    target_idx = exploreplan_target_index_by_ref(book, &word->ref, word->name_no);
    if (target_idx != EXPLOREPLAN_NO_INDEX) book->targets[target_idx].has_screen = word->has_screen;
}

static uint8_t take_program(exploreplan_book *book, exploreplan_word *word) {
    uint8_t reason = prepare_program(book, word);
    if (reason != 0) return reason;
    reason = place_word(book, word);
    if (reason == 0) store_has_screen(book, word);
    return reason;
}

static void fold_program(exploreplan_book *book, exploreplan_word *word) {
    if (prepare_program(book, word) != 0) return;
    fold_word(book, word);
    store_has_screen(book, word);
}

static bool told_sound(const explore_version_told *event, ev_bytes tail) {
    return explore_version_told_sound(event) && tail.len == event->name_bytes;
}

static exploreplan_word make_word(const ev_head *head, const explore_version_told *event, ev_bytes tail) {
    return (exploreplan_word){.head = head, .event = event,
                              .ref = {.project = event->project, .kind = event->kind,
                                      .name_bytes = event->name_bytes, .name = tail.bytes}};
}

void exploreplan_fold_told(exploreplan_book *book, const ev_head *head,
                           const explore_version_told *event, ev_bytes tail) {
    exploreplan_word word;
    if (!told_sound(event, tail)) return;
    exploreplan_pass_time(book, head);
    if (event->what == EXPLORE_TOLD_SCREENS) {
        fold_screens(book, head, event);
        return;
    }
    word = make_word(head, event, tail);
    fold_program(book, &word);
}

uint8_t exploreplan_take_told(exploreplan_book *book, const ev_head *head,
                              const explore_version_told *event, ev_bytes tail) {
    exploreplan_word word;
    if (!told_sound(event, tail)) return EXPLORE_REFUSED_CONTRADICTS;
    exploreplan_pass_time(book, head);
    if (event->what == EXPLORE_TOLD_SCREENS) return take_screens(book, head, event);
    word = make_word(head, event, tail);
    return take_program(book, &word);
}
