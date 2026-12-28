#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/view/pageswitch/pageswitch.h"

enum { PAGESWITCH_FUZZ_BYTES = 4096, PAGESWITCH_FUZZ_NAMES = 3 };

static const char *const pageswitch_fuzz_names[PAGESWITCH_FUZZ_NAMES] = {"knowhow", "posting", "notifications"};
static char pageswitch_fuzz_room[PAGESWITCH_FUZZ_BYTES];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void pageswitch_fuzz_require(bool holds) {
    if (!holds) abort();
}

static void pageswitch_fuzz_known(core_str_t line, const pageswitch_result *strict) {
    pageswitch_result known;
    bool understood = pageswitch_read_known(line, pageswitch_fuzz_names, PAGESWITCH_FUZZ_NAMES, &known);
    pageswitch_fuzz_require(understood == strict->understood && known.understood == understood);
    pageswitch_fuzz_require((known.bits & ~UINT64_C(7)) == 0 && (known.bits & strict->bits) == strict->bits);
    pageswitch_fuzz_require(known.bad_len == strict->bad_len && memcmp(known.bad, strict->bad, sizeof known.bad) == 0);
    pageswitch_fuzz_require(!understood || known.bits == strict->bits);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t len = size < PAGESWITCH_FUZZ_BYTES ? size : PAGESWITCH_FUZZ_BYTES;
    pageswitch_result result;
    bool understood;
    if (len > 0) memcpy(pageswitch_fuzz_room, data, len);
    understood = pageswitch_read((core_str_t){pageswitch_fuzz_room, len}, pageswitch_fuzz_names, PAGESWITCH_FUZZ_NAMES, &result);
    pageswitch_fuzz_require(understood == result.understood);
    pageswitch_fuzz_known((core_str_t){pageswitch_fuzz_room, len}, &result);
    if (understood) {
        pageswitch_fuzz_require((result.bits & ~UINT64_C(7)) == 0);
        pageswitch_fuzz_require(result.bad_len == 0 && result.bad[0] == '\0');
        return 0;
    }
    pageswitch_fuzz_require(result.bits == 0 && result.bad_len <= PAGESWITCH_BAD_BYTES);
    pageswitch_fuzz_require(result.bad[result.bad_len] == '\0');
    for (uint8_t index = 0; index < result.bad_len; index++) {
        unsigned char sign = (unsigned char)result.bad[index];
        pageswitch_fuzz_require(sign >= 0x20u && sign <= 0x7eu);
    }
    return 0;
}
