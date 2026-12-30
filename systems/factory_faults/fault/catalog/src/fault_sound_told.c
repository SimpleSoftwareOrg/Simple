#include <string.h>

#include "systems/factory_faults/fault/catalog/fault_sound.h"
#include "systems/factory_faults/fault/catalog/src/fault_rules.h"

static bool tree_fits(const fault_kinded *kinded) {
    uint32_t rest = 0;
    if (fault_digest_set(kinded->tree) != (kinded->tree_form != FAULT_TREE_NOT_FOUND)) return false;
    for (size_t place = FAULT_TREE_SHORT_BYTES; place < FAULT_DIGEST_BYTES; place++) rest |= kinded->tree[place];
    return kinded->tree_form != FAULT_TREE_GIT_SHORT || rest == 0;
}

bool fault_kinded_holds(const unsigned char *payload, core_str_t tail) {
    fault_kinded kinded;
    memcpy(&kinded, payload, sizeof kinded);
    const fault_teller teller = {.run = kinded.run, .person = kinded.person, .said_by = kinded.said_by};
    if (kinded.written_by == 0 || (kinded.writer != 0) != (kinded.written_by == FAULT_WRITTEN_BY_RUN)) return false;
    return tail.len == kinded.name_bytes && fault_kind_named(kinded.kind, tail) && tree_fits(&kinded) && fault_teller_named(&teller);
}

static bool check_named(uint64_t check, core_str_t name) {
    uint64_t number = 0;
    if (name.len == 0) return check == 0;
    return fault_check_number(name, &number) && number == check;
}

bool fault_answered_holds(const unsigned char *payload, core_str_t tail) {
    fault_answered answered;
    memcpy(&answered, payload, sizeof answered);
    const fault_teller teller = {.run = answered.run, .person = answered.person, .said_by = answered.said_by};
    if (!fault_key_whole(&answered.item) || tail.len != answered.check_name_bytes || !check_named(answered.check, tail)) return false;
    if (!fault_guard_named(answered.answer, answered.check) || !fault_sight_fits(answered.answer, answered.sees)) return false;
    return fault_teller_named(&teller);
}

static bool parts_fit(const fault_proven *proven) {
    uint32_t missing = proven->parts_wanted & ~(uint32_t)proven->parts_held;
    bool quiet = (proven->parts_held & FAULT_PART_QUIET_ON_GOOD) != 0;
    bool steady = (proven->parts_held & FAULT_PART_SAME_EACH_TIME) != 0;
    if (proven->parts_wanted == 0 || proven->parts_wanted > FAULT_PARTS_KNOWN || missing != 0) return false;
    if (quiet && (proven->good < proven->good_wanted || proven->good_wanted < FAULT_GOOD_LEAST)) return false;
    return !steady || proven->repeats >= FAULT_REPEATS_LEAST;
}

bool fault_proven_holds(const unsigned char *payload, core_str_t tail) {
    fault_proven proven;
    memcpy(&proven, payload, sizeof proven);
    const fault_teller teller = {.person = proven.person, .said_by = proven.said_by};
    if (tail.len != 0 || !fault_teller_named(&teller)) return false;
    return fault_digest_set(proven.proof_hash) && parts_fit(&proven) && (proven.check != 0 || proven.check_version == 0);
}
