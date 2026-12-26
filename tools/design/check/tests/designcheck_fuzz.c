#include <stdlib.h>

#include "tools/design/check/designcheck.h"

enum { FUZZ_NAME_BYTES = 16 };

static designcheck_state fuzz_state;
static char fuzz_out[65536];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void check_no_controls(core_str_t text) {
    for (size_t index = 0; index < text.len; index++) {
        unsigned char byte = (unsigned char)text.ptr[index];
        if (byte == '\n') continue;
        if (byte < 0x20u || byte == 0x7fu) abort();
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size > DESIGNCHECK_FILE_BYTES) size = DESIGNCHECK_FILE_BYTES;
    size_t name_bytes = size < FUZZ_NAME_BYTES ? size : FUZZ_NAME_BYTES;
    designcheck_input_file files[1] = {
        {{(const char *)data + size - name_bytes, name_bytes}, {(const char *)data, size}},
    };
    designcheck_reset(&fuzz_state);
    int code = designcheck_run(files, 1u, NULL, &fuzz_state);
    core_buf_t buf;
    if (!core_buf_init(&buf, fuzz_out, sizeof fuzz_out)) abort();
    if (code == 2) {
        if (designcheck_write_error(&fuzz_state, &buf)) check_no_controls(core_buf_str(&buf));
        return 0;
    }
    if (designcheck_write_plain(&fuzz_state, &buf)) check_no_controls(core_buf_str(&buf));
    (void)core_buf_init(&buf, fuzz_out, sizeof fuzz_out);
    if (designcheck_write_json(&fuzz_state, &buf)) check_no_controls(core_buf_str(&buf));
    (void)core_buf_init(&buf, fuzz_out, sizeof fuzz_out);
    if (designcheck_write_rules(&fuzz_state, &buf)) check_no_controls(core_buf_str(&buf));
    return 0;
}
