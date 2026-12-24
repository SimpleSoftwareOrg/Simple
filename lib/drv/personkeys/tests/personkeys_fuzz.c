#include <stdlib.h>
#include <string.h>

#include "lib/drv/personkeys/tests/personkeys_kit.h"

enum { OWNERS_KNOWN = 9, KINDS = 9, STEP_BYTES = 2, STEPS_MOST = 48, PATCH_BYTES = 3, WAYS = 3, ERASED = -1 };

typedef struct model_owner {
    int versions;
    bool in_doubt;
    size_t texts;
    personkeys_kit_text text[PERSONKEYS_VERSIONS];
} model_owner;

static const char model_words[] = "an invented name";
static model_owner model[OWNERS_KNOWN];
static personkeys_kit_image image;
static personkeys_kit_image again;
static size_t model_digests;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static personkeys_owner owner_at(uint8_t which) {
    personkeys_owner owner = {.number = which / PERSONKEYS_SORTS + 1u, .sort = which % PERSONKEYS_SORTS};
    owner.sort++;
    return owner;
}

static bool failed(uint8_t which, personkeys_rc result) {
    if (result == PERSONKEYS_E_FILE) model[which].in_doubt = true;
    return result == PERSONKEYS_E_FILE;
}

static void model_make(uint8_t which) {
    personkeys_rc result = personkeys_make(personkeys_kit_store(), owner_at(which));
    if (failed(which, result)) return;
    int versions = model[which].versions;
    require(result == (versions == ERASED ? PERSONKEYS_ERASED : versions > 0 ? PERSONKEYS_HELD : PERSONKEYS_OK));
    if (versions == 0) model[which].versions = 1;
}

static personkeys_rc change_expected(int versions) {
    if (versions == ERASED) return PERSONKEYS_ERASED;
    if (versions == 0) return PERSONKEYS_WRONG_KEY;
    return versions == PERSONKEYS_VERSIONS ? PERSONKEYS_E_FULL : PERSONKEYS_OK;
}

static void model_change(uint8_t which) {
    personkeys_rc result = personkeys_change(personkeys_kit_store(), owner_at(which));
    if (failed(which, result)) return;
    require(result == change_expected(model[which].versions));
    if (result == PERSONKEYS_OK) model[which].versions++;
}

static void model_destroy(uint8_t which) {
    personkeys_rc result = personkeys_destroy(personkeys_kit_store(), owner_at(which));
    require(result == PERSONKEYS_E_FILE || result == PERSONKEYS_OK);
    model[which].versions = ERASED;
}

static void model_seal(uint8_t which) {
    model_owner *owner = &model[which];
    personkeys_kit_text text;
    personkeys_rc result = personkeys_kit_seal(owner_at(which), PERSONSEAL_NAME, model_words, &text);
    if (result == PERSONKEYS_E_FILE) return;
    if (owner->versions == ERASED) require(result == PERSONKEYS_ERASED);
    if (owner->versions == 0) require(result == PERSONKEYS_WRONG_KEY);
    if (owner->versions <= 0) return;
    require(result == PERSONKEYS_OK && text.label.key_version == owner->versions);
    owner->text[owner->texts % PERSONKEYS_VERSIONS] = text;
    owner->texts++;
}

static size_t digests_now(void) {
    personkeys_marks marks;
    (void)personkeys_digests(personkeys_kit_store(), core_str_from_cstr(model_words), &marks);
    return marks.count;
}

static void model_digest(bool begin) {
    personkeys *store = personkeys_kit_store();
    personkeys_rc result = begin ? personkeys_digest_begin(store) : personkeys_digest_end(store);
    if (!begin) model_digests = 1;
    if (result == PERSONKEYS_E_FILE) return;
    require(result == (begin && model_digests == 2u ? PERSONKEYS_HELD : PERSONKEYS_OK));
    model_digests = begin ? 2u : 1u;
    require(digests_now() == model_digests);
}

static void doubt_ends(uint8_t which) {
    model_owner *owner = &model[which];
    personkeys_kit_text text;
    if (owner->versions == ERASED) require(personkeys_destroy(personkeys_kit_store(), owner_at(which)) == PERSONKEYS_OK);
    if (owner->versions == ERASED || !owner->in_doubt) return;
    personkeys_rc result = personkeys_make(personkeys_kit_store(), owner_at(which));
    require(result == PERSONKEYS_HELD || (result == PERSONKEYS_OK && owner->versions == 0));
    require(personkeys_kit_seal(owner_at(which), PERSONSEAL_NAME, model_words, &text) == PERSONKEYS_OK);
    require(text.label.key_version >= owner->versions && text.label.key_version <= owner->versions + 1);
    owner->versions = text.label.key_version;
    owner->in_doubt = false;
}

