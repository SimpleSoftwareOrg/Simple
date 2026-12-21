#include <stddef.h>
#include <stdint.h>

#include "apps/desk/ctl_status/desk_ctl_status.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_str_t text = {(const char *)data, size};
    uint64_t packets = 0u;
    uint64_t bytes = 0u;
    (void)desk_ctl_parse_net_counter(text, &packets, &bytes);
    return 0;
}
