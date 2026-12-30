#ifndef LIB_FMT_PLAYBOOK_PLAYBOOK_H
#define LIB_FMT_PLAYBOOK_PLAYBOOK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum {
    PLAYBOOK_FILE_MAX = 32768,
    PLAYBOOK_LINE_MAX = 160,
    PLAYBOOK_FORMAT_VER = 1,
    PLAYBOOK_FRAME_W = 1280,
    PLAYBOOK_FRAME_H = 800,
    PLAYBOOK_HOSTS_MAX = 8,
    PLAYBOOK_PRECONDS_MAX = 8,
    PLAYBOOK_CONTROLS_MAX = 64,
    PLAYBOOK_SCREENS_MAX = 64,
    PLAYBOOK_CHECKS_MAX = 3,
    PLAYBOOK_STEPS_MAX = 64,
    PLAYBOOK_READBACKS_MAX = 4,
    PLAYBOOK_PREVIEW_FIELDS_MAX = 12,
    PLAYBOOK_NAME_MIN = 3,
    PLAYBOOK_NAME_MAX = 32,
    PLAYBOOK_NAME_CAP = 33,
    PLAYBOOK_HOST_MIN = 4,
    PLAYBOOK_HOST_MAX = 128,
    PLAYBOOK_HOST_CAP = 129,
    PLAYBOOK_HOST_LABEL_MAX = 63,
    PLAYBOOK_LABEL_MIN = 1,
    PLAYBOOK_LABEL_MAX = 64,
    PLAYBOOK_LABEL_CAP = 65,
    PLAYBOOK_HASH_BYTES = 32,
    PLAYBOOK_CROP_TOL_MAX = 100,
    PLAYBOOK_CROP_DELTA_MAX = 255,
    PLAYBOOK_STEP_WAIT_MAX = 30000,
    PLAYBOOK_READBACK_WAIT_MIN = 1000,
    PLAYBOOK_READBACK_WAIT_MAX = 30000,
    PLAYBOOK_TOTAL_WAIT_MAX = 180000
};

typedef enum playbook_rc {
    PLAYBOOK_OK = 0,
    PLAYBOOK_REFUSED_ARG,
    PLAYBOOK_REFUSED_SYNTAX,
    PLAYBOOK_REFUSED_BOUND,
    PLAYBOOK_REFUSED_VERSION,
    PLAYBOOK_REFUSED_FRAME,
    PLAYBOOK_REFUSED_HOST,
    PLAYBOOK_REFUSED_PRECOND,
    PLAYBOOK_REFUSED_STEP_KIND,
    PLAYBOOK_REFUSED_FIELD,
    PLAYBOOK_REFUSED_MEDIA,
    PLAYBOOK_REFUSED_KEY,
    PLAYBOOK_REFUSED_QID,
    PLAYBOOK_REFUSED_CHECK_KIND,
    PLAYBOOK_REFUSED_RECT,
    PLAYBOOK_REFUSED_HASH,
    PLAYBOOK_REFUSED_REF,
    PLAYBOOK_REFUSED_DUPLICATE,
    PLAYBOOK_REFUSED_SEQUENCE,
    PLAYBOOK_REFUSED_GATE,
    PLAYBOOK_REFUSED_WAIT_BUDGET
} playbook_rc;

typedef enum playbook_precond_kind {
    PLAYBOOK_PRECOND_SESSION_ALIVE = 0,
    PLAYBOOK_PRECOND_CONSOLE_UNLOCKED,
    PLAYBOOK_PRECOND_MEDIA_STAGED,
    PLAYBOOK_PRECOND_HOST_ALLOWED,
    PLAYBOOK_PRECOND_KIND_COUNT
} playbook_precond_kind;

typedef enum playbook_check_kind {
    PLAYBOOK_CHECK_HASH = 0,
    PLAYBOOK_CHECK_CROP,
    PLAYBOOK_CHECK_MODEL,
    PLAYBOOK_CHECK_KIND_COUNT
} playbook_check_kind;

typedef enum playbook_step_kind {
    PLAYBOOK_STEP_MOVE = 0,
    PLAYBOOK_STEP_CLICK,
    PLAYBOOK_STEP_TYPE,
    PLAYBOOK_STEP_UPLOAD,
    PLAYBOOK_STEP_KEY,
    PLAYBOOK_STEP_WAIT,
    PLAYBOOK_STEP_KIND_COUNT
} playbook_step_kind;

typedef enum playbook_field_kind {
    PLAYBOOK_FIELD_TITLE = 0,
    PLAYBOOK_FIELD_SHORT_TEXT,
    PLAYBOOK_FIELD_BODY_TEXT,
    PLAYBOOK_FIELD_EVENT_DATE,
    PLAYBOOK_FIELD_EVENT_TIME,
    PLAYBOOK_FIELD_LINEUP,
    PLAYBOOK_FIELD_DRESS_CODE,
    PLAYBOOK_FIELD_TICKET_NOTE,
    PLAYBOOK_FIELD_EVENT_URL,
    PLAYBOOK_FIELD_KIND_COUNT
} playbook_field_kind;

