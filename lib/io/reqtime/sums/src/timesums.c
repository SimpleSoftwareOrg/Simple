#include <string.h>

#include "lib/io/reqtime/sums/src/timesums_internal.h"

static const int64_t DAY_US = INT64_C(86400000000);
static const int64_t HOUR_US = INT64_C(3600000000);

bool timesums_is_asked(uint8_t kind) {
    static const bool asked[TIMEROW_KINDS] = {[TIMEROW_CALL] = true,    [TIMEROW_PAGE] = true,  [TIMEROW_PRESS] = true,
                                              [TIMEROW_PICTURE] = true, [TIMEROW_MEDIA] = true, [TIMEROW_HOOK] = true};
    return kind < TIMEROW_KINDS && asked[kind];
}

static uint32_t number_of(const timerow *row) {
    static const uint32_t FNV_BEGIN = 2166136261u;
    static const uint32_t FNV_TIMES = 16777619u;
    const uint8_t *signs = (const void *)row->name;
    uint32_t number = (FNV_BEGIN ^ row->kind) * FNV_TIMES;
    for (uint32_t place = 0; place < row->name_bytes; place++) number = (number ^ signs[place]) * FNV_TIMES;
    return number;
}

static bool is_named(const timesums_name *name, const timerow *row) {
    if (!name->used || name->kind != row->kind || name->text_bytes != row->name_bytes) return false;
    return memcmp(name->text, row->name, sizeof name->text) == 0;
}

static uint32_t place_of(timesums *sums, const timerow *row) {
    const uint32_t number = number_of(row);
    uint32_t free_place = TIMESUMS_NAMES;
    for (uint32_t place = 0; place < TIMESUMS_NAMES; place++) {
        if (sums->names[place].number == number && is_named(&sums->names[place], row)) return place;
        if (!sums->names[place].used && free_place == TIMESUMS_NAMES) free_place = place;
    }
    if (free_place == TIMESUMS_NAMES) return free_place;
    sums->names[free_place] = (timesums_name){.number = number, .text_bytes = row->name_bytes, .kind = row->kind, .used = true};
    memcpy(sums->names[free_place].text, row->name, sizeof row->name);
    return free_place;
}

static bool is_counted(const timesums *sums, uint32_t place) {
    for (uint32_t index = 0; index < TIMESUMS_DAYS; index++) {
        if (sums->days[index].totals[place].count > 0) return true;
    }
    return false;
}

static void forget_names(timesums *sums) {
    for (uint32_t place = 0; place < TIMESUMS_NAMES; place++) sums->names[place].used = is_counted(sums, place);
}

static timesums_day *day_for(timesums *sums, int64_t day) {
    timesums_day *held = &sums->days[(uint64_t)day % TIMESUMS_DAYS];
    if (held->day > day) return NULL;
    if (held->day == day) return held;
    memset(held, 0, sizeof *held);
    held->day = day;
    forget_names(sums);
    return held;
}

static timesums_hour *hour_for(timesums *sums, int64_t hour) {
    timesums_hour *held = &sums->hours[(uint64_t)hour % TIMESUMS_HOURS];
    if (held->hour > hour) return NULL;
    if (held->hour != hour) *held = (timesums_hour){.hour = hour};
    return held;
}

static bool own_fault(const timerow *row) {
    static const uint16_t OWN_FAULT = 500;
    return row->failed != 0 || row->status >= OWN_FAULT;
}

static bool looks(const timerow *row) {
    return row->kind == TIMEROW_PAGE || row->kind == TIMEROW_MEASUREMENT;
}

static bool page_gave_up(const timerow *row) {
    const uint64_t waited_us = (uint64_t)row->whole_us + row->longest_us;
    return looks(row) && waited_us >= (uint64_t)TIMESUMS_GIVEN_UP_US + row->reader_us;
}

static bool not_whole(const timerow *row) {
    return row->ended == TIMEROW_CUT || row->ended == TIMEROW_UNANSWERED;
}

static bool failed(const timerow *row) {
    return own_fault(row) || page_gave_up(row) || (!looks(row) && not_whole(row));
}

static bool left(const timerow *row) {
    return looks(row) && not_whole(row) && !failed(row);
}

