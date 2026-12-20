#include <stddef.h>
#include <stdint.h>

#include "lib/fmt/qmp/qmp.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static qmp_codec_scratch work;
static qmp_message parsed;

static void check_bounded_field(const char *buf, uint32_t len, uint32_t cap) {
    if (len >= cap || buf[len] != '\0') {
        __builtin_trap();
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_str_t input = {(const char *)data, size};
    qmp_codec_rc status = qmp_parse_line(&work, input, &parsed);
    if (status == QMP_CODEC_OK) {
        if (parsed.kind == QMP_MSG_ERROR) {
            check_bounded_field(parsed.error.error_class, parsed.error.class_len, QMP_CLASS_CAP);
            check_bounded_field(parsed.error.desc, parsed.error.desc_len, QMP_DESC_CAP);
        } else if (parsed.kind == QMP_MSG_EVENT) {
            check_bounded_field(parsed.event.name, parsed.event.name_len, QMP_EVENT_CAP);
            if (parsed.event.stamp.present && parsed.event.stamp.microseconds > QMP_MICROSEC_MAX) {
                __builtin_trap();
            }
        } else if (parsed.kind != QMP_MSG_GREETING && parsed.kind != QMP_MSG_RETURN) {
            __builtin_trap();
        }
    } else if (parsed.kind != QMP_MSG_NONE) {
        __builtin_trap();
    }
    return 0;
}
