#ifndef LIB_RT_EVREHEARSE_TESTS_REHEARSE_KIT_H
#define LIB_RT_EVREHEARSE_TESTS_REHEARSE_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evrehearse/evrehearse.h"
#include "lib/rt/evreplay/tests/replay_kit.h"

enum { REHEARSE_ROWS = 64, REHEARSE_SEEN = 32 };

typedef struct rehearse_seen {
    evrehearse_place places[REHEARSE_SEEN];
    uint32_t stored_bytes[REHEARSE_SEEN];
    uint32_t made_bytes[REHEARSE_SEEN];
    uint32_t count;
    uint16_t wanted_kind;
    uint8_t reserved[2];
} rehearse_seen;

typedef struct rehearse_done {
    evrehearse run;
    evrehearse_report report;
    evrehearse_row rows[REHEARSE_ROWS];
    rehearse_seen seen;
} rehearse_done;

__attribute__((warn_unused_result)) evrehearse_config rehearse_kit_config(const ev_application *application);
__attribute__((warn_unused_result)) evrehearse_rc rehearse_kit_run(const evrehearse_config *config);
__attribute__((warn_unused_result)) evrehearse_rc rehearse_kit_app(const ev_application *application);
__attribute__((warn_unused_result)) rehearse_done *rehearse_kit_done(void);
__attribute__((warn_unused_result)) bool rehearse_kit_silent(uint16_t system, const char *kind, const char *module);
__attribute__((warn_unused_result)) bool rehearse_kit_holds(const unsigned char *needle, uint32_t bytes);

#endif
