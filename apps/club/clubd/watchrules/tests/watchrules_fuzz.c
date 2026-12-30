#include <stdlib.h>
#include <string.h>

#include "systems/front/shared/watchbook/tests/watchbook_kit.h"
#include "apps/club/clubd/watchrules/watchrules.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { STEP_BYTES = 14, TABLES = 3, MOST_CHANGES = NOTIFY_WATCH_RULE_LAST + TABLES, NOT_KNOWN = 255 };

static const int64_t QUARTER_US = 900000000;

static watchrules_figure figure_of(uint32_t byte, int64_t factor) {
    return byte == NOT_KNOWN ? (watchrules_figure){0} : watchrules_known(byte * factor);
}

__attribute__((noinline)) static void figures_of(const uint8_t *step, watchrules_figures *figures) {
    static watchrules_table tables[TABLES];
    static const char *const names[TABLES] = {"a.book rows", "b.book rows", "c.book rows"};
    for (uint32_t index = 0; index < TABLES; index++) {
        tables[index] = (watchrules_table){.name = core_str_from_cstr(names[index]), .percent = figure_of(step[index], 1)};
    }
    *figures = (watchrules_figures){.sums_known = (step[11] & 1u) != 0u, .full_days = figure_of(step[3], 1), .slow_of_last = figure_of(step[4], 1),
                                    .slow_ago_s = figure_of(step[5], 200), .slow_six_hours = figure_of(step[12], 1),
                                    .requests_six_hours = figure_of(step[4], 3), .long_turns_hour = figure_of(step[6] % 5u, 1),
                                    .long_turns_six_hours = figure_of(step[6], 1), .outside_ms_hour = figure_of(step[7], 1000),
                                    .outside_ms_most_of_four = figure_of(step[8], 1000), .requests_hour = figure_of(step[9], 1),
                                    .failed_hour = figure_of(step[9] % 8u, 1), .failed_four_hours = figure_of(step[9] % 11u, 1),
                                    .grown_today = figure_of(step[10], 1000000), .grown_yesterday = figure_of(step[8], 1000000),
                                    .grown_usual = figure_of(step[3], 1000000),
                                    .offline_ms = figure_of(step[7], 200), .tables = tables, .table_count = step[11] % (TABLES + 1u)};
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static const uint8_t program[NOTIFY_WATCH_PROGRAM_BYTES] = {1};
    static watchbook_state book;
    static watchrules_figures figures;
    int64_t now_us = QUARTER_US;
    memset(&book, 0, sizeof book);
    for (size_t place = 0; place + STEP_BYTES <= size; place += STEP_BYTES) {
        watchrules_change change;
        uint32_t changes = 0;
        figures_of(data + place, &figures);
        now_us += data[place + 13] * QUARTER_US;
        figures.now_us = now_us;
        while (watchrules_next(&book, &figures, &change)) {
            notify_watch event;
            const uint16_t kind = watchrules_event(&change, program, &event);
            if (!notify_watch_valid(&event, change.subject.len & UINT32_MAX) || ++changes > MOST_CHANGES) abort();
            watchbook_kit_fold(&book, &(ev_head){.kind = kind, .time_us = now_us}, &event, change.subject);
        }
        if (book.unapplied != 0u) abort();
    }
    return 0;
}
