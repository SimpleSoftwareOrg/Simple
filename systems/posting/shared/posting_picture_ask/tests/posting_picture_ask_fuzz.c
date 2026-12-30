#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/posting/shared/posting_picture_ask/posting_picture_ask.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static posting_picture_place ask_fuzz_place;

static void ask_fuzz_require(bool holds) {
    if (!holds) abort();
}

static void ask_fuzz_tail_kept(size_t from) {
    for (size_t index = from; index < sizeof ask_fuzz_place.path; index++) ask_fuzz_require(ask_fuzz_place.path[index] == '~');
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_str_t url = {(const char *)data, size};
    bool placed;
    memset(ask_fuzz_place.path, '~', sizeof ask_fuzz_place.path);
    ask_fuzz_place.path_bytes = 0u;
    placed = posting_picture_ask_place(url, size, &ask_fuzz_place);
    if (!placed) {
        ask_fuzz_tail_kept(0u);
        return 0;
    }
    ask_fuzz_require(ask_fuzz_place.path_bytes > 0u && ask_fuzz_place.path_bytes <= POSTING_PICTURE_ASK_PATH_MAX);
    ask_fuzz_require(ask_fuzz_place.path[0] == '/');
    ask_fuzz_require(ask_fuzz_place.host.len > 0u && ask_fuzz_place.host.len <= POSTING_PICTURE_ASK_HOST_MAX);
    ask_fuzz_tail_kept(ask_fuzz_place.path_bytes);
    return 0;
}
