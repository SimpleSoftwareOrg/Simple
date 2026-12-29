#ifndef APPS_CLUB_APP_CLUB_SHAPE_H
#define APPS_CLUB_APP_CLUB_SHAPE_H

#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/rt/evdecl/evdecl.h"

enum { CLUB_SHAPE_BYTES = 65536, CLUB_SHAPE_LINES = 1024 };

typedef enum {
    CLUB_SHAPE_SAME = 0,
    CLUB_SHAPE_STALE,
    CLUB_SHAPE_SYSTEMS,
    CLUB_SHAPE_CATALOG,
    CLUB_SHAPE_UNSAFE,
    CLUB_SHAPE_REMOVED,
    CLUB_SHAPE_RETIRED,
    CLUB_SHAPE_USED_UP,
    CLUB_SHAPE_LOCK,
    CLUB_SHAPE_ROOM
} club_shape_finding;

typedef struct club_shape_report {
    club_shape_finding finding;
    uint32_t line;
    const char *row;
    size_t row_bytes;
} club_shape_report;

__attribute__((warn_unused_result)) size_t club_shape_write(const ev_application *application, char *out, size_t cap);
__attribute__((warn_unused_result)) size_t club_shape_write_part(const ev_application *application, uint16_t part, char *out, size_t cap);
__attribute__((warn_unused_result)) club_shape_finding club_shape_judge(const ev_application *application, const char *lock, size_t bytes,
                                                                        club_shape_report *report);
__attribute__((warn_unused_result)) club_shape_finding club_shape_compare(core_str_t lock, core_str_t built, club_shape_report *report);
void club_shape_put_word(core_buf_t *out, const char *word);
void club_shape_put_number(core_buf_t *out, uint64_t number);
void club_shape_put_rows(core_buf_t *out, const ev_system *system);
__attribute__((warn_unused_result)) size_t club_shape_say(const club_shape_report *report, char *out, size_t cap);
__attribute__((warn_unused_result)) const char *club_shape_step(const club_shape_report *report);

#endif
