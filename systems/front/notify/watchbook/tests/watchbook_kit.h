#ifndef SYSTEMS_FRONT_NOTIFY_WATCHBOOK_TESTS_WATCHBOOK_KIT_H
#define SYSTEMS_FRONT_NOTIFY_WATCHBOOK_TESTS_WATCHBOOK_KIT_H

#include "systems/front/notify/watchbook/watchbook.h"

void watchbook_kit_fold(watchbook_state *book, uint16_t kind, int64_t time_us, const notify_watch *event, core_str_t tail);
void watchbook_kit_tell(watchbook_state *book, uint16_t kind, int64_t time_us, uint8_t rule, const char *subject);

#endif
