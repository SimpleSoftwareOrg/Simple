#ifndef LIB_FMT_QMP_SRC_QMP_INTERNAL_H
#define LIB_FMT_QMP_SRC_QMP_INTERNAL_H

#include "lib/fmt/qmp/qmp.h"

typedef struct qmp_reader {
    qmp_codec_scratch *scratch;
    jpull_tok_t token;
    qmp_codec_rc status;
} qmp_reader;

typedef struct qmp_bounded_text {
    char *dest;
    uint32_t cap;
    uint32_t *length;
    bool *truncated;
} qmp_bounded_text;

__attribute__((warn_unused_result)) jpull_kind_t qmp_next(qmp_reader *reader);
__attribute__((warn_unused_result)) bool qmp_skip_value(qmp_reader *reader, jpull_kind_t first);
__attribute__((warn_unused_result)) bool qmp_copy_bounded(const jpull_tok_t *token, qmp_bounded_text target);
__attribute__((warn_unused_result)) bool qmp_read_u32(qmp_reader *reader, jpull_kind_t kind, uint32_t limit, uint32_t *value);
__attribute__((warn_unused_result)) bool qmp_read_i64(qmp_reader *reader, jpull_kind_t kind, int64_t *value);

__attribute__((warn_unused_result)) bool qmp_parse_greeting_obj(qmp_reader *reader, qmp_version *version);
__attribute__((warn_unused_result)) bool qmp_parse_error_obj(qmp_reader *reader, qmp_error_info *error);
__attribute__((warn_unused_result)) bool qmp_parse_timestamp_obj(qmp_reader *reader, qmp_timestamp *stamp);

#endif