static void add_total(timesums_day *day, uint32_t place, const timerow *row) {
    timesums_total *total = &day->totals[place];
    total->count++;
    total->failed += failed(row) ? 1u : 0u;
    total->left += left(row) ? 1u : 0u;
    if (row->whole_us > total->worst_us) total->worst_us = row->whole_us;
    total->whole_us += row->whole_us;
    total->wait_us += row->wait_us;
    total->own_us += row->own_us;
    total->sync_us += row->sync_us;
    total->outside_us += row->outside_us;
    total->still_us += row->still_us;
    total->send_us += row->send_us;
    total->reader_us += row->reader_us;
    day->classes[place][timesums_class(row->whole_us)]++;
}

static void add_turn(timesums_hour *hour, const timerow *row) {
    hour->outside_us += row->outside_us;
    if (row->outside_us > TIMESUMS_LONG_WAIT_US) hour->long_waits++;
    if (row->outside_us > hour->worst_wait_us) hour->worst_wait_us = row->outside_us;
    if (row->calls == 0 && row->whole_us > TIMESUMS_LONG_TURN_US) hour->long_turns++;
}

static void add_request(timesums *sums, timesums_hour *hour, const timerow *row) {
    bool slow = (uint64_t)row->wait_us + row->own_us + row->sync_us + row->send_us > TIMESUMS_SLOW_US;
    sums->requests++;
    sums->slow = sums->slow << 1 | (slow ? 1u : 0u);
    if (slow && row->began_us > sums->slow_seen_us) sums->slow_seen_us = row->began_us;
    if (hour == NULL) return;
    hour->requests++;
    hour->failed += failed(row) ? 1u : 0u;
    hour->left += left(row) ? 1u : 0u;
    hour->slow += slow ? 1u : 0u;
}

static void seen(timesums *sums, int64_t until_us) {
    if (until_us > sums->life.seen_us) sums->life.seen_us = until_us;
}

void timesums_add(timesums *sums, const timerow *row) {
    timesums_day *day;
    timesums_hour *hour;
    uint32_t place;
    if (row->began_us <= 0 || row->kind == TIMEROW_AHEAD) return;
    day = day_for(sums, row->began_us / DAY_US);
    if (day == NULL) return;
    timesums_answered(sums, day->day, row);
    hour = hour_for(sums, row->began_us / HOUR_US);
    place = place_of(sums, row);
    if (place < TIMESUMS_NAMES) add_total(day, place, row);
    if (place == TIMESUMS_NAMES) sums->unnamed++;
    if (timesums_is_asked(row->kind)) add_request(sums, hour, row);
    if (hour != NULL && row->kind == TIMEROW_TURN) add_turn(hour, row);
    seen(sums, row->began_us + row->whole_us);
}

void timesums_tap(timesums *sums, const timetap *tap) {
    timesums_day *day = tap->told_us <= 0 ? NULL : day_for(sums, tap->told_us / DAY_US);
    if (day != NULL) timesums_tapped(sums, day, tap);
}

static void begin_again(timesums_life *life, const timelife *row) {
    int64_t ended = life->stopped_us > 0 ? life->stopped_us : life->seen_us;
    life->killed = life->stopped_us == 0;
    life->known = !life->killed && row->began_us >= ended;
    life->offline_us = ended > 0 && row->began_us >= ended ? row->began_us - ended : 0;
    life->stopped_us = 0;
}

static void take_size(timesums_day *day, const timelife *row) {
    if (row->log_bytes == 0 || row->log_bytes < day->log_bytes) return;
    day->log_bytes = row->log_bytes;
    day->log_us = row->began_us;
}

void timesums_live(timesums *sums, const timelife *row) {
    timesums_life *life = &sums->life;
    timesums_day *day;
    if (row->began_us <= 0) return;
    day = day_for(sums, row->began_us / DAY_US);
    if (day != NULL) take_size(day, row);
    if (row->kind == TIMELIFE_START) begin_again(life, row);
    if (row->kind == TIMELIFE_STOP) life->stopped_us = row->began_us;
    if (row->kind == TIMELIFE_VERSION) {
        memcpy(life->row.host, row->host, sizeof life->row.host);
        memcpy(life->row.application, row->application, sizeof life->row.application);
    } else if (row->kind != TIMELIFE_STOP && row->kind != TIMELIFE_SIZE) {
        life->row = *row;
    }
    seen(sums, row->began_us);
}
