#include "tools/measure/times/timesprint.h"

#include <string.h>

#include "lib/base/core/buf.h"

static const char HEAD[] = "began_us,kind,name,status,ended,failed,whole_us,wait_us,own_us,sync_us,outside_us,still_us,send_us,reader_us,"
                           "longest_us,bytes_in,bytes_out,syncs,calls,lost\n";
static const char TAPS[] = "told_us,kind,ended,number,number_2,reacted_ms,sent_ms,answered_ms,sent_2_ms,answered_2_ms,drawn_ms,missed,lost\n";

static void put_text(core_buf_t *line, core_str_t text) {
    core_buf_put_str(line, text);
    core_buf_put_str(line, core_str_from_cstr(","));
}

static void put_number(core_buf_t *line, uint32_t number) {
    core_buf_put_str(line, core_str_from_cstr(","));
    core_buf_put_u64(line, number);
}

static void put_time(core_buf_t *line, int64_t micros) {
    core_buf_put_u64(line, micros > 0 ? (uint64_t)micros : 0);
}

static void put_row(core_buf_t *line, const timerow *row) {
    const uint32_t numbers[] = {row->failed,     row->whole_us, row->wait_us,    row->own_us,   row->sync_us,   row->outside_us, row->still_us,
                                row->send_us, row->reader_us, row->longest_us, row->bytes_in, row->bytes_out, row->syncs,      row->calls,    row->lost};
    put_time(line, row->began_us);
    core_buf_put_str(line, core_str_from_cstr(","));
    put_text(line, core_str_from_cstr(timerow_kind_name(row->kind)));
    put_text(line, (core_str_t){row->name, row->name_bytes});
    core_buf_put_u64(line, row->status);
    core_buf_put_str(line, core_str_from_cstr(","));
    core_buf_put_str(line, core_str_from_cstr(timerow_end_name(row->ended)));
    for (size_t index = 0; index < sizeof numbers / sizeof numbers[0]; index++) put_number(line, numbers[index]);
    core_buf_put_str(line, core_str_from_cstr("\n"));
}

static void put_tap(core_buf_t *line, const timetap *tap) {
    const uint32_t numbers[] = {tap->reacted_ms,     tap->sent_ms[0], tap->answered_ms[0], tap->sent_ms[1],
                                tap->answered_ms[1], tap->drawn_ms,   tap->missed,         tap->lost};
    put_time(line, tap->told_us);
    core_buf_put_str(line, core_str_from_cstr(","));
    put_text(line, core_str_from_cstr(timetap_kind_name(tap->kind)));
    core_buf_put_str(line, core_str_from_cstr(timetap_end_name(tap->ended)));
    for (size_t index = 0; index < TIMETAP_REQUESTS; index++) {
        core_buf_put_str(line, core_str_from_cstr(","));
        put_time(line, tap->numbers[index]);
    }
    for (size_t index = 0; index < sizeof numbers / sizeof numbers[0]; index++) put_number(line, numbers[index]);
    core_buf_put_str(line, core_str_from_cstr("\n"));
}

static bool print_row(timesprint *print, const timerow *row, const timetap *tap) {
    core_buf_t line;
    if (!core_buf_init(&line, print->text, sizeof print->text)) return false;
    if (tap != NULL) {
        put_tap(&line, tap);
    } else {
        put_row(&line, row);
    }
    if (core_buf_overflow(&line) || !print->write(print->context, print->text, core_buf_len(&line))) return false;
    print->rows++;
    return true;
}

static void skip_to_mark(timesprint *print) {
    const uint32_t mark = TIMEROW_MARK;
    uint32_t place = 1;
    while (place < TIMEROW_BYTES) {
        uint32_t left = TIMEROW_BYTES - place;
        if (memcmp(print->window + place, &mark, left < sizeof mark ? left : sizeof mark) == 0) break;
        place++;
    }
    print->held = TIMEROW_BYTES - place;
    print->skipped += place;
    memmove(print->window, print->window + place, print->held);
}

static bool other_kind(const unsigned char *bytes, timerow *row) {
    uint16_t layout = 0;
    memcpy(&layout, bytes + offsetof(timerow, layout), sizeof layout);
    return timerow_whole(bytes, layout, row);
}

static bool window_full(timesprint *print) {
    timerow row;
    timetap tap = {.kind = 0};
    bool request = timerow_read(print->window, &row);
    bool told = !request && timetap_read(print->window, &tap);
    if (!request && !told && !other_kind(print->window, &row)) {
        skip_to_mark(print);
        return true;
    }
    print->held = 0;
    if (print->taps ? told : request) return print_row(print, &row, request ? NULL : &tap);
    print->others++;
    return true;
}

bool timesprint_head(timesprint *print) {
    size_t length = print->taps ? sizeof TAPS - 1u : sizeof HEAD - 1u;
    print->failed = !print->write(print->context, print->taps ? TAPS : HEAD, length);
    return !print->failed;
}

bool timesprint_take(timesprint *print, const unsigned char *bytes, size_t len) {
    size_t taken = 0;
    while (taken < len && !print->failed) {
        size_t room = TIMEROW_BYTES - print->held;
        size_t part = len - taken < room ? len - taken : room;
        memcpy(print->window + print->held, bytes + taken, part);
        print->held += (uint32_t)part;
        taken += part;
        if (print->held == TIMEROW_BYTES) print->failed = !window_full(print);
    }
    return !print->failed;
}

void timesprint_end(timesprint *print) {
    print->skipped += print->held;
    print->held = 0;
}