typedef enum playbook_media_slot {
    PLAYBOOK_MEDIA_IMAGE_1 = 0,
    PLAYBOOK_MEDIA_IMAGE_2,
    PLAYBOOK_MEDIA_IMAGE_3,
    PLAYBOOK_MEDIA_IMAGE_4,
    PLAYBOOK_MEDIA_SLOT_COUNT
} playbook_media_slot;

typedef enum playbook_key_kind {
    PLAYBOOK_KEY_ENTER = 0,
    PLAYBOOK_KEY_TAB,
    PLAYBOOK_KEY_SHIFT_TAB,
    PLAYBOOK_KEY_ESCAPE,
    PLAYBOOK_KEY_BACKSPACE,
    PLAYBOOK_KEY_ARROW_DOWN,
    PLAYBOOK_KEY_ARROW_UP,
    PLAYBOOK_KEY_SPACE,
    PLAYBOOK_KEY_KIND_COUNT
} playbook_key_kind;

typedef enum playbook_qid {
    PLAYBOOK_QID_NONE = 0,
    PLAYBOOK_QID_SESSION_ALIVE,
    PLAYBOOK_QID_NO_BLOCKER,
    PLAYBOOK_QID_SCREEN_MATCHES,
    PLAYBOOK_QID_LOCATE_CONTROL,
    PLAYBOOK_QID_PREVIEW_MATCHES,
    PLAYBOOK_QID_SUBMIT_READY,
    PLAYBOOK_QID_READBACK_OUTCOME,
    PLAYBOOK_QID_CHOOSE_NEXT_STEP,
    PLAYBOOK_QID_COUNT
} playbook_qid;

typedef struct playbook_error_t {
    playbook_rc reason;
    uint32_t line;
    uint32_t column;
} playbook_error_t;

typedef struct playbook_rect_t {
    uint16_t pos_x;
    uint16_t pos_y;
    uint16_t width;
    uint16_t height;
} playbook_rect_t;

typedef struct playbook_host_t {
    char name[PLAYBOOK_HOST_CAP];
    uint8_t len;
    uint8_t reserved[2];
} playbook_host_t;

typedef struct playbook_control_t {
    playbook_rect_t region;
    uint8_t crop_hash[PLAYBOOK_HASH_BYTES];
    char name[PLAYBOOK_NAME_CAP];
    char label[PLAYBOOK_LABEL_CAP];
    uint8_t name_len;
    uint8_t label_len;
    uint8_t has_crop;
    uint8_t crop_tol;
    uint8_t fallback_qid;
    uint8_t crop_delta;
} playbook_control_t;

typedef struct playbook_check_t {
    playbook_rect_t region;
    uint8_t hash[PLAYBOOK_HASH_BYTES];
    uint8_t present;
    uint8_t kind;
    uint8_t crop_tol;
    uint8_t qid;
    uint8_t crop_delta;
} playbook_check_t;

typedef struct playbook_screen_t {
    playbook_check_t checks[PLAYBOOK_CHECKS_MAX];
    char name[PLAYBOOK_NAME_CAP];
    uint8_t name_len;
    uint8_t check_count;
    uint8_t reserved;
} playbook_screen_t;

typedef struct playbook_step_t {
    uint32_t wait_ms;
    uint8_t seq;
    uint8_t kind;
    uint8_t arg_index;
    uint8_t screen_index;
} playbook_step_t;

typedef struct playbook_preview_t {
    playbook_rect_t region;
    uint8_t qid;
    uint8_t field_count;
    uint8_t fields[PLAYBOOK_PREVIEW_FIELDS_MAX];
    uint8_t reserved[2];
} playbook_preview_t;

typedef struct playbook_gate_t {
    uint8_t step_seq;
    uint8_t control_index;
    uint8_t qid;
    uint8_t reserved;
} playbook_gate_t;

typedef struct playbook_readback_t {
    uint32_t wait_ms;
    uint8_t screen_index;
    uint8_t qid;
    uint8_t reserved[2];
} playbook_readback_t;

typedef struct playbook_t {
    uint32_t format_ver;
    uint32_t total_wait_ms;
    uint16_t frame_width;
    uint16_t frame_height;
    char name[PLAYBOOK_NAME_CAP];
    uint8_t name_len;
    uint8_t landmark_screen;
    uint8_t host_count;
    uint8_t precond_count;
    uint8_t control_count;
    uint8_t screen_count;
    uint8_t step_count;
    uint8_t readback_count;
    uint8_t preconds[PLAYBOOK_PRECONDS_MAX];
    playbook_host_t hosts[PLAYBOOK_HOSTS_MAX];
    playbook_control_t controls[PLAYBOOK_CONTROLS_MAX];
    playbook_screen_t screens[PLAYBOOK_SCREENS_MAX];
    playbook_step_t steps[PLAYBOOK_STEPS_MAX];
    playbook_preview_t preview;
    playbook_gate_t gate;
    playbook_readback_t readbacks[PLAYBOOK_READBACKS_MAX];
} playbook_t;

__attribute__((warn_unused_result)) playbook_rc playbook_parse(core_str_t text, playbook_t *out, playbook_error_t *err);
__attribute__((warn_unused_result)) bool playbook_hash(core_str_t text, uint8_t out[PLAYBOOK_HASH_BYTES]);
__attribute__((warn_unused_result)) playbook_rc playbook_write(const playbook_t *book, core_buf_t *out);

#endif
