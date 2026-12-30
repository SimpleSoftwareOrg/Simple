#ifndef SYSTEMS_FRONT_SHARED_WATCHBOOK_TESTS_WATCHBOOK_KIT_H
#define SYSTEMS_FRONT_SHARED_WATCHBOOK_TESTS_WATCHBOOK_KIT_H

#include "systems/front/shared/watchbook/watchbook.h"

typedef struct watchbook_told {
    uint16_t kind;
    uint8_t rule;
    int64_t time_us;
    const char *subject;
} watchbook_told;

void watchbook_kit_fold(watchbook_state *book, const ev_head *head, const notify_watch *event, core_str_t tail);
void watchbook_kit_tell(watchbook_state *book, const watchbook_told *told);

#endif
