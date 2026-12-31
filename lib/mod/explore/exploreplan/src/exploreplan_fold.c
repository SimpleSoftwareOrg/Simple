#include "lib/mod/explore/catalog/explore_read.h"
#include "lib/mod/explore/exploreplan/src/exploreplan_part.h"

void exploreplan_book_on_version_told(exploreplan_book *book, const ev_head *head,
                                      const explore_version_told *event, ev_bytes tail) {
    exploreplan_telling telling = {.head = head, .event = event, .tail = tail};
    exploreplan_take_told(book, &telling);
}

static void note_emit_time(exploreplan_book *book, uint32_t target, int64_t emit_us) {
    uint32_t target_idx = exploreplan_target_index_by_id(book, target);
    if (target_idx != EXPLOREPLAN_NO_INDEX) {
        book->targets[target_idx].has_emitted = 1;
        book->targets[target_idx].last_emit_us = emit_us;
    }
    for (uint32_t idx = 0; idx < EXPLOREPLAN_MAX_STOPS; idx++) {
        exploreplan_pending_stop *stop = &book->stops[idx];
        if (stop->used == 0 || stop->record.target != target) continue;
        stop->has_emitted = 1;
        stop->last_emit_us = emit_us;
    }
}

void exploreplan_book_on_target(exploreplan_book *book, const ev_head *head, const explore_target *event) {
    note_emit_time(book, event->target, head->time_us);
    if (event->is_on == 0) {
        exploreplan_remove_stop(book, event->target, event->version);
        return;
    }
    uint32_t row_idx = exploreplan_row_index_by_target_version(book, event->target, event->version);
    if (row_idx == EXPLOREPLAN_NO_INDEX) return;
    book->rows[row_idx].dirty = 0;
    book->rows[row_idx].announced = 1;
}

uint8_t exploreplan_tally_refusal(const exploreplan_book *book, const explore_tally *event) {
    if (!explore_tally_sound(event)) return EXPLORE_REFUSED_CONTRADICTS;
    bool is_known = exploreplan_row_index_by_target_version(book, event->target, event->version) != EXPLOREPLAN_NO_INDEX;
    return is_known ? 0 : EXPLORE_REFUSED_VERSION_NOT_KNOWN;
}

uint8_t exploreplan_rested_refusal(const exploreplan_book *book, const explore_rested *event) {
    bool is_known = exploreplan_row_index_by_target_version(book, event->target, event->version) != EXPLOREPLAN_NO_INDEX;
    return is_known ? 0 : EXPLORE_REFUSED_VERSION_NOT_KNOWN;
}

void exploreplan_book_on_tally(exploreplan_book *book, const ev_head *head, const explore_tally *event) {
    (void)head;
    if (exploreplan_tally_refusal(book, event) != 0) return;
    exploreplan_row *row = &book->rows[exploreplan_row_index_by_version(book, event->version)];
    explorepick_result result = {.version = event->version, .steps = event->steps,
                                 .new_things = event->fresh, .finds = event->finds,
                                 .pieces = event->pieces, .dropped = event->dropped};
    if (explorepick_ended(&row->pick, &result) && event->fresh != 0) row->pick.dull_pieces = event->dull_pieces;
}

void exploreplan_book_on_rested(exploreplan_book *book, const ev_head *head, const explore_rested *event) {
    (void)head;
    if (exploreplan_rested_refusal(book, event) != 0) return;
    exploreplan_row *row = &book->rows[exploreplan_row_index_by_version(book, event->version)];
    if (event->until_us > row->rested_until_us) row->rested_until_us = event->until_us;
}

void exploreplan_book_on_case_opened(exploreplan_book *book, const ev_head *head, const explore_case_opened *event) {
    (void)head;
    uint32_t tgt_idx = exploreplan_target_index_by_id(book, event->target);
    if (tgt_idx == EXPLOREPLAN_NO_INDEX || book->targets[tgt_idx].open_cases == UINT32_MAX) return;
    book->targets[tgt_idx].open_cases++;
}

void exploreplan_book_on_case_closed(exploreplan_book *book, const ev_head *head, const explore_case_closed *event) {
    (void)head;
    uint32_t tgt_idx = exploreplan_target_index_by_id(book, event->target);
    if (tgt_idx == EXPLOREPLAN_NO_INDEX || book->targets[tgt_idx].open_cases == 0) return;
    book->targets[tgt_idx].open_cases--;
}

void exploreplan_book_on_switched(exploreplan_book *book, const ev_head *head, const explore_switched *event) {
    (void)head;
    if (event->is_on != 0 && event->caller != EXPLORE_CALLER_PERSON) return;
    if (event->target == 0) {
        book->search_on = event->is_on == 0 ? 0 : 1;
        return;
    }
    if (event->is_on != 0 && book->search_on == 0) return;
    uint32_t tgt_idx = exploreplan_target_index_by_id(book, event->target);
    if (tgt_idx != EXPLOREPLAN_NO_INDEX) book->targets[tgt_idx].person_held = event->is_on == 0 ? 1 : 0;
}

void exploreplan_book_on_refused(exploreplan_book *book, const ev_head *head, const explore_refused *event) {
    (void)head;
    book->last_refused_reason = event->reason;
    if (book->refused_count < UINT32_MAX) book->refused_count++;
}

void exploreplan_book_on_clock_tick(exploreplan_book *book, const ev_head *head, const clock_tick *event) {
    (void)event;
    book->wake_s = 0;
    exploreplan_pass_time(book, head);
}

void exploreplan_book_on_clock_wake(exploreplan_book *book, const ev_head *head, const clock_wake *event) {
    (void)head;
    book->wake_s = clockwake_fold(book->wake_s, event);
}

void exploreplan_book_on_started(exploreplan_book *book, const ev_head *head, const ev_started *event) {
    (void)head;
    book->wake_s = 0;
    book->starts = event->starts;
}
