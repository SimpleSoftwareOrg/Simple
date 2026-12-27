#include <string.h>

#include "lib/rt/evrehearse/src/evrehearse_internal.h"

static bool version_record(unsigned char *place, const rawfile_record *made, uint16_t version) {
    uint32_t head_at = made->type == RAWFILE_RECEIVED ? RAWFILE_RECEIVED_HEAD_AT : RAWFILE_EVENT_HEAD_AT;
    memcpy(place, made->bytes, made->size);
    memcpy(place + head_at + offsetof(ev_head, reserved), &version, sizeof version);
    return rawfile_seal(place, made->size);
}

bool evrehearse_version(evrehearse *run, uint32_t bytes) {
    const unsigned char *tried = evrehearse_tried(run);
    rawfile_record made;
    uint32_t at_byte = 0;
    while (at_byte < bytes) {
        evrehearse_row *row;
        if (!rawfile_parse(tried + at_byte, bytes - at_byte, at_byte, &made)) return false;
        if (!version_record(evrehearse_made(run) + at_byte, &made, run->step.place.version)) return false;
        row = evrehearse_at(run, run->step.place.system, made.head.kind);
        if (row != NULL) row->made++;
        at_byte += made.size;
    }
    run->step.made_bytes = bytes;
    return true;
}
