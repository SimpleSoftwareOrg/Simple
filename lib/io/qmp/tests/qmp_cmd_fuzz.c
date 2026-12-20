#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include "lib/io/qmp/qmp_io.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void qmp_cmd_require(bool holds) {
    if (!holds) {
        abort();
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    static qmp_codec_scratch scratch;
    qmp_message msg;
    qmp_msg_id msg_id;
    core_str_t line = {(const char *)data, size};
    qmp_codec_rc status = qmp_parse_line_id(&scratch, line, &msg, &msg_id);
    if (status != QMP_CODEC_OK) {
        qmp_cmd_require(msg.kind == QMP_MSG_NONE);
        qmp_cmd_require(!msg_id.present);
        qmp_cmd_require(msg_id.value == 0u);
    } else {
        qmp_cmd_require(msg.kind >= QMP_MSG_GREETING && msg.kind <= QMP_MSG_EVENT);
        if (!msg_id.present) {
            qmp_cmd_require(msg_id.value == 0u);
        }
    }
    return 0;
}
