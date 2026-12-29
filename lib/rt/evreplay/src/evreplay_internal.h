#ifndef LIB_RT_EVREPLAY_SRC_EVREPLAY_INTERNAL_H
#define LIB_RT_EVREPLAY_SRC_EVREPLAY_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/rt/evreplay/evreplay.h"

enum {
    EVREPLAY_ALIGN = 8,
    EVREPLAY_FIRST_RECORD = RAWFILE_HEADER_BYTES,
    EVREPLAY_CRC_BYTES = 4,
    EVREPLAY_IMPORT_ENDED = 2,
    EVREPLAY_IMPORT_STATE_AT = 2,
    EVREPLAY_IMPORT_HEAD_BYTES = 8,
    EVREPLAY_IMPORT_SEQ_BYTES = 8,
    EVREPLAY_NO_SYSTEM = 0xFFFF,
    EVREPLAY_SUM_GROUPS = 16,
    EVREPLAY_SUM_BYTES = 65536
};

__attribute__((warn_unused_result)) uint64_t evreplay_slot_bytes(uint32_t group_bytes);
__attribute__((warn_unused_result)) unsigned char *evreplay_walk_buffer(const evreplay *replay);
__attribute__((warn_unused_result)) unsigned char *evreplay_windows(const evreplay *replay);
__attribute__((warn_unused_result)) unsigned char *evreplay_spare(const evreplay *replay);
__attribute__((warn_unused_result)) uint16_t evreplay_systems(const evreplay *replay);

__attribute__((warn_unused_result)) bool evreplay_visit(void *context, const rawfile_record *record);
__attribute__((warn_unused_result)) evreplay_rc evreplay_after_walk(evreplay *replay);

__attribute__((warn_unused_result)) evreplay_rc evreplay_link(evreplay *replay, const rawfile_record *record);
__attribute__((warn_unused_result)) bool evreplay_in_range(const evreplay *replay);
__attribute__((warn_unused_result)) evreplay_rc evreplay_unfinished_import(evreplay *replay);
__attribute__((warn_unused_result)) evreplay_rc evreplay_pending_total(evreplay *replay);

__attribute__((warn_unused_result)) evreplay_rc evreplay_start(evreplay *replay, const rawfile_record *record);
__attribute__((warn_unused_result)) evreplay_rc evreplay_compare(evreplay *replay, const rawfile_record *record);

__attribute__((warn_unused_result)) evreplay_rc evreplay_fold_stored(evreplay *replay, const rawfile_record *record);
__attribute__((warn_unused_result)) evreplay_rc evreplay_fold_unrouted(evreplay *replay, const rawfile_record *record);
__attribute__((warn_unused_result)) evreplay_rc evreplay_refold(evreplay *replay, uint16_t system, uint64_t end);
__attribute__((warn_unused_result)) evstep_near *evreplay_near(evreplay *replay);
void evreplay_watch_step(evreplay *replay);
void evreplay_watch(evreplay *replay);
__attribute__((warn_unused_result)) bool evreplay_group_ends(evreplay *replay, uint64_t offset);
__attribute__((warn_unused_result)) bool evreplay_sums_hold(evreplay *replay);

__attribute__((warn_unused_result)) evreplay_rc evreplay_fail(evreplay *replay, evreplay_rc result, const rawfile_record *record);
__attribute__((warn_unused_result)) evreplay_rc evreplay_differ(evreplay *replay, uint64_t offset, uint32_t byte);
__attribute__((warn_unused_result)) evreplay_rc evreplay_of_link(evlink_rc result);
__attribute__((warn_unused_result)) evreplay_rc evreplay_of_file(rawfile_rc result);
__attribute__((warn_unused_result)) uint16_t evreplay_load16(const unsigned char *bytes);
__attribute__((warn_unused_result)) uint64_t evreplay_load64(const unsigned char *bytes);

#endif
