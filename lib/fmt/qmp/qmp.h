#ifndef LIB_FMT_QMP_QMP_H
#define LIB_FMT_QMP_QMP_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/fmt/jpull/jpull.h"

enum {
    QMP_CLASS_CAP = 64,
    QMP_DESC_CAP = 256,
    QMP_EVENT_CAP = 64,
    QMP_QCODE_MAX = 32,
    QMP_ABS_AXIS_MAX = 32767,
    QMP_MICROSEC_MAX = 999999,
    QMP_JSON_DEPTH = 16,
    QMP_SCRATCH_CAP = 512
};

typedef enum qmp_codec_rc {
    QMP_CODEC_OK = 0,
    QMP_CODEC_ARG,
    QMP_CODEC_OVERFLOW,
    QMP_CODEC_INVALID,
    QMP_CODEC_UTF8,
    QMP_CODEC_DEPTH
} qmp_codec_rc;

typedef enum qmp_button {
    QMP_BTN_LEFT = 0,
    QMP_BTN_MIDDLE,
    QMP_BTN_RIGHT,
    QMP_BTN_WHEEL_UP,
    QMP_BTN_WHEEL_DOWN,
    QMP_BTN_SIDE,
    QMP_BTN_EXTRA
} qmp_button;

typedef enum qmp_msg_kind {
    QMP_MSG_NONE = 0,
    QMP_MSG_GREETING,
    QMP_MSG_RETURN,
    QMP_MSG_ERROR,
    QMP_MSG_EVENT
} qmp_msg_kind;

typedef struct qmp_version {
    uint32_t major;
    uint32_t minor;
    uint32_t micro;
    bool present;
} qmp_version;

typedef struct qmp_timestamp {
    int64_t seconds;
    uint32_t microseconds;
    bool present;
} qmp_timestamp;

typedef struct qmp_error_info {
    char error_class[QMP_CLASS_CAP];
    char desc[QMP_DESC_CAP];
    uint32_t class_len;
    uint32_t desc_len;
    bool class_truncated;
    bool desc_truncated;
} qmp_error_info;

typedef struct qmp_event_info {
    char name[QMP_EVENT_CAP];
    uint32_t name_len;
    bool name_truncated;
    qmp_timestamp stamp;
} qmp_event_info;

typedef struct qmp_message {
    qmp_msg_kind kind;
    qmp_version version;
    qmp_error_info error;
    qmp_event_info event;
} qmp_message;

typedef struct qmp_ups {
    const core_str_t *keys;
    const qmp_button *buttons;
    size_t key_count;
    size_t button_count;
} qmp_ups;

typedef struct qmp_codec_scratch {
    jpull_t pull;
    unsigned char room[QMP_SCRATCH_CAP];
} qmp_codec_scratch;

__attribute__((warn_unused_result)) qmp_codec_rc qmp_encode_capabilities(core_buf_t *out);
__attribute__((warn_unused_result)) qmp_codec_rc qmp_encode_abs_move(core_buf_t *out, uint16_t pos_x, uint16_t pos_y);
__attribute__((warn_unused_result)) qmp_codec_rc qmp_encode_button(core_buf_t *out, qmp_button button, bool down);
__attribute__((warn_unused_result)) qmp_codec_rc qmp_encode_key(core_buf_t *out, core_str_t qcode, bool down);
__attribute__((warn_unused_result)) qmp_codec_rc qmp_encode_ups(core_buf_t *out, const qmp_ups *ups);
__attribute__((warn_unused_result)) qmp_codec_rc qmp_encode_screendump(core_buf_t *out, core_str_t filename);
__attribute__((warn_unused_result)) qmp_codec_rc qmp_parse_line(qmp_codec_scratch *scratch, core_str_t line, qmp_message *out);

#endif
