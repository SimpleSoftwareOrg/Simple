#include <stdlib.h>

#include "tools/design/stub/designstub.h"

static designstub_state fuzz_state;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static bool starts_lock(core_str_t line) {
    return core_str_starts_with(line, core_str_from_cstr("lock ")) ||
           core_str_starts_with(line, core_str_from_cstr("range field ")) ||
           core_str_starts_with(line, core_str_from_cstr("range record ")) ||
           core_str_starts_with(line, core_str_from_cstr("head "));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size > DESIGNCHECK_FILE_BYTES) size = DESIGNCHECK_FILE_BYTES;
    designcheck_input_file files[1] = {
        {core_str_from_cstr("fuzz.design"), {(const char *)data, size}},
    };
    int code = designstub_build_inputs(files, 1u, NULL, &fuzz_state);
    if (code != 0) return 0;
    for (uint32_t index = 0; index < fuzz_state.file_count; index++) {
        core_str_t path = core_str_from_cstr(fuzz_state.files[index].path);
        if (!designstub_rel_path_valid(path)) abort();
        core_str_t rest = designstub_file_text(&fuzz_state, index);
        core_str_t line = {NULL, 0u};
        while (rest.len > 0u) {
            (void)core_str_split_once(rest, core_str_from_cstr("\n"), &line, &rest);
            if (starts_lock(line)) abort();
        }
    }
    return 0;
}
