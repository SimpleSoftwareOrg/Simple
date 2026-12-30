#include <string.h>

#include "lib/base/core/narrow.h"
#include "lib/drv/reqtime/src/reqtime_internal.h"

enum { MILLIS_PER_SECOND = 1000, MICROS_PER_MILLI = 1000 };

bool reqtime_init(reqtime *times, const reqtime_config *config) {
    memset(times, 0, sizeof *times);
    if (config->clock.now_us == NULL || config->wall.ops == NULL || config->files.ops == NULL) return false;
    times->book.clock = config->clock;
    times->wall = config->wall;
    times->store.files = config->files;
    times->store.limits = config->limits;
    times->book.sums.at_us = config->clock.now_us(config->clock.context);
    times->flushed_us = times->book.sums.at_us;
    return true;
}

reqtime_mark reqtime_look(reqtime_book *book) {
    uint64_t now = book->clock.now_us(book->clock.context);
    if (now > book->sums.at_us) {
        book->sums.spent_us[book->now_in] += now - book->sums.at_us;
        book->sums.at_us = now;
    }
    return book->sums;
}

reqtime_class reqtime_enter(reqtime_book *book, reqtime_class entered) {
    reqtime_class was = book->now_in;
    (void)reqtime_look(book);
    book->sums.entered[entered]++;
    book->now_in = entered;
    return was;
}

void reqtime_leave(reqtime_book *book, reqtime_class back) {
    (void)reqtime_look(book);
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
    row->syncs = until->entered[REQTIME_SYNC] - from->entered[REQTIME_SYNC];
    row->calls = until->entered[REQTIME_OUTSIDE] - from->entered[REQTIME_OUTSIDE];
}

void reqtime_date(const reqtime *times, timerow *row, uint64_t at_us) {
    ports_wall_time_t now;
    uint32_t ago = reqtime_between(at_us, times->book.sums.at_us);
    if (times->wall.ops->now_utc(times->wall.ctx, &now) != PORTS_WALL_OK) return;
    if (now.sec <= 0 || now.sec > INT64_MAX / (MILLIS_PER_SECOND * MICROS_PER_MILLI) - 1) return;
    row->began_us = (now.sec * MILLIS_PER_SECOND + now.ms) * MICROS_PER_MILLI - (int64_t)ago;
}

void reqtime_turn_begin(reqtime *times) {
    times->turn = (reqtime_turn){.began = reqtime_look(&times->book)};
    times->turn.part = times->turn.began;
}

static uint64_t awake(const reqtime_mark *from, const reqtime_mark *until) {
    return until->at_us - from->at_us - (until->spent_us[REQTIME_STILL] - from->spent_us[REQTIME_STILL]);
}

void reqtime_turn_part(reqtime *times, core_str_t name) {
    reqtime_mark now = reqtime_look(&times->book);
    uint64_t busy = awake(&times->turn.part, &now);
    if (busy > times->turn.longest_us) {
        times->turn.longest_us = busy;
        times->turn.longest = name;
    }
    times->turn.part = now;
}

void reqtime_turn_end(reqtime *times, core_str_t name) {
    const reqtime_mark *began = &times->turn.began;
    timerow row = {.kind = TIMEROW_TURN, .ended = TIMEROW_WHOLE};
    reqtime_turn_part(times, name);
    if (awake(began, &times->turn.part) <= REQTIME_SLOW_TURN_US) return;
    row.whole_us = reqtime_between(began->at_us, times->turn.part.at_us);
    row.longest_us = core_at_most_u32(times->turn.longest_us, UINT32_MAX);
    row.bytes_out = reqtime_between(began->written, times->turn.part.written);
    reqtime_spread(&row, began, &times->turn.part);
    reqtime_date(times, &row, began->at_us);
    timerow_name(&row, times->turn.longest);
    reqtime_put(&times->store, &row);
}

bool reqtime_flush_due(const reqtime *times) {
    if (times->store.held == 0) return false;
    if (times->store.held >= REQTIME_ROWS / 2) return true;
    return times->book.sums.at_us - times->flushed_us >= REQTIME_FLUSH_US;
}

bool reqtime_flush(reqtime *times) {
    times->flushed_us = times->book.sums.at_us;
    return reqtime_store_flush(&times->store);
}
