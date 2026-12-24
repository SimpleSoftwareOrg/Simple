#ifndef LIB_MOD_NODEWORK_NODEPLACE_TESTS_NODEPLACE_BENCH_H
#define LIB_MOD_NODEWORK_NODEPLACE_TESTS_NODEPLACE_BENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/nodework/nodeplace/nodeplace.h"
#include "lib/rt/evtest/evtest.h"

enum {
    FARM_REPORT = EV_SCOPE_KINDS,
    FARM_WANT,
    FARM_REFUSED,
    FARM_BEAT,
    FARM_JOB_WANTED,
    FARM_NODE_CHANGED,
    FARM_LOOK,
    FARM_PLACED,
    FARM_ENDED,
    FARM_NOT_STARTED,
    FARM_JOB_DROPPED
};

enum { FARM_INPUTS = 4, FARM_CLUSTER = 7, FARM_FIGURES = 5, FARM_WALL_MS = 60000, FARM_START_US = 1000000, FARM_KIB = 1024 };

typedef struct farm_placed {
    uint64_t seq;
    nodework_placed event;
} farm_placed;

typedef struct farm_end {
    uint16_t node;
    uint8_t phase;
    uint8_t cause;
} farm_end;

bool farm_open(void);
void farm_use_rule(uint32_t rule);
bool farm_open_with(const ev_module *placement, const nodeplace_setup *setup);
const ev_subsystem *farm_subsystem(void);
const ev_kind_ref *farm_inputs(void);
evtest_kit *farm_kit(void);
const nodebook_state *farm_book(void);
const nodeplace_arrivals *farm_arrivals(void);
void farm_set_time(int64_t time_us);

nodework_demand farm_demand(uint32_t amount);
void farm_set_figure(nodework_demand *demand, uint32_t figure, uint32_t amount);
uint64_t farm_want_job(const nodework_demand *demand, uint8_t work_class);
uint64_t farm_want_work(const nodework_demand *demand, uint8_t work_class, uint32_t processor_ms);
void farm_set_size(uint16_t node, const nodework_demand *size);
void farm_set_closed(uint16_t node, bool no_new_work);
evtest_rc farm_health(uint16_t node, uint8_t health);
bool farm_join(uint16_t node, const nodework_demand *size);
evtest_rc farm_refuse(uint64_t seq, uint16_t node, uint8_t reason);
evtest_rc farm_start(void);

void farm_list_clear(void);
nodework_seen *farm_list(uint64_t seq, uint8_t phase);
evtest_rc farm_report(uint16_t node);
evtest_rc farm_report_all(const farm_end *end);

uint32_t farm_placed_count(void);
bool farm_placed_at(uint32_t which, farm_placed *placed);
uint32_t farm_open_tries(uint64_t job);

#endif
