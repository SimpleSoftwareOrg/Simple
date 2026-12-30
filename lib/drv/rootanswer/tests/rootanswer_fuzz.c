#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/drv/rootanswer/rootanswer.h"

int LLVMFuzzerTestOneInput(const uint8_t *bytes, size_t size) {
    static char text[ROOTANSWER_TEXT_BYTES];
    static rootanswer answer;
    static rootanswer again;
    core_buf_t line;
    if (!rootanswer_read((core_str_t){(const char *)bytes, size}, &answer)) return 0;
    if (!core_buf_init(&line, text, sizeof text)) abort();
    rootanswer_write(&answer, &line);
    if (!rootanswer_read(core_buf_str(&line), &again) || memcmp(&answer, &again, sizeof answer) != 0) abort();
    return 0;
}
