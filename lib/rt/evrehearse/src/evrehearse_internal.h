#ifndef LIB_RT_EVREHEARSE_SRC_EVREHEARSE_INTERNAL_H
#define LIB_RT_EVREHEARSE_SRC_EVREHEARSE_INTERNAL_H

#include "lib/rt/evrehearse/evrehearse.h"

enum { EVREHEARSE_CRC_BYTES = 4 };

__attribute__((warn_unused_result)) unsigned char *evrehearse_tried(const evrehearse *run);
__attribute__((warn_unused_result)) unsigned char *evrehearse_made(const evrehearse *run);
__attribute__((warn_unused_result)) unsigned char *evrehearse_stored(const evrehearse *run);
__attribute__((warn_unused_result)) unsigned char *evrehearse_talked(const evrehearse *run);

__attribute__((warn_unused_result)) uint32_t evrehearse_index_of(const evrehearse *run, uint16_t system, uint16_t kind);
__attribute__((warn_unused_result)) evrehearse_row *evrehearse_at(const evrehearse *run, uint16_t system, uint16_t kind);

__attribute__((warn_unused_result)) bool evrehearse_kinds_hold(const evrehearse *run);
__attribute__((warn_unused_result)) bool evrehearse_is_fresh(const evrehearse *run, const rawfile_record *record);
__attribute__((warn_unused_result)) bool evrehearse_is_beside(const evrehearse *run, const rawfile_record *record);
__attribute__((warn_unused_result)) bool evrehearse_talk(evrehearse *run);
__attribute__((warn_unused_result)) bool evrehearse_waits(const evrehearse *run, uint16_t system);
void evrehearse_wait(evrehearse *run, const rawfile_record *record);

__attribute__((warn_unused_result)) bool evrehearse_version(evrehearse *run, uint32_t bytes);

__attribute__((warn_unused_result)) evrehearse_rc evrehearse_stop(evrehearse *run, evrehearse_rc result, const rawfile_record *record);
__attribute__((warn_unused_result)) evrehearse_rc evrehearse_try(evrehearse *run, const rawfile_record *record);
void evrehearse_end_step(evrehearse *run);
void evrehearse_compare(evrehearse *run);
__attribute__((warn_unused_result)) bool evrehearse_visit(void *context, const rawfile_record *record);

#endif
