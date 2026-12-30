#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/personkeys/tests/personkeys_kit.h"
#include "lib/mod/keyring/catalog/keyring_catalog.h"
#include "lib/mod/members/catalog/members_catalog.h"
#include "lib/mod/passkeys/catalog/passkeys_catalog.h"
#include "lib/rt/evcat/evcat.h"

enum { PAYLOAD_MOST = sizeof(people_person_sealed) + PEOPLE_ADDRESS_HELD_MOST + PEOPLE_NAME_HELD_MOST };

static const char ada_address[] = "ada@club.example";
static const char ada_name[] = "Ada Example";

static _Alignas(8) uint8_t payload[PAYLOAD_MOST];

static size_t text_put(size_t place, const personkeys_kit_text *text) {
    memcpy(payload + place, text->sealed, text->length);
    return place + text->length;
}

static size_t sealed_event(ctest_t *test) {
    static personkeys_kit_text address;
    static personkeys_kit_text name;
    personkeys_marks marks;
    CHECK(test, personkeys_kit_fresh());
    CHECK_EQ_I64(test, personkeys_make(personkeys_kit_store(), personkeys_kit_person(7), PERSONKEYS_KIT_NOW), PERSONKEYS_OK);
    CHECK_EQ_I64(test, personkeys_kit_seal(personkeys_kit_person(7), PERSONSEAL_ADDRESS, ada_address, &address), PERSONKEYS_OK);
    CHECK_EQ_I64(test, personkeys_kit_seal(personkeys_kit_person(7), PERSONSEAL_NAME, ada_name, &name), PERSONKEYS_OK);
    CHECK_EQ_I64(test, personkeys_digests(personkeys_kit_store(), core_str_from_cstr(ada_address), &marks), PERSONKEYS_OK);
    people_person_sealed event = {.person = address.label.key_number,
                                  .address_bytes = address.length & UINT16_MAX,
                                  .name_bytes = name.length & UINT16_MAX,
                                  .digest_key = marks.mark[0].number,
                                  .held = PEOPLE_SEALED,
                                  .seal_version = address.label.key_version,
                                  .key_sort = address.label.key_sort,
                                  .why = PEOPLE_NEW_KEY_VERSION};
    memcpy(event.address_digest, marks.mark[0].digest, sizeof event.address_digest);
    memcpy(payload, &event, sizeof event);
    return text_put(text_put(sizeof event, &address), &name);
}

static void t_a_sealed_person_fits_its_event(ctest_t *test) {
    size_t length = sealed_event(test);
    CHECK_EQ_I64(test, evcat_layout(&people_person_sealed_entry, payload, length & UINT32_MAX), EVCAT_VALID);
    CHECK_EQ_I64(test, evcat_values(&people_person_sealed_entry, payload, length & UINT32_MAX), EVCAT_VALID);
    CHECK(test, !personkeys_kit_holds(payload, sizeof payload, core_str_from_cstr(ada_address)));
    CHECK(test, !personkeys_kit_holds(payload, sizeof payload, core_str_from_cstr(ada_name)));
}

static void t_numbers_of_the_catalogs(ctest_t *test) {
    CHECK_EQ_I64(test, PERSONSEAL_SPARE_BYTES, PEOPLE_SEAL_MOST);
    CHECK_EQ_I64(test, PERSONSEAL_ADDRESS_MOST, PEOPLE_ADDRESS_MOST);
    CHECK_EQ_I64(test, PERSONSEAL_NAME_MOST, PEOPLE_NAME_MOST);
    CHECK_EQ_I64(test, PERSONSEAL_DIGEST_BYTES, PEOPLE_DIGEST_BYTES);
    CHECK_EQ_I64(test, PERSONSEAL_OF_PERSON, PEOPLE_KEY_OF_PERSON);
    CHECK_EQ_I64(test, PERSONSEAL_OF_INVITATION, PEOPLE_KEY_OF_INVITATION);
    CHECK_EQ_I64(test, PERSONSEAL_SPARE_BYTES, PASSKEYS_SEAL_MOST);
    CHECK_EQ_I64(test, PERSONSEAL_PASSKEY_NAME_MOST, PASSKEYS_NAME_MOST);
    CHECK_EQ_I64(test, PERSONSEAL_SPARE_BYTES, KEYRING_SEAL_MOST);
    CHECK_EQ_I64(test, PERSONSEAL_KEYRING_NAME_MOST, KEYRING_NAME_MOST);
    CHECK(test, PERSONSEAL_ADDED_BYTES <= PERSONSEAL_SPARE_BYTES);
}

CTEST_SUITE("personkeys_events", {"a_sealed_person_fits_its_event", t_a_sealed_person_fits_its_event},
            {"the_numbers_are_those_of_the_catalogs", t_numbers_of_the_catalogs})
