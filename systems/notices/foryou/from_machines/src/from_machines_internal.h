#ifndef SYSTEMS_NOTICES_FORYOU_FROM_MACHINES_SRC_FROM_MACHINES_INTERNAL_H
#define SYSTEMS_NOTICES_FORYOU_FROM_MACHINES_SRC_FROM_MACHINES_INTERNAL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "systems/notices/foryou/from_machines/from_machines.h"

typedef struct fm_writer {
    uint8_t *bytes;
    size_t capacity;
    size_t length;
    uint16_t title_len;
    bool overflow;
} fm_writer;

typedef struct fm_header {
    uint8_t subject[NOTICE_SUBJECT_BYTES];
    uint64_t opens_number;
    uint32_t project;
    uint16_t kind;
    uint8_t opens;
} fm_header;

typedef struct fm_parts {
    const char *title_head;
    uint64_t title_first;
    bool has_title_first;
    const char *title_mid;
    uint64_t title_second;
    bool has_title_second;
} fm_parts;

void fm_put_u16_le(uint8_t *bytes, uint16_t value);
void fm_put_u32_le(uint8_t *bytes, uint32_t value);
void fm_put_u64_le(uint8_t *bytes, uint64_t value);

void fm_writer_init(fm_writer *writer, uint8_t *bytes, size_t capacity);
void fm_writer_byte(fm_writer *writer, uint8_t byte);
void fm_writer_bytes(fm_writer *writer, const void *data, size_t length);
void fm_writer_text(fm_writer *writer, const char *text);
void fm_writer_u64(fm_writer *writer, uint64_t value);
void fm_writer_clean(fm_writer *writer, const char *raw, size_t raw_len);

__attribute__((warn_unused_result)) from_machines_result fm_check_call(const from_machines_meta *meta, const void *fact, from_machines_out *out);
__attribute__((warn_unused_result)) from_machines_result fm_start_titled(from_machines_out *out, const fm_parts *parts, fm_writer *writer);
__attribute__((warn_unused_result)) from_machines_result fm_finish_raise(const from_machines_meta *meta, const fm_header *header, fm_writer *writer,
                                                                         from_machines_out *out);
__attribute__((warn_unused_result)) from_machines_result fm_emit_over(const from_machines_meta *meta, uint16_t kind,
                                                                      const uint8_t subject[NOTICE_SUBJECT_BYTES], from_machines_out *out);

#endif
