#ifndef SYSTEMS_NOTICES_FORYOU_FROM_WORK_SRC_FROM_WORK_INTERNAL_H
#define SYSTEMS_NOTICES_FORYOU_FROM_WORK_SRC_FROM_WORK_INTERNAL_H

#include "systems/notices/foryou/from_work/from_work.h"

typedef struct from_work_writer {
    uint8_t *bytes;
    size_t room;
    uint32_t written;
    uint16_t part_limit;
    uint16_t part_len;
    from_work_result error;
} from_work_writer;

typedef struct from_work_context {
    const notice_kind_row *row;
    from_work_writer writer;
    notice_raise raise;
} from_work_context;

void from_work_writer_init(from_work_writer *writer, from_work_out *out);
void from_work_writer_begin(from_work_writer *writer, uint16_t limit);
void from_work_writer_bytes(from_work_writer *writer, const char *text, size_t length);
void from_work_writer_text(from_work_writer *writer, const char *text);
void from_work_writer_str(from_work_writer *writer, core_str_t text);
void from_work_writer_u32(from_work_writer *writer, uint32_t value);
__attribute__((warn_unused_result)) bool from_work_text_ok(core_str_t text, bool required);
void from_work_put_subject(uint8_t subject[NOTICE_SUBJECT_BYTES], from_work_key key);
void from_work_put_title(from_work_context *context, core_str_t title);
void from_work_put_remarks(from_work_writer *writer, uint32_t remarks);
void from_work_put_duration(from_work_writer *writer, uint32_t seconds);
__attribute__((warn_unused_result)) from_work_result from_work_finish(from_work_context *context, from_work_out *out);

#endif
