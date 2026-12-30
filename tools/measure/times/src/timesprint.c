#include "tools/measure/times/timesprint.h"

#include <string.h>

#include "lib/base/core/buf.h"

static const char HEAD[] = "began_us,kind,name,status,ended,failed,whole_us,wait_us,own_us,sync_us,outside_us,still_us,send_us,reader_us,"
                           "longest_us,bytes_in,bytes_out,syncs,calls,lost\n";

static void put_text(core_buf_t *line, core_str_t text) {
    core_buf_put_str(line, text);
    core_buf_put_str(line, core_str_from_cstr(","));
}

static void put_number(core_buf_t *line, uint32_t number) {
    core_buf_put_str(line, core_str_from_cstr(","));
    core_buf_put_u64(line, number);
}

static void put_row(core_buf_t *line, const timerow *row) {
    const uint32_t numbers[] = {row->failed,     row->whole_us, row->wait_us,    row->own_us,   row->sync_us,   row->outside_us, row->still_us,
                                row->send_us, row->reader_us, row->longest_us, row->bytes_in, row->bytes_out, row->syncs,      row->calls,    row->lost};
    core_buf_put_u64(line, row->began_us > 0 ? (uint64_t)row->began_us : 0);
    core_buf_put_str(line, core_str_from_cstr(","));
    put_text(line, core_str_from_cstr(timerow_kind_name(row->kind)));
    put_text(line, (core_str_t){row->name, row->name_bytes});
    core_buf_put_u64(line, row->status);
    core_buf_put_str(line, core_str_from_cstr(","));
    core_buf_put_str(line, core_str_from_cstr(timerow_end_name(row->ended)));
    for (size_t index = 0; index < sizeof numbers / sizeof numbers[0]; index++) put_number(line, numbers[index]);
    core_buf_put_str(line, core_str_from_cstr("\n"));
}

static bool print_row(timesprint *print, const timerow *row) {
    core_buf_t line;
    if (!core_buf_init(&line, print->text, sizeof print->text)) return false;
    put_row(&line, row);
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

static bool window_full(timesprint *print) {
    timerow row;
    if (!timerow_read(print->window, &row)) {
        skip_to_mark(print);
        return true;
    }
    print->held = 0;
    return print_row(print, &row);
}

bool timesprint_head(timesprint *print) {
    print->failed = !print->write(print->context, HEAD, sizeof HEAD - 1u);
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
