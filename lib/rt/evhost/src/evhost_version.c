#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/rt/evhost/src/evhost_internal.h"

_Static_assert(EVHOST_VERSION_BYTES == EV_RECORD_EVENT_OVERHEAD + sizeof(ev_version), "one rt.version record");
_Static_assert(sizeof(((evhost_code *)0)->digest) == sizeof(((ev_version *)0)->digest), "one digest");

bool evhost_codes_hold(const evhost_config *config) {
    if (config->codes == NULL) return config->code_count == 0;
    if (config->code_count != config->application->system_count) return false;
    for (uint16_t system = 0; system < config->code_count; system++) {
        uint16_t form = config->codes[system].form;
        if (form != EV_VERSION_PROGRAM && form != EV_VERSION_SHARED_OBJECT) return false;
    }
    return true;
}

void evhost_version_note(evhost *host, const rawfile_record *record) {
    if (record->head.kind != EV_KIND_VERSION) return;
    memcpy(&host->versions[record->system - 1u], record->payload, sizeof host->versions[0]);
}

static bool same_code(const ev_version *last, const evhost_code *code) {
    return last->index != 0 && memcmp(last->digest, code->digest, sizeof last->digest) == 0;
}

evhost_rc evhost_version_step(evhost_group *group, uint16_t system) {
    evhost *host = group->host;
    ev_version *last = &host->versions[system];
    const evhost_code *code;
    _Alignas(EVHOST_ALIGN) unsigned char payload[sizeof *last];
    ev_bytes bytes = {.bytes = payload, .len = sizeof payload, .reserved = 0};
    if (host->config.codes == NULL) {
        memset(last, 0, sizeof *last);
        return EVHOST_OK;
    }
    code = &host->config.codes[system];
    if (same_code(last, code)) return EVHOST_OK;
    memcpy(last->digest, code->digest, sizeof last->digest);
    if (last->index == EV_VERSION_LAST) last->index = 0;
    last->index++;
    last->form = code->form;
    memset(last->reserved, 0, sizeof last->reserved);
    memcpy(payload, last, sizeof payload);
    return evhost_start_step(group, system, EV_KIND_VERSION, bytes);
}

static uint32_t stamp_record(unsigned char *place, uint32_t left, uint64_t offset, uint16_t number) {
    rawfile_record record;
    uint32_t head_at = RAWFILE_EVENT_HEAD_AT;
    if (!rawfile_parse(place, left, offset, &record)) return 0;
    if (record.head.kind == EV_KIND_VERSION) return record.size;
    if (record.type == RAWFILE_RECEIVED) head_at = RAWFILE_RECEIVED_HEAD_AT;
    memcpy(place + head_at + offsetof(ev_head, reserved), &number, sizeof number);
    return rawfile_seal(place, record.size) ? record.size : 0;
}

bool evhost_version_stamp(evhost_group *group, const evstep_input *input, uint32_t from) {
    uint16_t number = group->host->versions[input->system].index;
    uint32_t position = from;
    if (number == 0) return true;
    while (position < group->area.used) {
        uint32_t left = group->area.used - position;
        uint32_t size = stamp_record(group->area.bytes + position, left, group->base + position, number);
        if (size == 0) return false;
        position += size;
    }
    return true;
}
