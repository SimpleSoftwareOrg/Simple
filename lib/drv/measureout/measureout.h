#ifndef LIB_DRV_MEASUREOUT_MEASUREOUT_H
#define LIB_DRV_MEASUREOUT_MEASUREOUT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/drv/measureout/measureframe.h"
#include "lib/io/qmp/qmp_io.h"

enum {
    MEASUREOUT_BUFFER_BYTES = 65536,
    MEASUREOUT_LOST_BYTES = MEASUREFRAME_HEAD_BYTES + sizeof(measure_lost),
    MEASUREOUT_BUFFER_LEAST = MEASUREOUT_LOST_BYTES + MEASUREFRAME_MOST_BYTES,
    MEASUREOUT_SOURCE_BYTES = sizeof(measure_source) + MEASURE_LABEL_MOST,
    MEASUREOUT_FIRST_WAIT_MS = 1000,
    MEASUREOUT_LAST_WAIT_MS = 60000
};

typedef struct measureout_settings {
    measure_source source;
    core_str_t program;
    int64_t time_us;
    unsigned char *buffer;
    uint32_t buffer_bytes;
    core_str_t place;
    const qmp_sys *sys;
    void *sys_context;
    bool off;
} measureout_settings;

extern const char measureout_place[];

typedef struct measureout {
    qmp_io line;
    core_str_t place;
    unsigned char *buffer;
    size_t size;
    size_t first;
    size_t used;
    size_t taken;
    size_t source_taken;
    uint32_t source_bytes;
    uint32_t source;
    uint32_t wait_ms;
    uint64_t now_ms;
    uint64_t try_at_ms;
    uint64_t dropped;
    uint64_t dropped_total;
    int64_t dropped_us;
    bool is_on;
    char unread;
    unsigned char source_frame[MEASUREFRAME_MOST_BYTES];
    unsigned char frame[MEASUREFRAME_MOST_BYTES];
} measureout;

__attribute__((warn_unused_result)) bool measureout_init(measureout *out, const measureout_settings *settings);
void measureout_say(measureout *out, const measureframe_record *record);
void measureout_turn(measureout *out, uint64_t now_ms);
void measureout_close(measureout *out);

#endif
