#ifndef SYSTEMS_FRONT_SHARED_WATCHBOOK_WATCHBOOK_H
#define SYSTEMS_FRONT_SHARED_WATCHBOOK_WATCHBOOK_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/rt/evdecl/evdecl.h"
#include "systems/front/notify/catalog/notify_watch.h"

enum { WATCHBOOK_OPEN = 32, WATCHBOOK_PAST = 32, WATCHBOOK_ROW_BYTES = 96 };

typedef struct watchbook_row {
    int64_t began_us;
    int64_t over_us;
    int64_t value;
    int64_t limit;
    int64_t over_value;
    char subject[NOTIFY_WATCH_SUBJECT_MAX];
    uint8_t program[NOTIFY_WATCH_PROGRAM_BYTES];
    uint8_t subject_bytes;
    uint8_t rule;
} watchbook_row;

typedef struct watchbook_state {
    watchbook_row open[WATCHBOOK_OPEN];
    watchbook_row past[WATCHBOOK_PAST];
    uint32_t open_count;
    uint32_t past_count;
    uint32_t unapplied;
    uint32_t reserved;
} watchbook_state;

_Static_assert(sizeof(watchbook_row) == WATCHBOOK_ROW_BYTES, "an alarm is 96 bytes");
_Static_assert(sizeof(watchbook_state) == 6160, "the book of the alarms is 6,160 bytes");

extern const ev_module watchbook_module;

__attribute__((warn_unused_result)) const watchbook_row *watchbook_find(const watchbook_state *book, uint8_t rule, core_str_t subject);
__attribute__((warn_unused_result)) const watchbook_row *watchbook_open_at(const watchbook_state *book, uint32_t place);
__attribute__((warn_unused_result)) const watchbook_row *watchbook_past_at(const watchbook_state *book, uint32_t back);
__attribute__((warn_unused_result)) bool watchbook_full(const watchbook_state *book);
__attribute__((warn_unused_result)) core_str_t watchbook_subject(const watchbook_row *row);
__attribute__((warn_unused_result)) int64_t watchbook_growth_over(int64_t begins);
__attribute__((warn_unused_result)) bool watchbook_growth_usual(const watchbook_row *row);

#endif
