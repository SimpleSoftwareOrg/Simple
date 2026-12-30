#include <stddef.h>
#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/mod/landing/hands/src/hands_part.h"

enum { HANDS_LAST_S = 2147483646 };

static hands_order *free_row(hands_desk *desk) {
    for (uint32_t index = 0; index < HANDS_ORDERS; index++) {
        if (desk->orders[index].state == HANDS_FREE) return &desk->orders[index];
    }
    return NULL;
}

static void begin(hands_order *row, uint64_t order, hands_form form) {
    memset(row, 0, sizeof *row);
    row->order = order;
    row->state = HANDS_IS_NEW;
    row->form = form & UINT8_MAX;
    row->tries = 1;
}

static void put_named(hands_order *row, uint32_t change, uint32_t version) {
    row->named[row->count] = (hands_named){.change = change, .version = version};
    row->count++;
}

void hands_fill_fit(hands_order *row, const ev_head *head, const landing_fit_wanted *event, ev_bytes tail) {
    begin(row, head->seq, HANDS_FIT);
    row->what = event->what;
    row->id_bytes = event->id_bytes;
    row->on_landing = event->on_landing;
    row->takes_back = event->takes_back;
    for (uint32_t place = 0; tail.len - place >= sizeof(landing_fit_row) && row->count < HANDS_STACK; place += sizeof(landing_fit_row)) {
        landing_fit_row one;
        memcpy(&one, tail.bytes + place, sizeof one);
        put_named(row, one.change, one.version);
    }
}

void hands_fill_move(hands_order *row, const ev_head *head, const landing_opened *event, ev_bytes tail) {
    begin(row, head->seq, HANDS_MOVE);
    row->what = event->line;
    row->id_bytes = event->id_bytes;
    row->project = event->project;
    row->attempt = event->attempt;
    memcpy(row->from_commit, event->from_commit, sizeof row->from_commit);
    memcpy(row->to_commit, event->to_commit, sizeof row->to_commit);
    memcpy(row->to_tree, event->to_tree, sizeof row->to_tree);
    for (uint32_t place = 0; tail.len - place >= sizeof(landing_opened_row) && row->count < HANDS_STACK; place += sizeof(landing_opened_row)) {
        landing_opened_row one;
        memcpy(&one, tail.bytes + place, sizeof one);
        put_named(row, one.change, one.version);
    }
}

static void put_late(hands_desk *desk, const ev_head *head, const landing_fit_wanted *event, ev_bytes tail) {
    landing_fit_row one = {.change = 0};
    if (tail.len >= sizeof one) memcpy(&one, tail.bytes, sizeof one);
    for (uint32_t index = 0; index < HANDS_LATE; index++) {
        if (desk->late[index].order != 0) continue;
        desk->late[index] = (hands_late){.order = head->seq, .named = {.change = one.change, .version = one.version},
                                         .on_landing = event->on_landing, .takes_back = event->takes_back,
                                         .count = event->changes, .id_bytes = event->id_bytes};
        return;
    }
}

static void take_late(hands_desk *desk, uint64_t order) {
    uint32_t kept = 0;
    for (uint32_t index = 0; index < HANDS_LATE; index++) {
        hands_late late = desk->late[index];
        memset(&desk->late[index], 0, sizeof late);
        if (late.order == 0 || late.order == order) continue;
        desk->late[kept] = late;
        kept++;
    }
}

void hands_desk_on_fit_wanted(hands_desk *desk, const ev_head *head, const landing_fit_wanted *event, ev_bytes tail) {
    hands_order *row = hands_fits_on_the_way(desk) < HANDS_FITS ? free_row(desk) : NULL;
    if (row != NULL) hands_fill_fit(row, head, event, tail);
    else put_late(desk, head, event, tail);
}

void hands_desk_belongs(hands_desk *desk, uint64_t order, uint32_t project) {
    hands_order *row = hands_row(desk, order);
    if (row != NULL) row->project = project;
}

void hands_desk_on_opened(hands_desk *desk, const ev_head *head, const landing_opened *event, ev_bytes tail) {
    hands_order *row = free_row(desk);
    if (row != NULL) hands_fill_move(row, head, event, tail);
}

void hands_desk_on_blob_close(hands_desk *desk, const ev_head *head, const io_blob_close *event) {
    hands_order *row = hands_row(desk, event->stream);
    if (row == NULL || row->state != HANDS_IS_NEW) return;
    if (!core_narrow_u32(event->bytes, &row->text_bytes)) return;
    row->state = HANDS_IS_WRITTEN;
    row->until_s = clockwake_end(head->time_us, HANDS_WRITE_MOST_S);
}

