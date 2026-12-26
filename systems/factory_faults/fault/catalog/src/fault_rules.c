#include "systems/factory_faults/fault/catalog/src/fault_rules.h"

#include <stddef.h>

#include "systems/factory_faults/fault/catalog/fault_sound.h"

bool fault_key_whole(const fault_key *key) {
    if (key->seq == 0) return key->cluster == 0 && key->epoch == 0;
    return key->cluster != 0 && key->epoch != 0;
}

bool fault_digest_set(const uint8_t digest[FAULT_DIGEST_BYTES]) {
    uint32_t together = 0;
    for (size_t place = 0; place < FAULT_DIGEST_BYTES; place++) together |= digest[place];
    return together != 0;
}

bool fault_kind_named(uint64_t kind, core_str_t name) {
    uint64_t number = 0;
    return fault_kind_number(name, &number) && number == kind;
}

bool fault_teller_named(const fault_teller *teller) {
    if (teller->said_by == FAULT_BY_PERSON) return teller->person != 0;
    if (teller->said_by == FAULT_BY_AGENT) return teller->run != 0;
    return teller->said_by == FAULT_BY_PROGRAM;
}

bool fault_answer_is_test(uint8_t answer) {
    return answer == FAULT_ANSWER_LINE_IN_A_TEST || answer == FAULT_ANSWER_SMALLER_TEST || answer == FAULT_ANSWER_NEW_CHECK;
}

bool fault_guard_named(uint8_t answer, uint64_t check) {
    if (answer == FAULT_ANSWER_NONE || answer > FAULT_ANSWER_REHEARSAL) return false;
    return check != 0 || answer == FAULT_ANSWER_BY_DESIGN;
}

bool fault_sight_fits(uint8_t answer, uint8_t sees) {
    return (sees != FAULT_SEES_NO_TEST) == fault_answer_is_test(answer);
}

bool fault_end_fits(uint8_t asks, int64_t until_us) {
    if (asks == FAULT_ASKS_FOR_TIME) return until_us != 0;
    return asks == FAULT_ASKS_IT_WAS_NONE && until_us == 0;
}
