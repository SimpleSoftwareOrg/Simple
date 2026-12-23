#include <string.h>

#include "lib/base/core/parse.h"
#include "lib/fmt/tlshello/src/tlshello_internal.h"

static tlshello_result tlshello_refuse_facts(tlshello_facts *facts, tlshello_why why) {
    memset(facts, 0, sizeof *facts);
    facts->why = (uint32_t)why & UINT8_MAX;
    return TLSHELLO_REFUSED;
}

static tlshello_result tlshello_read_checked(const unsigned char *bytes, size_t len, tlshello_facts *facts) {
    tlshello_scan scan;
    tlshello_result scan_res;
    tlshello_why body_why;
    memset(&scan, 0, sizeof scan);
    scan_res = tlshello_scan_records(bytes, len, &scan);
    if (scan_res == TLSHELLO_REFUSED) {
        return tlshello_refuse_facts(facts, scan.why);
    }
    if (scan_res != TLSHELLO_READY) {
        return TLSHELLO_MORE;
    }
    body_why = tlshello_parse_body(bytes, &scan, facts);
    if (body_why != TLSHELLO_WHY_NONE) {
        return tlshello_refuse_facts(facts, body_why);
    }
    facts->used = scan.used & UINT32_MAX;
    return TLSHELLO_READY;
}

tlshello_result tlshello_read(const unsigned char *bytes, size_t len, tlshello_facts *facts) {
    if (facts == NULL) {
        return TLSHELLO_REFUSED;
    }
    memset(facts, 0, sizeof *facts);
    if (bytes == NULL) {
        return tlshello_refuse_facts(facts, TLSHELLO_WHY_BROKEN);
    }
    return tlshello_read_checked(bytes, len, facts);
}

bool tlshello_asks(const tlshello_facts *facts, core_str_t host) {
    size_t idx;
    if (facts == NULL || facts->why != 0u) {
        return false;
    }
    if (facts->name_len == 0u || facts->name_len > TLSHELLO_NAME_MAX) {
        return false;
    }
    if (facts->name[facts->name_len] != '\0' || host.ptr == NULL || host.len != (size_t)facts->name_len) {
        return false;
    }
    for (idx = 0u; idx < host.len; idx++) {
        if (core_ascii_lower(facts->name[idx]) != core_ascii_lower(host.ptr[idx])) {
            return false;
        }
    }
    return true;
}
