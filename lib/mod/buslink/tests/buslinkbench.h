#ifndef LIB_MOD_BUSLINK_TESTS_BUSLINKBENCH_H
#define LIB_MOD_BUSLINK_TESTS_BUSLINKBENCH_H

#include <stdbool.h>
#include <stdint.h>

#include "lib/mod/buslink/tests/buslinkbench_item.h"
#include "lib/rt/evtest/evtest.h"

enum { BUSLINKBENCH_WRITER = 7, BUSLINKBENCH_TIME_THERE_US = 1000, BUSLINKBENCH_TIME_HERE_US = 5000 };

typedef struct buslinkbench_way {
    uint32_t list;
    uint16_t system;
} buslinkbench_way;

extern evtest_kit buslinkbench_kit;

__attribute__((warn_unused_result)) buslink_arrived buslinkbench_event(buslinkbench_way way, uint16_t kind, uint64_t seq, uint64_t before);
__attribute__((warn_unused_result)) uint32_t buslinkbench_pack(unsigned char *payload, const buslink_arrived *event, const void *stored);

__attribute__((warn_unused_result)) bool buslinkbench_open(void);
__attribute__((warn_unused_result)) bool buslinkbench_open_with(const buslink_state *table);
__attribute__((warn_unused_result)) bool buslinkbench_send(const buslink_arrived *event, const void *stored);
__attribute__((warn_unused_result)) bool buslinkbench_count_sent(buslinkbench_way way, uint64_t seq, uint64_t before);
__attribute__((warn_unused_result)) bool buslinkbench_gave(uint64_t number);
__attribute__((warn_unused_result)) bool buslinkbench_gave_nothing(void);
__attribute__((warn_unused_result)) bool buslinkbench_told_hole(const buslink_hole *wanted);
__attribute__((warn_unused_result)) bool buslinkbench_refused_for(const buslink_arrived *event, uint8_t reason);
__attribute__((warn_unused_result)) uint64_t buslinkbench_last(buslinkbench_way way);

#endif
