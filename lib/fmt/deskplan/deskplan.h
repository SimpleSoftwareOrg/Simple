#ifndef LIB_FMT_DESKPLAN_DESKPLAN_H
#define LIB_FMT_DESKPLAN_DESKPLAN_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"

enum {
    DESKPLAN_FILE_MAX = 32768,
    DESKPLAN_LINE_MAX = 4096,
    DESKPLAN_FORMAT_VER = 2,
    DESKPLAN_HOSTS_MAX = 32,
    DESKPLAN_FRAME_HOSTS_MAX = 8,
    DESKPLAN_CONTROLS_MAX = 64,
    DESKPLAN_FORBIDDEN_MAX = 8,
    DESKPLAN_SCREENS_MAX = 16,
    DESKPLAN_STEPS_MAX = 64,
    DESKPLAN_COMPARES_MAX = 64,
    DESKPLAN_READBACKS_MAX = 4,
    DESKPLAN_NAME_MIN = 3,
    DESKPLAN_NAME_MAX = 32,
    DESKPLAN_NAME_CAP = 33,
    DESKPLAN_HOST_MIN = 4,
    DESKPLAN_HOST_MAX = 128,
    DESKPLAN_HOST_CAP = 129,
    DESKPLAN_HOST_LABEL_MAX = 63,
    DESKPLAN_URL_MAX = 392,
    DESKPLAN_PATH_MAX = 256,
    DESKPLAN_PATH_CAP = 257,
    DESKPLAN_TEXT_MIN = 1,
    DESKPLAN_TEXT_MAX = 128,
    DESKPLAN_TEXT_CAP = 129,
    DESKPLAN_WAIT_MAX = 30000
};

typedef enum deskplan_rc {
    DESKPLAN_OK = 0,
    DESKPLAN_REFUSED_ARG,
    DESKPLAN_REFUSED_SYNTAX,
    DESKPLAN_REFUSED_ORDER,
    DESKPLAN_REFUSED_BOUND,
    DESKPLAN_REFUSED_VERSION,
    DESKPLAN_REFUSED_JOB,
    DESKPLAN_REFUSED_HOST,
    DESKPLAN_REFUSED_WILDCARD,
    DESKPLAN_REFUSED_URL,
    DESKPLAN_REFUSED_SCHEME,
    DESKPLAN_REFUSED_URL_HOST,
    DESKPLAN_REFUSED_PATH,
    DESKPLAN_REFUSED_CONTROL_KIND,
    DESKPLAN_REFUSED_TEXT,
    DESKPLAN_REFUSED_STEP_KIND,
    DESKPLAN_REFUSED_JOB_STEP,
    DESKPLAN_REFUSED_FIELD,
    DESKPLAN_REFUSED_MEDIA,
    DESKPLAN_REFUSED_KEY,
    DESKPLAN_REFUSED_REF,
    DESKPLAN_REFUSED_DUPLICATE,
    DESKPLAN_REFUSED_UNUSED,
    DESKPLAN_REFUSED_COMPARE,
    DESKPLAN_REFUSED_MONEY,
    DESKPLAN_REFUSED_GATE,
    DESKPLAN_REFUSED_FORBIDDEN
} deskplan_rc;

typedef enum deskplan_job {
    DESKPLAN_JOB_CREATE = 0,
    DESKPLAN_JOB_CHANGE,
    DESKPLAN_JOB_DELETE,
    DESKPLAN_JOB_CHECK_LIVE,
    DESKPLAN_JOB_CHECK_SIGNED_IN,
    DESKPLAN_JOB_PREPARE,
    DESKPLAN_JOB_SUBMIT,
    DESKPLAN_JOB_COUNT
} deskplan_job;

typedef enum deskplan_scheme {
    DESKPLAN_SCHEME_HTTPS = 0,
    DESKPLAN_SCHEME_HTTP,
    DESKPLAN_SCHEME_COUNT
} deskplan_scheme;

typedef enum deskplan_control_kind {
    DESKPLAN_CTRL_ENTRY = 0,
    DESKPLAN_CTRL_COMBO,
    DESKPLAN_CTRL_BUTTON,
    DESKPLAN_CTRL_LINK,
    DESKPLAN_CTRL_CHECKBOX,
    DESKPLAN_CTRL_RADIO,
    DESKPLAN_CTRL_TEXT,
    DESKPLAN_CTRL_KIND_COUNT
} deskplan_control_kind;

typedef enum deskplan_step_kind {
    DESKPLAN_STEP_OPEN = 0,
    DESKPLAN_STEP_CLICK,
    DESKPLAN_STEP_TYPE,
    DESKPLAN_STEP_SELECT,
    DESKPLAN_STEP_CHECK,
    DESKPLAN_STEP_UPLOAD,
    DESKPLAN_STEP_KEY,
    DESKPLAN_STEP_SCROLL,
    DESKPLAN_STEP_WAIT,
    DESKPLAN_STEP_KIND_COUNT
} deskplan_step_kind;

typedef enum deskplan_field_kind {
    DESKPLAN_FIELD_TITLE = 0,
    DESKPLAN_FIELD_SHORT_TEXT,
    DESKPLAN_FIELD_BODY_TEXT,
    DESKPLAN_FIELD_EVENT_DATE,
    DESKPLAN_FIELD_EVENT_TIME,
    DESKPLAN_FIELD_LINEUP,
    DESKPLAN_FIELD_DRESS_CODE,
    DESKPLAN_FIELD_TICKET_NOTE,
    DESKPLAN_FIELD_EVENT_URL,
    DESKPLAN_FIELD_KIND_COUNT
} deskplan_field_kind;

