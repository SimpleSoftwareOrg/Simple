#include <stdbool.h>
#include <stddef.h>
#include <string.h>

#include "systems/outside/shared/outside_steady/outside_steady.h"
#include "systems/outside/shared/outside_steady/src/outside_steady_internal.h"

static const char LIST_END[] = "]}}";

static bool ends_as_list(const steady_reader *reader) {
    size_t len = sizeof LIST_END - 1u;
    return reader->len - reader->place >= len && memcmp(&reader->bytes[reader->len - len], LIST_END, len) == 0;
}

size_t outside_steady_icash(unsigned char *bytes, size_t len) {
    steady_reader reader = {.bytes = bytes, .len = len, .place = 0, .broken = bytes == NULL};
    steady_span nonce;
    steady_text(&reader, "{\"nonce\":\"");
    nonce = steady_digits(&reader);
    steady_text(&reader, "\",\"status\":1,\"data\":{\"TotalRecords\":");
    (void)steady_digits(&reader);
    steady_text(&reader, ",\"Data\":[");
    if (reader.broken || !ends_as_list(&reader)) return len;
    return steady_zero(bytes, len, nonce);
}
