#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "apps/fleet/list/fleetlist.h"
#include "systems/fleet/work/catalog/work_catalog.h"

enum { FUZZ_KINDS = 14, FUZZ_LEAST = 9 };

int LLVMFuzzerTestOneInput(const uint8_t *bytes, size_t size);

static bool is_one_line(const char *line) {
    size_t words = strspn(line, "abcdefghijklmnopqrstuvwxyz0123456789_=- ");
    return line[0] == '\0' || (words > 0 && strcmp(line + words, "\n") == 0);
}

int LLVMFuzzerTestOneInput(const uint8_t *bytes, size_t size) {
    char line[FLEETLIST_LINE_BYTES];
    ev_head head = {0};
    if (size < FUZZ_LEAST || size > UINT16_MAX) return 0;
    memcpy(&head.seq, bytes + 1, sizeof head.seq);
    head.kind = bytes[0] % FUZZ_KINDS;
    if (head.kind > EV_KIND_STARTED) head.kind = (uint16_t)(head.kind - EV_KIND_STARTED - 1 + WORK_REPORT);
    head.len = (uint32_t)(size - FUZZ_LEAST);
    if (!fleetlist_line(&head, bytes + FUZZ_LEAST, line)) return 0;
    if (!is_one_line(line)) abort();
    return 0;
}
