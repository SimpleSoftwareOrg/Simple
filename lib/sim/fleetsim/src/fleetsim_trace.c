#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/sim/fleetsim/src/fleetsim_internal.h"

enum { MIX_SHIFT = 32 };

static const uint64_t MIX_FACTOR = 0x9E3779B97F4A7C15u;

static uint64_t mix(uint64_t sum, uint64_t word) {
    const uint64_t mixed = (sum ^ word) * MIX_FACTOR;
    return mixed ^ mixed >> MIX_SHIFT;
}

static uint64_t mix_bytes(uint64_t sum, const unsigned char *bytes, uint32_t len) {
    for (uint32_t offset = 0; offset < len; offset += sizeof(uint64_t)) {
        const uint32_t left = len - offset;
        uint64_t word = 0;
        memcpy(&word, bytes + offset, left < sizeof word ? left : sizeof word);
        sum = mix(sum, word);
    }
    return sum;
}

void fleetsim_tell(fleetsim *fleet, const fleetsim_note *note) {
    const fleetsim_caller *caller = &fleet->setup.caller;
    fleetsim_note told = *note;
    const uint64_t words[] = {fleet->world_ms, note->number, note->len, note->host, note->kind, (uint64_t)note->what, note->again};
    told.world_ms = fleet->world_ms;
    for (size_t index = 0; index < sizeof words / sizeof words[0]; index++) fleet->trace = mix(fleet->trace, words[index]);
    fleet->trace = mix_bytes(fleet->trace, note->bytes, note->len);
    if (caller->watch != NULL) caller->watch(caller->context, &told);
}
