#include <stdlib.h>
#include <string.h>

#include "systems/front/shared/watchbook/tests/watchbook_kit.h"
#include "apps/club/clubd/watchrules/watchrules.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

enum { STEP_BYTES = 12, TABLES = 3, MOST_CHANGES = NOTIFY_WATCH_RULE_LAST + TABLES };

static void figures_of(const uint8_t *step, watchrules_table *tables, watchrules_figures *figures) {
    static const char *const names[TABLES] = {"a.book rows", "b.book rows", "c.book rows"};
    for (uint32_t index = 0; index < TABLES; index++) {
        tables[index] = (watchrules_table){.name = core_str_from_cstr(names[index]), .percent = step[index]};
    }
    *figures = (watchrules_figures){.sums_known = (step[11] & 1u) != 0u, .full_days = step[3] % 4u, .slow_of_last = step[4] % 51u,
                                    .slow_ago_s = (int64_t)step[5] * 1000 - 1, .long_turns_hour = step[6] % 5u,
                                    .long_turns_six_hours = step[6] % 9u, .outside_ms_hour = (int64_t)step[7] * 500,
                                    .outside_ms_most_of_four = (int64_t)step[8] * 500, .requests_hour = step[9], .failed_hour = step[9] % 8u,
                                    .failed_four_hours = step[9] % 11u, .grown_today = (int64_t)step[10] * 1000000 - 1,
                                    .grown_yesterday = (int64_t)step[8] * 1000000 - 1, .offline_ms = (int64_t)step[7] * 200 - 1,
                                    .tables = tables, .table_count = step[11] % (TABLES + 1u)};
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static const uint8_t program[NOTIFY_WATCH_PROGRAM_BYTES] = {1};
    static watchbook_state book;
    watchrules_table tables[TABLES];
    watchrules_figures figures;
    memset(&book, 0, sizeof book);
    for (size_t place = 0; place + STEP_BYTES <= size; place += STEP_BYTES) {
        watchrules_change change;
        uint32_t changes = 0;
        figures_of(data + place, tables, &figures);
        while (watchrules_next(&book, &figures, &change)) {
            notify_watch event;
            const uint16_t kind = watchrules_event(&change, program, &event);
            if (!notify_watch_valid(&event, change.subject.len & UINT32_MAX) || ++changes > MOST_CHANGES) abort();
            watchbook_kit_fold(&book, &(ev_head){.kind = kind, .time_us = 1}, &event, change.subject);
        }
        if (book.unapplied != 0u) abort();
    }
    return 0;
}
