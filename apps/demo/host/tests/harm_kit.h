#ifndef APPS_DEMO_HOST_TESTS_HARM_KIT_H
#define APPS_DEMO_HOST_TESTS_HARM_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "apps/demo/host/tests/order_kit.h"
#include "apps/demo/host/tests/steps.h"

enum { HARM_SHOWN = 320, HARM_POINTS_MOST = 1000, HARM_AFTER_EXCHANGE = 24, HARM_FILES_BEFORE = 2 };

typedef struct harm_share {
    steps_order order;
    bool gives_way;
    bool settled;
    uint32_t first;
    uint32_t shares;
    uint32_t least;
} harm_share;

__attribute__((warn_unused_result)) bool harm_lay(order_kit_file two);
__attribute__((warn_unused_result)) bool harm_lay_more(void);
__attribute__((warn_unused_result)) bool harm_lay_late(void);
__attribute__((warn_unused_result)) bool harm_lay_settled(void);
__attribute__((warn_unused_result)) bool harm_client_begins(void);
__attribute__((warn_unused_result)) bool harm_client_answers(uint32_t times_answered);
__attribute__((warn_unused_result)) bool harm_client_ends(void);
__attribute__((warn_unused_result)) bool harm_holds(bool carried_out);
__attribute__((warn_unused_result)) const char *harm_problem(void);
__attribute__((warn_unused_result)) const char *harm_at(steps_order order, steps_seen *steps);
__attribute__((warn_unused_result)) uint32_t harm_drawn(uint32_t seed, uint32_t most);
__attribute__((warn_unused_result)) const char *harm_over(harm_share share);

#endif
