#ifndef LIB_FMT_WSFRAME_TESTS_WSFRAME_KIT_H
#define LIB_FMT_WSFRAME_TESTS_WSFRAME_KIT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/wsframe/wsframe.h"

enum {
    WSFRAME_KIT_TRACE_MAX = 16384
};

typedef struct wsframe_frame_spec {
    uint8_t first_byte;
    uint8_t mask[4];
    const uint8_t *payload;
    size_t len;
} wsframe_frame_spec;

typedef struct wsframe_kit_trace {
    uint8_t data[WSFRAME_KIT_TRACE_MAX];
    size_t len;
    size_t event_count;
    wsframe_read_rc last_rc;
    uint16_t close_code;
    bool overflow;
} wsframe_kit_trace;

__attribute__((warn_unused_result)) size_t wsframe_kit_pack(wsframe_frame_spec spec, uint8_t *out, size_t out_cap);
__attribute__((warn_unused_result)) size_t wsframe_kit_pack_text(const uint8_t *payload, size_t len, uint8_t *out, size_t out_cap);
void wsframe_kit_record(wsframe_kit_trace *trace, const wsframe_event *event);
void wsframe_kit_run_step(wsframe_reader *reader, wsframe_bytes input, size_t step, wsframe_kit_trace *trace);
void wsframe_kit_run_split(wsframe_reader *reader, wsframe_bytes input, size_t split_at, wsframe_kit_trace *trace);
__attribute__((warn_unused_result)) bool wsframe_kit_trace_equal(const wsframe_kit_trace *first, const wsframe_kit_trace *second);

#endif
