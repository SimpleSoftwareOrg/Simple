#include <string.h>

#include "systems/posting/channels/chan_keys/src/chan_keys_internal.h"

static uint32_t chan_keys_lower_byte(char letter) {
    unsigned char byte = 0u;
    memcpy(&byte, &letter, sizeof byte);
    return byte >= 'A' && byte <= 'Z' ? (uint32_t)byte + 32u : byte;
}

static bool chan_keys_same_email(const chan_setup_person *person, core_str_t email) {
    if (email.ptr == NULL || email.len == 0u || email.len > CHAN_SETUP_EMAIL_MAX) return false;
    if (person->email_bytes != email.len) return false;
    for (size_t index = 0u; index < email.len; index++) {
        if (chan_keys_lower_byte(person->email[index]) != chan_keys_lower_byte(email.ptr[index])) return false;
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
