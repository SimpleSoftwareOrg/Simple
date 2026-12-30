#ifndef SYSTEMS_NOTICES_FORYOU_FROM_RELEASES_SRC_FROM_RELEASES_INTERNAL_H
#define SYSTEMS_NOTICES_FORYOU_FROM_RELEASES_SRC_FROM_RELEASES_INTERNAL_H

#include "systems/notices/foryou/from_releases/from_releases.h"

typedef struct from_releases_writer {
    uint8_t *bytes;
    size_t room;
    uint32_t written;
    uint16_t part_limit;
    uint16_t part_len;
    from_releases_result error;
} from_releases_writer;

typedef struct from_releases_context {
    const notice_kind_row *row;
    from_releases_writer writer;
    notice_raise raise;
} from_releases_context;

void from_releases_writer_begin(from_releases_writer *writer, uint16_t limit);
void from_releases_writer_bytes(from_releases_writer *writer, const char *text, size_t length);
void from_releases_writer_text(from_releases_writer *writer, const char *text);
void from_releases_writer_str(from_releases_writer *writer, core_str_t text);
void from_releases_writer_u64(from_releases_writer *writer, uint64_t value);

__attribute__((warn_unused_result)) bool from_releases_text_ok(core_str_t text, bool required);
__attribute__((warn_unused_result)) from_releases_result from_releases_prepare(uint16_t kind_number, const from_releases_meta *meta,
                                                                               from_releases_out *out, from_releases_context *context);
void from_releases_put_subject(uint8_t subject[NOTICE_SUBJECT_BYTES], uint64_t key, uint32_t first, uint32_t second);
void from_releases_init_raise(notice_raise *raise, const from_releases_meta *meta, const notice_kind_row *row,
                              bool known_holds_up);
void from_releases_put_title(from_releases_context *context, core_str_t title);
void from_releases_put_choices(from_releases_context *context);
void from_releases_put_users(from_releases_writer *writer, from_releases_users users);
__attribute__((warn_unused_result)) from_releases_result from_releases_finish(from_releases_context *context, from_releases_out *out);

#endif