static void model_restart(void) {
    require(personkeys_kit_restart() == PERSONKEYS_OK);
    for (uint8_t which = 0; which < OWNERS_KNOWN; which++) doubt_ends(which);
    model_digests = digests_now();
    require(model_digests > 0u);
}

static void check_texts(void) {
    for (size_t which = 0; which < OWNERS_KNOWN; which++) {
        const model_owner *owner = &model[which];
        for (size_t index = 0; index < owner->texts && index < PERSONKEYS_VERSIONS; index++) {
            if (owner->versions == ERASED) require(personkeys_kit_open(&owner->text[index]) == PERSONKEYS_ERASED);
            if (owner->versions != ERASED) require(personkeys_kit_reads(&owner->text[index], model_words));
        }
    }
}

static void model_fault(uint8_t which) {
    simfs_fault_kind_t kind = which % 2u == 0u ? SIMFS_FAULT_DIE : SIMFS_FAULT_FSYNC_IO;
    (void)personkeys_kit_fault(kind, which + 1u);
}

static void model_step(uint8_t kind, uint8_t which) {
    if (kind == 0u) model_make(which);
    if (kind == 1u) model_change(which);
    if (kind == 2u) model_destroy(which);
    if (kind == 3u || kind == 4u) model_seal(which);
    if (kind == 5u || kind == 6u) model_digest(kind == 5u);
    if (kind == 7u) model_restart();
    if (kind == 8u) model_fault(which);
}

static void check_script(const uint8_t *data, size_t size) {
    require(personkeys_kit_fresh());
    memset(model, 0, sizeof model);
    model_digests = 1;
    for (size_t step = 0; step < STEPS_MOST && (step + 1u) * STEP_BYTES <= size; step++) {
        model_step(data[step * STEP_BYTES] % KINDS, data[step * STEP_BYTES + 1u] % OWNERS_KNOWN);
        check_texts();
    }
    model_restart();
    check_texts();
}

static void check_opened(void) {
    personkeys *store = personkeys_kit_store();
    uint32_t erasures = personkeys_erasures(store);
    require(personkeys_kit_look(&image) && personkeys_make(store, owner_at(0)) != PERSONKEYS_E_SHUT);
    require(personkeys_destroy(store, owner_at(1)) != PERSONKEYS_E_SHUT && personkeys_erasures(store) >= erasures);
    require(personkeys_kit_look(&image) && personkeys_kit_restart() == PERSONKEYS_OK);
    require(personkeys_kit_look(&again) && personkeys_kit_same(&image, &again));
}

static bool seed_files(void) {
    personkeys *store = personkeys_kit_store();
    return personkeys_kit_fresh() && personkeys_make(store, owner_at(0)) == PERSONKEYS_OK &&
           personkeys_make(store, owner_at(4)) == PERSONKEYS_OK && personkeys_destroy(store, owner_at(3)) == PERSONKEYS_OK &&
           personkeys_kit_look(&image);
}

static void check_patched(const uint8_t *data, size_t size, bool book) {
    require(seed_files());
    uint8_t *file = book ? image.book : image.list;
    size_t length = book ? image.book_bytes : image.list_bytes;
    for (size_t place = 0; place + PATCH_BYTES <= size; place += PATCH_BYTES) {
        size_t where = ((size_t)data[place] * 256u + data[place + 1u]) % length;
        file[where] = data[place + 2u];
    }
    personkeys_kit_sum(file, length);
    require(book ? personkeys_kit_put_book(file, length) : personkeys_kit_put_list(file, length));
    personkeys_rc result = personkeys_kit_restart();
    require(result == PERSONKEYS_OK || result == (book ? PERSONKEYS_E_STORE : PERSONKEYS_E_LIST));
    if (result == PERSONKEYS_OK) check_opened();
}

static void check_raw(const uint8_t *data, size_t size) {
    require(personkeys_kit_fresh() && personkeys_kit_put_book(data, size));
    require(personkeys_kit_restart() == PERSONKEYS_E_STORE);
    require(personkeys_kit_fresh() && personkeys_kit_put_list(data, size));
    require(personkeys_kit_restart() == PERSONKEYS_E_LIST);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size == 0u) return 0;
    uint8_t way = data[0] % WAYS;
    if (way == 0u) check_script(data + 1, size - 1u);
    if (way == 1u) check_patched(data + 1, size - 1u, true);
    if (way == 2u) check_patched(data + 1, size - 1u, false);
    if (size < PERSONKEYS_KIT_HEAD_BYTES) check_raw(data, size);
    return 0;
}
