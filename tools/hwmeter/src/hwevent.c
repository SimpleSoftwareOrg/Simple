#include "tools/hwmeter/hwevent.h"

#include <string.h>

enum { HWEVENT_MS_US = 1000 };

bool hwevent_write(const hwline *line, uint32_t source, hwevent *event, measureframe_record *record) {
    memset(event, 0, sizeof *event);
    *record = (measureframe_record){0};
    if (line->at_ms < 0 || line->at_ms > INT64_MAX / HWEVENT_MS_US) {
        return false;
    }
    event->fixed = (measure_machine){.source = source, .span_ms = line->span_ms, .seen = line->seen, .fold = (uint8_t)line->fold};
    for (uint32_t column = 0; column < HWLINE_VALUES; column++) {
        if (line->value[column] >= 0) {
            event->fixed.known |= UINT64_C(1) << column;
            event->figures[event->fixed.count].figure = line->value[column];
            event->fixed.count++;
        }
    }
    *record = (measureframe_record){.entry = &measure_machine_entry, .bytes = (const unsigned char *)event, .time_us = line->at_ms * HWEVENT_MS_US};
    record->len = sizeof event->fixed + event->fixed.count * (uint32_t)sizeof event->figures[0];
    return true;
}

static bool hwevent_fits(const measureframe_record *record, const measure_machine *fixed) {
    uint32_t bits = 0;
    for (uint32_t column = 0; column < 64u; column++) {
        bits += (fixed->known >> column & 1u) != 0u ? 1u : 0u;
    }
    return fixed->known >> HWLINE_VALUES == 0u && bits == fixed->count && fixed->fold >= HWLINE_FOLD_ONE && fixed->fold <= HWLINE_FOLD_MAX
        && record->len == sizeof *fixed + bits * sizeof(measure_figure);
}

static void hwevent_figures(const unsigned char *bytes, uint64_t known, hwline *line) {
    for (uint32_t column = 0; column < HWLINE_VALUES; column++) {
        line->value[column] = HWLINE_UNKNOWN;
        if ((known >> column & 1u) != 0u) {
            memcpy(&line->value[column], bytes, sizeof line->value[column]);
            bytes += sizeof line->value[column];
        }
    }
}

bool hwevent_read(const measureframe_record *record, hwline *line) {
    measure_machine fixed;
    if (record->entry != &measure_machine_entry || record->len < sizeof fixed) {
        return false;
    }
    memcpy(&fixed, record->bytes, sizeof fixed);
    if (!hwevent_fits(record, &fixed)) {
        return false;
    }
    line->at_ms = record->time_us / HWEVENT_MS_US;
    line->span_ms = fixed.span_ms;
    line->seen = fixed.seen;
    line->fold = (hwline_fold)fixed.fold;
    hwevent_figures(record->bytes + sizeof fixed, fixed.known, line);
    return true;
}
