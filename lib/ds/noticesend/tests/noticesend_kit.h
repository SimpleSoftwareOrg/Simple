#ifndef LIB_DS_NOTICESEND_TESTS_NOTICESEND_KIT_H
#define LIB_DS_NOTICESEND_TESTS_NOTICESEND_KIT_H

#include <stdint.h>

#include "lib/ds/noticesend/noticesend.h"

enum { NOTICESEND_KIT_NOW = 1800000000, NOTICESEND_KIT_DAY = 28800000 };

typedef struct noticesend_kit_phone {
    noticesend_habits habits;
    noticesend_open open;
    noticesend_before before;
    noticesend_clock clock;
} noticesend_kit_phone;

typedef struct noticesend_kit_news {
    uint32_t loud;
    uint32_t quick;
    uint32_t calm;
} noticesend_kit_news;

__attribute__((warn_unused_result)) noticesend_kit_phone noticesend_kit_at(noticesend_habits habits, uint32_t minute);
void noticesend_kit_comes(noticesend_kit_phone *phone, noticesend_kit_news news);
__attribute__((warn_unused_result)) noticesend_answer noticesend_kit_ask(const noticesend_kit_phone *phone);
__attribute__((warn_unused_result)) noticesend_answer noticesend_kit_step(noticesend_kit_phone *phone);
void noticesend_kit_pass(noticesend_kit_phone *phone);
__attribute__((warn_unused_result)) uint64_t noticesend_kit_pause(const noticesend_kit_phone *phone, const noticesend_answer *answer);

#endif
