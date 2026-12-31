#ifndef APPS_DEMO_HOST_TESTS_STEPS_H
#define APPS_DEMO_HOST_TESTS_STEPS_H

#include <stdbool.h>
#include <stdint.h>

enum { STEPS_TOLD_STEP = 115, STEPS_TOLD_REST = 114, STEPS_NO_CODE = 1000 };

typedef enum { STEPS_KILL = 0, STEPS_FAIL, STEPS_FULL, STEPS_STOP } steps_harm;

typedef struct steps_order {
    steps_harm harm;
    uint32_t harm_at;
    uint32_t runs_on;
    uint32_t rests_on;
    uint32_t after_exchange;
    uint32_t files_before;
    bool from_its_opening;
    bool every_call;
    bool until_ready;
    volatile uint32_t *counted;
    int32_t told;
} steps_order;

typedef struct steps_owed {
    volatile bool counting;
    volatile uint32_t asked;
    uint32_t answered;
    uint32_t rested;
    int32_t code;
} steps_owed;

typedef struct steps_seen {
    uint32_t calls;
    bool harmed;
    bool ended;
    bool by_itself;
    int32_t code;
} steps_seen;

__attribute__((warn_unused_result)) steps_seen steps_follow(int32_t process, steps_order order);
__attribute__((warn_unused_result)) bool steps_begin(int32_t process);
__attribute__((warn_unused_result)) bool steps_until_said(const char *text);
__attribute__((warn_unused_result)) bool steps_until_rested(uint32_t times);
__attribute__((warn_unused_result)) bool steps_until_over(int32_t client, steps_owed *owed);
__attribute__((warn_unused_result)) bool steps_let_go(void);

#endif
