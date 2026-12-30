#ifndef LIB_DRV_NODEKEEP_TESTS_NODEKEEP_KIT_H
#define LIB_DRV_NODEKEEP_TESTS_NODEKEEP_KIT_H

#include "lib/drv/nodekeep/tests/nodekeep_world.h"

enum { KIT_NODE = 5, KIT_MEMORY = 1000, KIT_WALL_MS = 60000 };

typedef struct kit {
    world place;
    nodekeep node;
    unsigned char frame[NODEFRAME_MOST_BYTES];
    nodework_want want;
    nodework_report head;
    nodework_seen seen[NODEWORK_TRIES_MOST];
    nodework_refused refused;
    nodework_beat beat;
    uint32_t reports;
    uint32_t refusals;
    uint32_t beats;
    uint32_t bad_frames;
    bool line_down;
} kit;

__attribute__((warn_unused_result)) bool nodekeep_kit_open(kit *bench);
__attribute__((warn_unused_result)) bool nodekeep_kit_restart(kit *bench);
__attribute__((warn_unused_result)) bool kit_reboot(kit *bench);
__attribute__((warn_unused_result)) bool kit_pass(kit *bench, uint64_t milliseconds);
__attribute__((warn_unused_result)) bool kit_order(kit *bench, uint8_t verb, uint64_t seq);
__attribute__((warn_unused_result)) bool kit_send_want(kit *bench, const nodework_want *want);
__attribute__((warn_unused_result)) bool kit_head_beat(kit *bench, uint64_t starts, uint64_t own_ms);
__attribute__((warn_unused_result)) nodework_seen kit_seen(const kit *bench, uint64_t seq);
__attribute__((warn_unused_result)) bool kit_shows(const kit *bench, uint64_t seq, uint8_t phase, uint8_t cause);
__attribute__((warn_unused_result)) bool kit_refused(const kit *bench, uint32_t refusals, uint64_t seq, uint8_t reason);
__attribute__((warn_unused_result)) uint32_t kit_begun(const kit *bench, uint64_t seq);

#endif
