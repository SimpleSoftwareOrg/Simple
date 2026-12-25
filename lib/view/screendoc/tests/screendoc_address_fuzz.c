#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/view/screendoc/tests/screendoc_address_kit.h"
#include "lib/view/screendoc/tests/screendoc_kit.h"

enum { ADDRESS_FUZZ_BYTES = 512 };

static char address_fuzz_text[ADDRESS_FUZZ_BYTES];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t length = size < ADDRESS_FUZZ_BYTES - 1 ? size : ADDRESS_FUZZ_BYTES - 1;
    if (length > 0) memcpy(address_fuzz_text, data, length);
    address_fuzz_text[length] = '\0';
    const char *said = screendoc_kit_source(&screendoc_kit_address_rules, address_fuzz_text);
    if (screendoc_kit_holds(said, "do not fit") || screendoc_kit_holds(said, "reasons differ")) abort();
    said = screendoc_kit_button(&screendoc_kit_address_rules, address_fuzz_text);
    if (screendoc_kit_holds(said, "do not fit") || screendoc_kit_holds(said, "reasons differ")) abort();
    return 0;
}
