#ifndef SYSTEMS_RESILIENCE_WATCH_OUTSIDE_TESTS_OUTSIDE_KIT_H
#define SYSTEMS_RESILIENCE_WATCH_OUTSIDE_TESTS_OUTSIDE_KIT_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/rt/evtest/evtest.h"
#include "systems/resilience/watch/outside/outside.h"

enum {
    OUTSIDE_KIT_AREA_BYTES = 131072,
    OUTSIDE_KIT_JOURNAL_BYTES = 262144,
    OUTSIDE_KIT_STEP_BYTES = 16384
};

typedef struct outside_kit_run {
    evtest_kit kit;
    outside_state state;
    outside_state initial;
    outside_scratch scratch;
    ev_instance instance;
    ev_subsystem subsystem;
    evtest_need_config need;
    int64_t now_us;
    int64_t asked_s;
    _Alignas(8) unsigned char area[OUTSIDE_KIT_AREA_BYTES];
    _Alignas(8) unsigned char journal[OUTSIDE_KIT_JOURNAL_BYTES];
} outside_kit_run;

outside_rule outside_kit_rule(const char *name, uint32_t copy_s, uint32_t restore_s, uint32_t oldest_s);
bool outside_kit_open(outside_kit_run *run, const outside_rule *rules, uint32_t count);
evtest_rc outside_kit_start(outside_kit_run *run, uint64_t starts, int64_t sec);
evtest_rc outside_kit_tick(outside_kit_run *run, uint32_t sec);
int64_t outside_kit_tick_when_asked(outside_kit_run *run);
evtest_rc outside_kit_send(outside_kit_run *run, int64_t sec, const resilience_outside_seen *seen);
resilience_outside_seen outside_kit_seen(const char *name, uint8_t outcome, int64_t taken_s, uint64_t bytes);
const outside_book *outside_kit_book(const outside_kit_run *run);
const outside_row *outside_kit_row(const outside_kit_run *run, const char *name);
bool outside_kit_has_warn(const outside_kit_run *run, const char *name, uint8_t what, int64_t since_s);
bool outside_kit_has_over(const outside_kit_run *run, const char *name, uint8_t what, uint8_t how);
uint32_t outside_kit_count_kind(const outside_kit_run *run, uint16_t kind);

#endif
