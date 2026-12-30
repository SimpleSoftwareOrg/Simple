#include "lib/base/core/parse.h"
#include "systems/posting/channels/chan_keys/src/chan_keys_internal.h"

static bool chan_keys_same_email(const chan_setup_person *person, core_str_t email) {
    if (email.ptr == NULL || email.len == 0u || email.len > CHAN_SETUP_EMAIL_MAX) return false;
    if (person->email_bytes != email.len) return false;
    for (size_t index = 0u; index < email.len; index++) {
        if (core_ascii_lower(person->email[index]) != core_ascii_lower(email.ptr[index])) return false;
    }
    return true;
}

uint32_t chan_keys_owner_of(const chan_setup_state *owners, core_str_t email) {
    uint32_t found = 0u;
    if (owners == NULL) return 0u;
    for (uint32_t number = 1u; number <= CHAN_SETUP_PEOPLE_CAP; number++) {
        call_ticket ticket = {.person = number, .caller = CALL_CALLER_PERSON};
        if (!chan_keys_same_email(&owners->people[number - 1u], email)) continue;
        if (!chan_setup_is_owner(owners, &ticket)) continue;
        if (found != 0u) return 0u;
        found = number;
    }
    return found;
}
