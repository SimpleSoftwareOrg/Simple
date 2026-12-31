#ifndef APPS_DEMO_HOST_TESTS_STEPS_H
#define APPS_DEMO_HOST_TESTS_STEPS_H

#include <stdbool.h>
#include <stdint.h>

typedef enum { STEPS_KILL = 0, STEPS_FAIL, STEPS_FULL, STEPS_STOP } steps_harm;

typedef struct steps_order {
    steps_harm harm;
    uint32_t harm_at;
    uint32_t runs_on_ms;
    uint32_t after_exchange;
    uint32_t files_before;
    bool from_its_opening;
    bool every_call;
    bool until_ready;
    volatile uint32_t *counted;
} steps_order;

typedef struct steps_seen {
    uint32_t calls;
    bool harmed;
    bool ended;
    bool by_itself;
    int32_t code;
} steps_seen;

__attribute__((warn_unused_result)) steps_seen steps_follow(int32_t process, steps_order order);

#endif