void hands_desk_on_blob_stored(hands_desk *desk, const ev_head *head, const io_blob_stored *event) {
    (void)head;
    hands_order *row = hands_row(desk, event->stream);
    if (row == NULL || row->state != HANDS_IS_WRITTEN || event->source != IO_SOURCE_PARTS) return;
    bool stored = event->outcome == IO_STORED_OK && event->bytes == row->text_bytes;
    row->until_s = 0;
    row->state = stored ? HANDS_WAITS : HANDS_IS_NEW;
    if (stored) memcpy(row->digest, event->hash, sizeof row->digest);
}

static hands_order *row_to_start(hands_desk *desk, uint64_t run_id) {
    for (uint32_t index = 0; index < HANDS_ORDERS; index++) {
        hands_order *row = &desk->orders[index];
        if (row->state == HANDS_WAITS && hands_run_id(row) == run_id) return row;
    }
    return NULL;
}

void hands_desk_on_start_wanted(hands_desk *desk, const ev_head *head, const proc_start_wanted *event) {
    (void)head;
    hands_order *row = row_to_start(desk, event->run_id);
    if (row == NULL) return;
    row->state = HANDS_RUNS;
    row->run_id = event->run_id;
    row->chunks = 0;
    row->seen_at_s = 0;
    row->output_bytes = 0;
    memset(row->output, 0, sizeof row->output);
    row->until_s = 0;
}

void hands_desk_on_output_stored(hands_desk *desk, const ev_head *head, const proc_output_stored *event) {
    (void)head;
    hands_order *row = hands_row_of_run(desk, event->run_id);
    if (row == NULL || event->stream != PROC_STREAM_STDOUT || event->length == 0) return;
    if (row->chunks < UINT32_MAX) row->chunks++;
    row->output_bytes = event->length;
    memcpy(row->output, event->hash, sizeof row->output);
}

void hands_desk_on_run_over(hands_desk *desk, const ev_head *head, const landing_run_over *event) {
    (void)head;
    hands_order *row = hands_row(desk, event->order);
    if (row == NULL || row->state != HANDS_RUNS || row->tries != event->try) return;
    if (event->how == LANDING_RUN_HANGS) row->seen_at_s = hands_was_told_to_hang;
    else row->state = HANDS_HAS_ENDED;
}

void hands_desk_on_fitted(hands_desk *desk, const ev_head *head, const landing_fitted *event) {
    (void)head;
    hands_order *row = hands_row(desk, event->wanted);
    if (row != NULL && row->form == HANDS_FIT) memset(row, 0, sizeof *row);
    if (row == NULL) take_late(desk, event->wanted);
}

void hands_desk_on_said(hands_desk *desk, const ev_head *head, const landing_said *event) {
    hands_order *row = hands_row(desk, event->order);
    if (row == NULL || row->form != HANDS_MOVE || event->program != LANDING_PROGRAM_MOVE) return;
    if (event->result != LANDING_SAID_NOT_KNOWN) {
        memset(row, 0, sizeof *row);
        return;
    }
    row->state = HANDS_WAITS;
    row->until_s = clockwake_end(head->time_us, hands_wait_s(row->tries));
    if (row->tries < UINT32_MAX) row->tries++;
}

void hands_desk_on_clock_tick(hands_desk *desk, const ev_head *head, const clock_tick *event) {
    (void)head;
    desk->wake_s = 0;
    for (uint32_t index = 0; index < HANDS_ORDERS; index++) {
        hands_order *row = &desk->orders[index];
        if (row->state == HANDS_RUNS && row->seen_at_s == 0 && event->at_s < HANDS_LAST_S) row->seen_at_s = event->at_s + 1;
    }
}

void hands_desk_on_started(hands_desk *desk, const ev_head *head, const ev_started *event) {
    (void)head;
    desk->starts = event->starts;
    desk->wake_s = 0;
    for (uint32_t index = 0; index < HANDS_ORDERS; index++) {
        hands_order *row = &desk->orders[index];
        if (row->state == HANDS_RUNS) row->seen_at_s = hands_lost_its_process;
        if (row->state != HANDS_IS_WRITTEN) continue;
        row->state = HANDS_IS_NEW;
        row->until_s = 0;
    }
}
