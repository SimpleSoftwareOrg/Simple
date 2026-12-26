#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/fmt/alarmline/src/alarmline_rules.h"
#include "lib/fmt/sha256/sha256.h"

enum { CAUSE_ROOM = ALARMLINE_NAME_MOST + 1 + ALARMLINE_SUBJECT_MOST + 1 };

bool alarmline_cause(core_str_t kind, core_str_t subject, uint8_t cause[ALARMLINE_CAUSE_BYTES]) {
    char room[CAUSE_ROOM];
    uint8_t digest[SHA256_BYTES];
    core_buf_t into;
    if (cause == NULL || !alarmline_name_ok(kind)) return false;
    if (!alarmline_text_ok(subject, 1u, ALARMLINE_SUBJECT_MOST)) return false;
    if (!core_buf_init(&into, room, sizeof room)) return false;
    core_buf_put_str(&into, kind);
    core_buf_put_char(&into, '\t');
    core_buf_put_str(&into, subject);
    if (!sha256_of(room, core_buf_len(&into), digest)) return false;
    memcpy(cause, digest, ALARMLINE_CAUSE_BYTES);
    return true;
}
