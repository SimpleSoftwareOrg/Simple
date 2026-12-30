#include <string.h>

#include "ctest/ctest.h"
#include "lib/drv/personkeys/tests/personkeys_kit.h"

static const char ada_name[] = "Ada Example";
static const char ben_name[] = "Ben Example";

typedef struct saved_state {
    uint32_t erasures;
    char names[2][PERSONSEAL_NAME_MOST];
} saved_state;

static personkeys_kit_text lines[2];
static saved_state saved;

static void name_open(size_t line) {
    memset(saved.names[line], 0, sizeof saved.names[line]);
    if (personkeys_kit_open(&lines[line]) != PERSONKEYS_OK) return;
    memcpy(saved.names[line], personkeys_kit_opened().ptr, personkeys_kit_opened().len);
}

static const saved_state *state_now(void) {
    uint32_t erasures = personkeys_erasures(personkeys_kit_store());
    if (saved.erasures == erasures) return &saved;
    saved.erasures = erasures;
    name_open(0);
    name_open(1);
    return &saved;
}

static void two_people(ctest_t *test) {
    CHECK(test, personkeys_kit_fresh());
    CHECK_EQ_I64(test, personkeys_make(personkeys_kit_store(), personkeys_kit_person(7), PERSONKEYS_KIT_NOW), PERSONKEYS_OK);
    CHECK_EQ_I64(test, personkeys_make(personkeys_kit_store(), personkeys_kit_person(8), PERSONKEYS_KIT_NOW), PERSONKEYS_OK);
    CHECK_EQ_I64(test, personkeys_kit_seal(personkeys_kit_person(7), PERSONSEAL_NAME, ada_name, &lines[0]), PERSONKEYS_OK);
    CHECK_EQ_I64(test, personkeys_kit_seal(personkeys_kit_person(8), PERSONSEAL_NAME, ben_name, &lines[1]), PERSONKEYS_OK);
    memset(&saved, 0, sizeof saved);
    saved.erasures = UINT32_MAX;
    CHECK_EQ_STR(test, state_now()->names[0], ada_name);
    CHECK_EQ_STR(test, state_now()->names[1], ben_name);
}

static void t_older_state(ctest_t *test) {
    two_people(test);
    saved_state older = saved;
    CHECK_EQ_I64(test, personkeys_destroy(personkeys_kit_store(), personkeys_kit_person(7), PERSONKEYS_KIT_NOW), PERSONKEYS_OK);
    CHECK_EQ_STR(test, state_now()->names[0], "");
    CHECK_EQ_STR(test, state_now()->names[1], ben_name);
    saved = older;
    CHECK_EQ_I64(test, personkeys_kit_restart(), PERSONKEYS_OK);
    CHECK_EQ_STR(test, state_now()->names[0], "");
    CHECK_EQ_STR(test, state_now()->names[1], ben_name);
}

static void t_each_erasure_counts(ctest_t *test) {
    personkeys *store = personkeys_kit_store();
    two_people(test);
    CHECK_EQ_U64(test, personkeys_erasures(store), 0);
    CHECK_EQ_I64(test, personkeys_make(store, personkeys_kit_invitation(7), PERSONKEYS_KIT_NOW), PERSONKEYS_OK);
    CHECK_EQ_I64(test, personkeys_change(store, personkeys_kit_person(7)), PERSONKEYS_OK);
    CHECK_EQ_U64(test, personkeys_erasures(store), 0);
    CHECK_EQ_I64(test, personkeys_destroy(store, personkeys_kit_invitation(7), PERSONKEYS_KIT_NOW), PERSONKEYS_OK);
    CHECK_EQ_U64(test, personkeys_erasures(store), 1);
    CHECK_EQ_I64(test, personkeys_destroy(store, personkeys_kit_person(7), PERSONKEYS_KIT_NOW), PERSONKEYS_OK);
    CHECK_EQ_U64(test, personkeys_erasures(store), 2);
    CHECK_EQ_I64(test, personkeys_kit_restart(), PERSONKEYS_OK);
    CHECK_EQ_U64(test, personkeys_erasures(store), 2);
}

static void t_after_a_failed_erasure(ctest_t *test) {
    personkeys *store = personkeys_kit_store();
    two_people(test);
    CHECK(test, personkeys_kit_fault(SIMFS_FAULT_NO_SPACE, 1));
    CHECK_EQ_I64(test, personkeys_destroy(store, personkeys_kit_person(7), PERSONKEYS_KIT_NOW), PERSONKEYS_E_FILE);
    CHECK_EQ_U64(test, personkeys_erasures(store), 0);
    CHECK_EQ_I64(test, personkeys_kit_restart(), PERSONKEYS_OK);
    CHECK_EQ_I64(test, personkeys_destroy(store, personkeys_kit_person(8), PERSONKEYS_KIT_NOW), PERSONKEYS_OK);
    CHECK_EQ_STR(test, state_now()->names[0], ada_name);
    CHECK_EQ_STR(test, state_now()->names[1], "");
}

CTEST_SUITE("personkeys_state", {"a_saved_state_from_before_an_erasure_is_not_used", t_older_state},
            {"each_destroyed_key_raises_the_number_once", t_each_erasure_counts},
            {"a_failed_erasure_does_not_raise_the_number", t_after_a_failed_erasure})
