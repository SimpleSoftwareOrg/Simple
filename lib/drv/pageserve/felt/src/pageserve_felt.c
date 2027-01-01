#include "lib/base/core/narrow.h"
#include "lib/drv/pageserve/felt/pageserve_felt.h"

#include <stdbool.h>
#include <string.h>

enum {
    FELT_NUMBER = 0,
    FELT_NUMBER_NEXT,
    FELT_REACTED,
    FELT_SENT,
    FELT_ANSWERED,
    FELT_SENT_NEXT,
    FELT_ANSWERED_NEXT,
    FELT_DRAWN,
    FELT_END,
    FELT_KIND,
    FELT_MISSED,
    FELT_FIELDS,
    FELT_DECIMAL = 10,
    FELT_MISSED_MOST = 1000000
};

static const uint64_t FELT_NUMBER_MOST = UINT64_C(9007199254740991);

static uint64_t most_of(uint32_t field) {
    if (field <= FELT_NUMBER_NEXT) return FELT_NUMBER_MOST;
    if (field == FELT_END) return TIMETAP_ENDS - 1;
    if (field == FELT_KIND) return TIMETAP_KINDS - 1;
    return field == FELT_MISSED ? FELT_MISSED_MOST : PAGESERVE_FELT_LONGEST_MS;
}

static bool number_read(webhead_bytes *rest, uint64_t most, uint64_t *number) {
    uint64_t total = 0;
    size_t signs = 0;
    while (signs < rest->len && rest->bytes[signs] >= '0' && rest->bytes[signs] <= '9') {
        total = total * FELT_DECIMAL + rest->bytes[signs] - '0';
        if (total > most) return false;
        signs++;
    }
    if (signs == 0 || (signs > 1 && rest->bytes[0] == '0')) return false;
    *rest = (webhead_bytes){.bytes = rest->bytes + signs, .len = rest->len - signs};
    *number = total;
    return true;
}

static bool sign_read(webhead_bytes *rest, unsigned char sign) {
    if (rest->len == 0 || rest->bytes[0] != sign) return false;
    *rest = (webhead_bytes){.bytes = rest->bytes + 1u, .len = rest->len - 1u};
    return true;
}

static timetap tap_of(const uint64_t *fields) {
    return (timetap){
        .kind = core_at_most_u8(fields[FELT_KIND], TIMETAP_KINDS - 1),
        .ended = core_at_most_u8(fields[FELT_END], TIMETAP_ENDS - 1),
        .numbers = {(int64_t)fields[FELT_NUMBER], (int64_t)fields[FELT_NUMBER_NEXT]},
        .reacted_ms = core_at_most_u32(fields[FELT_REACTED], PAGESERVE_FELT_LONGEST_MS),
        .sent_ms = {core_at_most_u32(fields[FELT_SENT], PAGESERVE_FELT_LONGEST_MS),
                    core_at_most_u32(fields[FELT_SENT_NEXT], PAGESERVE_FELT_LONGEST_MS)},
        .answered_ms = {core_at_most_u32(fields[FELT_ANSWERED], PAGESERVE_FELT_LONGEST_MS),
                        core_at_most_u32(fields[FELT_ANSWERED_NEXT], PAGESERVE_FELT_LONGEST_MS)},
        .drawn_ms = core_at_most_u32(fields[FELT_DRAWN], PAGESERVE_FELT_LONGEST_MS),
        .missed = core_at_most_u32(fields[FELT_MISSED], FELT_MISSED_MOST),
    };
}

static bool tap_read(webhead_bytes *rest, timetap *tap) {
    uint64_t fields[FELT_FIELDS] = {0};
    for (uint32_t field = 0; field < FELT_FIELDS; field++) {
        if (field > 0 && !sign_read(rest, '.')) return false;
        if (!number_read(rest, most_of(field), &fields[field])) return false;
    }
    if (fields[FELT_END] == 0 || fields[FELT_KIND] == 0) return false;
    *tap = tap_of(fields);
    return true;
}

static bool all_read(webhead_bytes rest, pageserve_felt *felt) {
    while (felt->count < PAGESERVE_FELT_TAPS) {
        if (!tap_read(&rest, &felt->taps[felt->count])) return false;
        felt->count++;
        if (rest.len == 0) return true;
        if (!sign_read(&rest, ',')) return false;
    }
    return false;
}

void pageserve_felt_read(webhead_bytes value, pageserve_felt *felt) {
    memset(felt, 0, sizeof *felt);
    if (value.len == 0 || !all_read(value, felt)) felt->count = 0;
}

static bool links_read(webhead_bytes *rest, timetap *tap) {
    for (uint32_t link = 0; link < TIMETAP_LINKS; link++) {
        uint64_t number = 0;
        if (link > 0 && !sign_read(rest, '.')) return false;
        if (!number_read(rest, PAGESERVE_FELT_LONGEST_MS, &number)) return false;
        tap->links_ms[link] = core_at_most_u32(number, PAGESERVE_FELT_LONGEST_MS);
    }
    return true;
}

static bool all_links_read(webhead_bytes rest, pageserve_felt *felt) {
    for (uint32_t index = 0; index < felt->count; index++) {
        if (index > 0 && !sign_read(&rest, ',')) return false;
        if (!links_read(&rest, &felt->taps[index])) return false;
    }
    return rest.len == 0;
}

void pageserve_felt_links(webhead_bytes value, pageserve_felt *felt) {
    if (all_links_read(value, felt)) return;
    for (uint32_t index = 0; index < felt->count; index++) memset(felt->taps[index].links_ms, 0, sizeof felt->taps[index].links_ms);
}
