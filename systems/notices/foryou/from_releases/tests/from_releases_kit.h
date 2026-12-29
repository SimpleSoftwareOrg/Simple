#ifndef SYSTEMS_NOTICES_FORYOU_FROM_RELEASES_TESTS_FROM_RELEASES_KIT_H
#define SYSTEMS_NOTICES_FORYOU_FROM_RELEASES_TESTS_FROM_RELEASES_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/mod/notice/catalog/notice_book.h"
#include "lib/mod/notice/catalog/notice_checks.h"
#include "lib/rt/evcat/evcat.h"
#include "systems/notices/foryou/from_releases/from_releases.h"

enum { FROM_RELEASES_KIT_ROOM = sizeof(notice_raise) + NOTICE_TAIL_MOST, FROM_RELEASES_KIT_PERSON = 17 };

typedef struct from_releases_kit_seen {
    notice_raise raise;
    notice_texts texts;
    uint8_t bytes[FROM_RELEASES_KIT_ROOM];
    from_releases_out out;
} from_releases_kit_seen;

__attribute__((warn_unused_result)) from_releases_meta from_releases_kit_meta(void);
void from_releases_kit_reset(from_releases_kit_seen *seen);
__attribute__((warn_unused_result)) bool from_releases_kit_raised_ok(from_releases_result result, from_releases_kit_seen *seen);
__attribute__((warn_unused_result)) bool from_releases_kit_part_eq(ev_bytes part, const char *want);
__attribute__((warn_unused_result)) bool from_releases_kit_over_ok(const from_releases_over_fact *fact, uint16_t want_kind,
                                                                   const uint8_t want_subject[NOTICE_SUBJECT_BYTES]);

#endif
