#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/io/reqtime/src/reqtime_internal.h"

bool reqtime_init(reqtime *times, const reqtime_config *config) {
    memset(times, 0, sizeof *times);
    if (config->clock == NULL || config->files == NULL) return false;
    times->book.clock = config->clock;
    times->store.files = config->files;
    times->store.limits = config->limits;
    times->book.sums.at_us = posix_clock_now_us(config->clock);
    times->began_us = times->book.sums.at_us;
    times->flushed_us = times->began_us;
    times->follow.behind = true;
    return true;
}

static void go_on(reqtime_book *book) {
    uint64_t now = posix_clock_now_us(book->clock);
    if (now <= book->sums.at_us) return;
    book->sums.spent_us[book->now_in] += now - book->sums.at_us;
    book->sums.at_us = now;
}

reqtime_mark reqtime_look(reqtime_book *book) {
    go_on(book);
    return book->sums;
}

reqtime_class reqtime_enter(reqtime_book *book, reqtime_class entered) {
    reqtime_class was = book->now_in;
    go_on(book);
    book->sums.entered[entered]++;
    book->now_in = entered;
    return was;
}

void reqtime_leave(reqtime_book *book, reqtime_class back) {
    go_on(book);
    book->now_in = back;
}

uint32_t reqtime_between(uint64_t from, uint64_t until) {
    return until <= from ? 0 : core_at_most_u32(until - from, UINT32_MAX);
}

void reqtime_spread(timerow *row, const reqtime_mark *from, const reqtime_mark *until) {
    row->own_us = reqtime_between(from->spent_us[REQTIME_OWN], until->spent_us[REQTIME_OWN]);
    row->sync_us = reqtime_between(from->spent_us[REQTIME_SYNC], until->spent_us[REQTIME_SYNC]);
    row->outside_us = reqtime_between(from->spent_us[REQTIME_OUTSIDE], until->spent_us[REQTIME_OUTSIDE]);
    row->still_us = reqtime_between(from->spent_us[REQTIME_STILL], until->spent_us[REQTIME_STILL]);
    row->syncs = core_at_most_u16(until->entered[REQTIME_SYNC] - from->entered[REQTIME_SYNC], UINT16_MAX);
    row->calls = core_at_most_u16(until->entered[REQTIME_OUTSIDE] - from->entered[REQTIME_OUTSIDE], UINT16_MAX);
}

void reqtime_date(const reqtime *times, timerow *row, uint64_t at_us) {
    int64_t now = posix_clock_utc_us(times->book.clock);
    if (now > 0) row->began_us = now - (int64_t)reqtime_between(at_us, times->book.sums.at_us);
}

void reqtime_turn_begin(reqtime *times) {
    times->turn = (reqtime_turn){.began = reqtime_look(&times->book)};
    times->turn.part = times->turn.began;
}

static uint64_t awake(const reqtime_mark *from, const reqtime_mark *until) {
    return until->at_us - from->at_us - (until->spent_us[REQTIME_STILL] - from->spent_us[REQTIME_STILL]);
}

void reqtime_turn_part(reqtime *times, uint8_t part) {
    reqtime_mark now = reqtime_look(&times->book);
    uint64_t busy = awake(&times->turn.part, &now);
    if (busy > times->turn.longest_us) {
        times->turn.longest_us = busy;
        times->turn.longest = part;
    }
    times->turn.part = now;
}

void reqtime_turn_end(reqtime *times, core_str_t longest) {
    const reqtime_mark *began = &times->turn.began;
    timerow row = {.kind = TIMEROW_TURN, .ended = TIMEROW_WHOLE};
    if (awake(began, &times->turn.part) <= REQTIME_SLOW_TURN_US) return;
    row.whole_us = reqtime_between(began->at_us, times->turn.part.at_us);
    row.longest_us = core_at_most_u32(times->turn.longest_us, UINT32_MAX);
    row.bytes_out = reqtime_between(began->written, times->turn.part.written);
    reqtime_spread(&row, began, &times->turn.part);
    reqtime_date(times, &row, began->at_us);
    timerow_name(&row, longest);
    reqtime_put(&times->store, &row, TIMEROW_LAYOUT);
}

bool reqtime_flush_due(const reqtime *times) {
    if (times->store.held == 0) return false;
    if (times->store.held >= REQTIME_FLUSH_ROWS) return true;
    return times->book.sums.at_us - times->flushed_us >= REQTIME_FLUSH_US;
}

reqtime_kept reqtime_flush(reqtime *times) {
    times->flushed_us = times->book.sums.at_us;
    times->follow.behind = true;
    return reqtime_store_flush(&times->store);
}

void reqtime_live(reqtime *times, timelife *life) {
    timerow row;
    if (life->kind == TIMELIFE_START) life->whole_us = reqtime_between(times->began_us, reqtime_look(&times->book).at_us);
    row = timelife_row(life);
    reqtime_date(times, &row, reqtime_look(&times->book).at_us);
    reqtime_put(&times->store, &row, TIMEROW_LAYOUT_LIFE);
}
