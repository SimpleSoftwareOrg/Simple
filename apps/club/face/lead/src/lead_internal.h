#ifndef APPS_CLUB_FACE_LEAD_SRC_LEAD_INTERNAL_H
#define APPS_CLUB_FACE_LEAD_SRC_LEAD_INTERNAL_H

#include "apps/club/face/lead/lead.h"
#include "lib/base/core/buf.h"

enum {
    LEAD_PLACE_BYTES = 96,
    LEAD_TIME_BYTES = 48,
    LEAD_DAY_BYTES = 80
};

void lead_put_clean(core_buf_t *target, core_str_t source, size_t room);
__attribute__((warn_unused_result)) core_str_t lead_clean_into(core_str_t source, char *storage, size_t capacity);
__attribute__((warn_unused_result)) bool lead_prepare(const lead_facts *facts, char room[LEAD_LINE_BYTES], core_buf_t *target);
__attribute__((warn_unused_result)) core_str_t lead_finish(core_buf_t *target);
__attribute__((warn_unused_result)) bool lead_has_event(const lead_event *event);
__attribute__((warn_unused_result)) bool lead_next_ready(const lead_next *next);
void lead_write_more(core_buf_t *target, uint32_t more);

#endif
