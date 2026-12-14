#include "systems/house/shared/house_access/src/house_access_part.h"

bool house_access_admitted(const house_caller *caller) {
    if (caller == NULL || caller->caller_class != HOUSE_CALLER_PERSON) return false;
    if (caller->person == 0 || !caller->active) return false;
    return caller->role == HOUSE_ROLE_STAFF || caller->role == HOUSE_ROLE_OWNER;
}

bool house_access_is_owner(const house_caller *caller) {
    return caller->role == HOUSE_ROLE_OWNER;
}

house_verdict house_access_verdict(uint8_t answer, uint8_t audit) {
    house_verdict verdict = {.answer = answer, .audit = audit};
    return verdict;
}

house_verdict house_access_allowed(void) {
    return house_access_verdict(HOUSE_ALLOWED, HOUSE_ALLOWED);
}

house_verdict house_access_refused(void) {
    return house_access_verdict(HOUSE_REFUSED, HOUSE_REFUSED);
}
