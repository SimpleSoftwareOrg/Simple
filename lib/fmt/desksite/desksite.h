#ifndef LIB_FMT_DESKSITE_DESKSITE_H
#define LIB_FMT_DESKSITE_DESKSITE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lib/base/core/str.h"
#include "lib/fmt/deskplan/deskplan.h"

enum {
    DESKSITE_FORMAT_VER = 1,
    DESKSITE_FILE_MAX = 32768,
    DESKSITE_LINE_MAX = 512,
    DESKSITE_HOSTS_MAX = 64,
    DESKSITE_REFUSED_MAX = 64,
    DESKSITE_PATHS_MAX = 64,
    DESKSITE_NEVER_MAX = 32,
    DESKSITE_FORBIDDEN_MAX = 16,
    DESKSITE_UNTARGETED_MAX = 16,
    DESKSITE_FORMS_MAX = 16,
    DESKSITE_NAME_MIN = 3,
    DESKSITE_NAME_MAX = 32,
    DESKSITE_NAME_CAP = 33,
    DESKSITE_HOST_MAX = 128,
    DESKSITE_HOST_CAP = 129,
    DESKSITE_PATH_MAX = 256,
    DESKSITE_PATH_CAP = 257,
    DESKSITE_TEXT_MAX = 128,
    DESKSITE_TEXT_CAP = 129
};

typedef enum desksite_rc {
    DESKSITE_OK = 0,
    DESKSITE_BAD_ARG,
    DESKSITE_BAD_SIZE,
    DESKSITE_BAD_SYNTAX,
    DESKSITE_BAD_ORDER,
    DESKSITE_BAD_VERSION,
    DESKSITE_BAD_NAME,
    DESKSITE_BAD_HOST,
    DESKSITE_BAD_USE,
    DESKSITE_BAD_REASON,
    DESKSITE_BAD_PATH,
    DESKSITE_BAD_FOCUS,
    DESKSITE_TOO_MANY,
    DESKSITE_DUPLICATE,
    DESKSITE_CONFLICT,
    DESKSITE_INCOMPLETE,
    DESKSITE_PLAN_HOST,
    DESKSITE_PLAN_START,
    DESKSITE_PLAN_PATH,
    DESKSITE_PLAN_FORBIDDEN,
    DESKSITE_PLAN_FORM
} desksite_rc;

typedef enum desksite_use {
    DESKSITE_USE_SITE = 0,
    DESKSITE_USE_STYLE,
    DESKSITE_USE_SCRIPT,
    DESKSITE_USE_FONT,
    DESKSITE_USE_PICTURE,
    DESKSITE_USE_DATA,
    DESKSITE_USE_COUNT
} desksite_use;

typedef enum desksite_focus {
    DESKSITE_FOCUS_UNKNOWN = 0,
    DESKSITE_FOCUS_STAYS,
    DESKSITE_FOCUS_MOVES,
    DESKSITE_FOCUS_COUNT
} desksite_focus;

typedef enum desksite_path_verdict {
    DESKSITE_PATH_ALLOWED = 0,
    DESKSITE_PATH_NOT_NORMAL,
    DESKSITE_PATH_NOT_LISTED,
    DESKSITE_PATH_NEVER
} desksite_path_verdict;

typedef struct desksite_error_t {
    desksite_rc reason;
    uint32_t line;
} desksite_error_t;

typedef struct desksite_finding_t {
    desksite_rc reason;
    uint32_t place;
} desksite_finding_t;

typedef struct desksite_host_t {
    char name[DESKSITE_HOST_CAP];
    size_t len;
    size_t use;
} desksite_host_t;

typedef struct desksite_path_t {
    char text[DESKSITE_PATH_CAP];
    size_t focus;
    size_t len;
} desksite_path_t;

typedef struct desksite_text_t {
    char text[DESKSITE_TEXT_CAP];
    size_t len;
} desksite_text_t;

typedef struct desksite_t {
    uint32_t format_ver;
    uint32_t host_count;
    uint32_t refused_count;
    uint32_t path_count;
    uint32_t never_count;
    uint32_t forbidden_count;
    uint32_t untargeted_count;
    uint32_t form_count;
    size_t name_len;
    char name[DESKSITE_NAME_CAP];
    desksite_host_t hosts[DESKSITE_HOSTS_MAX];
    desksite_host_t refused[DESKSITE_REFUSED_MAX];
    desksite_path_t paths[DESKSITE_PATHS_MAX];
    desksite_path_t never[DESKSITE_NEVER_MAX];
    desksite_text_t forbidden[DESKSITE_FORBIDDEN_MAX];
    desksite_text_t untargeted[DESKSITE_UNTARGETED_MAX];
    desksite_path_t forms[DESKSITE_FORMS_MAX];
} desksite_t;

__attribute__((warn_unused_result)) desksite_rc desksite_parse(core_str_t text, desksite_t *out, desksite_error_t *err);
__attribute__((warn_unused_result)) desksite_path_verdict desksite_judge_path(const desksite_t *site, core_str_t path);
__attribute__((warn_unused_result)) bool desksite_lists_host(const desksite_t *site, core_str_t host);
__attribute__((warn_unused_result)) desksite_rc desksite_check_plan(const desksite_t *site, const deskplan_t *plan, desksite_finding_t *finding);

#endif
