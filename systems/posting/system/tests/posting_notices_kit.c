#include "systems/posting/system/tests/posting_kit_checks.h"
#include "systems/posting/system/tests/posting_notices_kit.h"

#include <string.h>

#include "systems/venue/people/catalog/people_catalog.h"

static const char NOTICES_OWNER[] = "owner@venue-example.test";

static void notices_kit_people(ctest_t *test, uint16_t kind, const void *head, uint32_t bytes) {
    static unsigned char room[256];
    size_t name = kind == POSTING_FOREIGN_PEOPLE_ADDED ? 8u : 0u;
    memcpy(room, head, bytes);
    memcpy(room + bytes, "Invented", name);
    memcpy(room + bytes + name, NOTICES_OWNER, sizeof NOTICES_OWNER - 1u);
    posting_kit_i64(test, posting_bench_routed(approval_kit_bench(), kind, room, posting_kit_u32(bytes + name + sizeof NOTICES_OWNER - 1u)),
                 EVSTEP_DONE, __LINE__);
}

void notices_kit_owner(ctest_t *test) {
    const people_added person = {.person = APPROVAL_KIT_PERSON, .name_bytes = 8u, .email_bytes = sizeof NOTICES_OWNER - 1u};
    const people_owners_seeded seed = {.count = 1u, .email_1_bytes = sizeof NOTICES_OWNER - 1u};
    notices_kit_people(test, POSTING_FOREIGN_PEOPLE_ADDED, &person, sizeof person);
    notices_kit_people(test, POSTING_FOREIGN_PEOPLE_OWNERS_SEEDED, &seed, sizeof seed);
}

void notices_kit_open(ctest_t *test) {
    approval_kit_open(test, 1, 0);
    notices_kit_owner(test);
    approval_kit_draft(test, 1);
}
