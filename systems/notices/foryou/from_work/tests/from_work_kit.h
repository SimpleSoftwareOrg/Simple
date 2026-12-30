#ifndef SYSTEMS_NOTICES_FORYOU_FROM_WORK_TESTS_FROM_WORK_KIT_H
#define SYSTEMS_NOTICES_FORYOU_FROM_WORK_TESTS_FROM_WORK_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/notice/catalog/notice_book.h"
#include "lib/mod/notice/catalog/notice_checks.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/notices/foryou/from_work/from_work.h"

typedef struct from_work_kit_seen {
    notice_raise raise;
    notice_texts texts;
    uint8_t bytes[FROM_WORK_RAISE_MAX];
    from_work_out out;
} from_work_kit_seen;

__attribute__((warn_unused_result)) from_work_fact from_work_kit_base(from_work_fact_kind kind);
void from_work_kit_reset(from_work_kit_seen *seen);
__attribute__((warn_unused_result)) bool from_work_kit_raised_ok(from_work_result result, from_work_kit_seen *seen);
__attribute__((warn_unused_result)) bool from_work_kit_part_eq(ev_bytes part, const char *want);
__attribute__((warn_unused_result)) bool from_work_kit_part_has(ev_bytes part, const char *needle);
__attribute__((warn_unused_result)) bool from_work_kit_part_has_ci(ev_bytes part, const char *needle);
__attribute__((warn_unused_result)) bool from_work_kit_subject_eq(const uint8_t subject[NOTICE_SUBJECT_BYTES], from_work_key key);
__attribute__((warn_unused_result)) bool from_work_kit_over_ok(const from_work_over_fact *fact, uint16_t want_kind);

#endif