typedef enum deskplan_media_slot {
    DESKPLAN_MEDIA_IMAGE_1 = 0,
    DESKPLAN_MEDIA_IMAGE_2,
    DESKPLAN_MEDIA_IMAGE_3,
    DESKPLAN_MEDIA_IMAGE_4,
    DESKPLAN_MEDIA_SLOT_COUNT
} deskplan_media_slot;

typedef enum deskplan_key_kind {
    DESKPLAN_KEY_TAB = 0,
    DESKPLAN_KEY_SHIFT_TAB,
    DESKPLAN_KEY_ESCAPE,
    DESKPLAN_KEY_BACKSPACE,
    DESKPLAN_KEY_ARROW_DOWN,
    DESKPLAN_KEY_ARROW_UP,
    DESKPLAN_KEY_KIND_COUNT
} deskplan_key_kind;

typedef struct deskplan_error_t {
    deskplan_rc reason;
    uint32_t line;
    uint32_t column;
} deskplan_error_t;

typedef struct deskplan_host_t {
    char pattern[DESKPLAN_HOST_CAP];
    uint8_t len;
    uint8_t wildcard;
    uint8_t reserved[2];
} deskplan_host_t;

typedef struct deskplan_start_t {
    char host[DESKPLAN_HOST_CAP];
    char path[DESKPLAN_PATH_CAP];
    uint16_t path_len;
    uint8_t host_len;
    uint8_t scheme;
} deskplan_start_t;

typedef struct deskplan_signed_in_t {
    char text[DESKPLAN_TEXT_CAP];
    uint8_t kind;
    uint8_t text_len;
    uint8_t reserved[2];
} deskplan_signed_in_t;

typedef struct deskplan_control_t {
    char name[DESKPLAN_NAME_CAP];
    char text[DESKPLAN_TEXT_CAP];
    uint8_t name_len;
    uint8_t text_len;
    uint8_t kind;
    uint8_t reserved;
} deskplan_control_t;

typedef struct deskplan_forbidden_t {
    char text[DESKPLAN_TEXT_CAP];
    uint8_t text_len;
    uint8_t reserved[3];
} deskplan_forbidden_t;

typedef struct deskplan_screen_t {
    char name[DESKPLAN_NAME_CAP];
    char path[DESKPLAN_PATH_CAP];
    uint8_t controls[DESKPLAN_CONTROLS_MAX];
    uint16_t path_len;
    uint8_t name_len;
    uint8_t control_count;
} deskplan_screen_t;

typedef struct deskplan_step_t {
    uint32_t wait_ms;
    char text[DESKPLAN_TEXT_CAP];
    uint8_t kind;
    uint8_t target;
    uint8_t arg;
    uint8_t text_len;
} deskplan_step_t;

typedef struct deskplan_compare_t {
    uint8_t control_index;
    uint8_t field_kind;
} deskplan_compare_t;

typedef struct deskplan_money_t {
    char name[DESKPLAN_NAME_CAP];
    char text[DESKPLAN_TEXT_CAP];
    uint8_t present;
    uint8_t kind;
    uint8_t limit_approved;
    uint8_t name_len;
    uint8_t text_len;
    uint8_t reserved[3];
} deskplan_money_t;

typedef struct deskplan_gate_t {
    uint32_t wait_ms;
    uint8_t present;
    uint8_t control_index;
    uint8_t screen_index;
    uint8_t reserved;
} deskplan_gate_t;

typedef struct deskplan_readback_t {
    uint8_t screen_index;
    uint8_t control_index;
} deskplan_readback_t;

typedef struct deskplan_t {
    uint32_t format_ver;
    uint32_t total_wait_ms;
    char name[DESKPLAN_NAME_CAP];
    uint8_t name_len;
    uint8_t job;
    uint8_t host_count;
    uint8_t frame_host_count;
    uint8_t control_count;
    uint8_t forbidden_count;
    uint8_t screen_count;
    uint8_t step_count;
    uint8_t compare_count;
    uint8_t readback_count;
    deskplan_host_t hosts[DESKPLAN_HOSTS_MAX];
    deskplan_host_t frame_hosts[DESKPLAN_FRAME_HOSTS_MAX];
    deskplan_start_t start;
    deskplan_signed_in_t signed_in;
    deskplan_control_t controls[DESKPLAN_CONTROLS_MAX];
    deskplan_forbidden_t forbidden[DESKPLAN_FORBIDDEN_MAX];
    deskplan_screen_t screens[DESKPLAN_SCREENS_MAX];
    deskplan_step_t steps[DESKPLAN_STEPS_MAX];
    deskplan_compare_t compares[DESKPLAN_COMPARES_MAX];
    deskplan_money_t money;
    deskplan_gate_t gate;
    deskplan_readback_t readbacks[DESKPLAN_READBACKS_MAX];
} deskplan_t;

__attribute__((warn_unused_result)) deskplan_rc deskplan_parse(core_str_t text, deskplan_t *out, deskplan_error_t *err);
__attribute__((warn_unused_result)) deskplan_rc deskplan_write(const deskplan_t *plan, core_buf_t *out);

#endif
