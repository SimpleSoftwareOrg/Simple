#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/io/reqtime/src/reqtime_internal.h"

static const int64_t DAY_US = INT64_C(86400000000);

static uint32_t place_of(reqtime_follow *follow, int64_t day) {
    uint32_t place = (uint64_t)day % TIMESUMS_DAYS;
    if (follow->days[place] != day) {
        follow->days[place] = day;
        follow->taken[place] = 0;
        follow->taps[place] = 0;
    }
    return place;
}

bool reqtime_tap_has_room(const reqtime *times, int64_t told_us) {
    int64_t day = told_us / DAY_US;
    uint32_t place = (uint64_t)day % TIMESUMS_DAYS;
    uint64_t rows = times->follow.days[place] == day ? times->follow.taps[place] : 0;
    return (rows + REQTIME_ROWS) * sizeof(timerow) <= times->store.limits.day_bytes / REQTIME_TAPS_SHARE;
}

static size_t to_next_mark(const unsigned char *bytes, size_t len) {
    const uint32_t mark = TIMEROW_MARK;
    size_t place = 1;
    while (place + sizeof mark <= len && memcmp(bytes + place, &mark, sizeof mark) != 0) place++;
    return place;
}

static bool other_kind(reqtime_follow *follow, const unsigned char *bytes) {
    uint16_t layout = 0;
    memcpy(&layout, bytes + offsetof(timerow, layout), sizeof layout);
    if (!timerow_whole(bytes, layout, &follow->row)) return false;
    follow->found_taps += layout == TIMEROW_LAYOUT_TAP ? 1u : 0u;
    return true;
}

static size_t take_row(reqtime_follow *follow, const unsigned char *bytes, size_t len) {
    if (timerow_read(bytes, &follow->row)) {
        timesums_add(&follow->sums, &follow->row);
    } else if (timelife_read(bytes, &follow->life)) {
        timesums_live(&follow->sums, &follow->life);
    } else if (timetap_read(bytes, &follow->tap)) {
        timesums_tap(&follow->sums, &follow->tap);
        follow->found_taps++;
    } else if (!other_kind(follow, bytes)) {
        return to_next_mark(bytes, len);
    }
    return TIMEROW_BYTES;
}

static size_t take_rows(reqtime_follow *follow, size_t len) {
    size_t place = 0;
    while (len - place >= TIMEROW_BYTES) place += take_row(follow, follow->bytes + place, len - place);
    return place;
}

static bool day_is_missing(const reqtime *times, core_str_t name) {
    size_t bytes = 0;
    return posix_fs_ops.read_all(times->store.files, name, (ports_room_t){NULL, 0}, &bytes) == PORTS_KFS_E_NOT_FOUND;
}

static bool read_piece(reqtime *times, int64_t day) {
    reqtime_follow *follow = &times->follow;
    uint32_t place = place_of(follow, day);
    char room[PORTS_KFS_NAME_MAX];
    core_buf_t name;
    size_t len = 0;
    CORE_BUF_START(&name, room);
    if (!reqtime_day_name(day, &name)) return false;
    if (posix_fs_ops.read_at(times->store.files, core_buf_str(&name),
            (ports_kfs_window_t){follow->taken[place], follow->bytes, sizeof follow->bytes}, &len) != PORTS_KFS_OK) {
        if (!day_is_missing(times, core_buf_str(&name))) follow->failing |= timesums_day_bit(day);
        return false;
    }
    follow->found_taps = 0;
    follow->taken[place] += take_rows(follow, len);
    follow->taps[place] += follow->found_taps;
    return len == sizeof follow->bytes;
}

static bool begin(reqtime *times) {
    reqtime_follow *follow = &times->follow;
    int64_t today = posix_clock_utc_us(times->book.clock) / DAY_US;
    if (today < TIMESUMS_DAYS) return false;
    follow->last = today;
    follow->day = today - (follow->known ? 1 : TIMESUMS_DAYS - 1);
    follow->failing = 0;
    return true;
}

static void end_pass(reqtime_follow *follow) {
    follow->day = 0;
    follow->unread = follow->failing;
    follow->known = follow->failing == 0;
    follow->behind = follow->behind || !follow->known;
}

void reqtime_catch_up(reqtime *times) {
    reqtime_follow *follow = &times->follow;
    if (follow->day == 0 && !follow->behind) return;
    if (follow->day == 0) {
        follow->behind = false;
        if (!begin(times)) return;
    }
    if (read_piece(times, follow->day)) return;
    if (follow->day == follow->last) end_pass(follow);
    else follow->day++;
}

bool reqtime_sums_known(const reqtime *times) { return times->follow.known; }

uint8_t reqtime_days_unread(const reqtime *times) { return times->follow.unread; }

bool reqtime_unread_name(const reqtime *times, core_buf_t *name) {
    const reqtime_follow *follow = &times->follow;
    for (int64_t day = follow->last - TIMESUMS_DAYS + 1; day <= follow->last; day++) {
        if ((follow->unread & timesums_day_bit(day)) != 0) return reqtime_day_name(day, name);
    }
    return false;
}
