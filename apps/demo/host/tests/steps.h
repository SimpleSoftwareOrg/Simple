#ifndef APPS_DEMO_HOST_TESTS_STEPS_H
#define APPS_DEMO_HOST_TESTS_STEPS_H

#include <stdbool.h>
#include <stdint.h>

typedef struct steps_order {
    uint32_t kill_at;
    uint32_t after_exchange;
    uint32_t files_before;
    bool from_its_opening;
    bool every_call;
} steps_order;

typedef struct steps_seen {
    uint32_t calls;
    bool killed;
    bool ended;
} steps_seen;

__attribute__((warn_unused_result)) steps_seen steps_follow(int32_t process, steps_order order);

#endif
