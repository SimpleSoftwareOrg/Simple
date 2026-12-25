#include <string.h>

#include "systems/factory_faults/fault/catalog/fault_sound.h"
#include "systems/factory_faults/fault/catalog/src/fault_rules.h"

static bool texts_fit(const fault_excuse_wanted *wanted, core_str_t tail) {
    const core_str_t name = {tail.ptr, wanted->name_bytes};
    uint64_t kind = 0;
    if (wanted->reason_bytes == 0 || tail.len != (size_t)wanted->name_bytes + wanted->reason_bytes) return false;
    if (wanted->reason_seal == 0 && wanted->reason_bytes > FAULT_REASON_MOST) return false;
    return name.len == 0 || fault_kind_number(name, &kind);
}

bool fault_excuse_wanted_holds(const unsigned char *payload, core_str_t tail) {
    fault_excuse_wanted wanted;
    memcpy(&wanted, payload, sizeof wanted);
    const fault_teller teller = {.run = wanted.run, .person = wanted.person, .said_by = wanted.said_by};
    if (!fault_key_whole(&wanted.item) || !texts_fit(&wanted, tail) || !fault_teller_named(&teller)) return false;
    return (wanted.reason_seal == 0 || wanted.person != 0) && fault_end_fits(wanted.asks, wanted.until_us);
}

bool fault_control_wanted_holds(const unsigned char *payload, core_str_t tail) {
    fault_control_wanted wanted;
    memcpy(&wanted, payload, sizeof wanted);
    if (!fault_key_whole(&wanted.item) || !fault_digest_set(wanted.words_hash) || tail.len != wanted.name_bytes) return false;
    if (wanted.kind == 0) return tail.len == 0 && wanted.what == FAULT_WANTS_KIND;
    return fault_kind_named(wanted.kind, tail) && (wanted.what == FAULT_WANTS_KIND || wanted.what == FAULT_WANTS_GUARD);
}

bool fault_sweep_wanted_holds(const unsigned char *payload, core_str_t tail) {
    fault_sweep_wanted wanted;
    memcpy(&wanted, payload, sizeof wanted);
    if (!fault_key_whole(&wanted.item) || !fault_digest_set(wanted.words_hash)) return false;
    return tail.len == wanted.name_bytes && fault_kind_named(wanted.kind, tail);
}
