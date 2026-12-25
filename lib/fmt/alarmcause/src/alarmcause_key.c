#include "lib/fmt/alarmcause/alarmcause.h"

enum {
    ALARMCAUSE_NAME_ROOM = ALARMLINE_NAME_MOST + 1 + ALARMLINE_SUBJECT_MOST + 1
};

typedef struct alarmcause_kind_row {
    const char *kind;
    alarmcause_action action;
} alarmcause_kind_row;

static const alarmcause_kind_row alarmcause_kinds[] = {
    {"errors", ALARMCAUSE_WORK},
    {"slow", ALARMCAUSE_WORK},
    {"ghosttaps", ALARMCAUSE_WORK},
    {"stalled", ALARMCAUSE_WORK},
    {"diskwrites", ALARMCAUSE_WORK},
    {"filegrowth", ALARMCAUSE_WORK},
    {"sampler", ALARMCAUSE_WORK},
    {"brokenquestion", ALARMCAUSE_WORK},
    {"silent", ALARMCAUSE_NOTICE_ONLY},
    {"lakesize", ALARMCAUSE_NOTICE_ONLY},
    {"folder", ALARMCAUSE_NOTICE_ONLY},
    {"unusedrule", ALARMCAUSE_NOTICE_ONLY},
};

bool alarmcause_key(core_str_t kind, core_str_t subject, uint64_t *key) {
    char room[ALARMCAUSE_NAME_ROOM];
    uint8_t check[ALARMLINE_CAUSE_BYTES];
    core_buf_t into;
    if (key == NULL) return false;
    *key = 0u;
    if (!alarmline_cause(kind, subject, check)) return false;
    if (!core_buf_init(&into, room, sizeof room)) return false;
    core_buf_put_str(&into, kind);
    core_buf_put_char(&into, '\t');
    core_buf_put_str(&into, subject);
    if (core_buf_overflow(&into)) return false;
    return nameno_cause(core_buf_str(&into), key);
}

alarmcause_action alarmcause_action_of(core_str_t kind) {
    size_t count = sizeof alarmcause_kinds / sizeof alarmcause_kinds[0];
    if (kind.ptr == NULL || kind.len == 0u) return ALARMCAUSE_NOTICE_ONLY;
    for (size_t index = 0; index < count; index++) {
        if (core_str_eq(kind, core_str_from_cstr(alarmcause_kinds[index].kind))) {
            return alarmcause_kinds[index].action;
        }
    }
    return ALARMCAUSE_NOTICE_ONLY;
}
