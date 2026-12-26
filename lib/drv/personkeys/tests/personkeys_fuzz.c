#include <stdlib.h>
#include <string.h>

#include "lib/drv/personkeys/tests/personkeys_kit.h"

enum { OWNERS_KNOWN = 9, KINDS = 11, STEP_BYTES = 2, STEPS_MOST = 48, PATCH_BYTES = 3, WAYS = 3, ERASED = -1 };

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
static personkeys_kit_image older;
static size_t model_digests;
static uint32_t model_newest;
static uint64_t model_now;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static personkeys_owner owner_at(uint8_t which) {
    personkeys_owner owner = {.number = which / PERSONKEYS_SORTS + 1u, .sort = which % PERSONKEYS_SORTS};
    owner.sort++;
    return owner;
}

static bool waits(uint8_t which) { return owner_at(which).sort == PERSONSEAL_OF_WAITING; }

static void lower_are_passed(uint8_t which) {
    for (uint8_t lower = which % PERSONKEYS_SORTS; waits(which) && lower < which; lower += PERSONKEYS_SORTS) {
        if (model[lower].versions == 0) model[lower].versions = ERASED;
    }
}

static void lower_in_doubt(uint8_t which) {
    for (uint8_t lower = which % PERSONKEYS_SORTS; waits(which) && lower < which; lower += PERSONKEYS_SORTS) {
        model[lower].in_doubt = true;
    }
}

static bool failed(uint8_t which, personkeys_rc result) {
    if (result != PERSONKEYS_E_FILE) return false;
    model[which].in_doubt = true;
    lower_in_doubt(which);
    return true;
}

static void model_make(uint8_t which) {
    personkeys_rc result = personkeys_make(personkeys_kit_store(), owner_at(which), model_now);
    if (failed(which, result)) return;
    int versions = model[which].versions;
    require(result == (versions == ERASED ? PERSONKEYS_ERASED : versions > 0 ? PERSONKEYS_HELD : PERSONKEYS_OK));
    if (versions != 0) return;
    model[which].versions = 1;
    lower_are_passed(which);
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
    personkeys_rc result = personkeys_destroy(personkeys_kit_store(), owner_at(which), model_now);
    require(result == PERSONKEYS_E_FILE || result == PERSONKEYS_OK);
    model[which].versions = ERASED;
    lower_are_passed(which);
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

static personkeys_marks digests_now(void) {
    personkeys_marks marks;
    (void)personkeys_digests(personkeys_kit_store(), core_str_from_cstr(model_words), &marks);
    return marks;
}

static void check_newest(size_t count) {
    model_digests = count;
    personkeys_marks marks = digests_now();
    require(marks.count == 0u || (marks.count == model_digests && marks.mark[0].number == model_newest));
}

static void model_digest_begin(uint8_t lowest) {
    personkeys_rc result = personkeys_digest_begin(personkeys_kit_store(), lowest);
    if (result == PERSONKEYS_E_FILE) return;
    require(result == (model_digests == 2u ? PERSONKEYS_HELD : PERSONKEYS_OK));
    if (result == PERSONKEYS_OK) model_newest = lowest > model_newest ? lowest : model_newest + 1u;
    check_newest(2);
}

static void model_digest_end(void) {
    personkeys_rc result = personkeys_digest_end(personkeys_kit_store());
    model_digests = 1;
    if (result == PERSONKEYS_E_FILE) return;
    require(result == PERSONKEYS_OK);
    check_newest(1);
}

static void check_version(uint8_t which) {
    model_owner *owner = &model[which];
    personkeys_kit_text text;
    require(personkeys_kit_seal(owner_at(which), PERSONSEAL_NAME, model_words, &text) == PERSONKEYS_OK);
    require(text.label.key_version >= owner->versions && text.label.key_version <= owner->versions + 1);
    owner->versions = text.label.key_version;
    owner->in_doubt = false;
}

static void doubt_ends(uint8_t which) {
    model_owner *owner = &model[which];
    personkeys_rc result = personkeys_make(personkeys_kit_store(), owner_at(which), model_now);
    if (result == PERSONKEYS_ERASED) {
        require(waits(which) && owner->versions == 0);
        owner->versions = ERASED;
        return;
    }
    require(result == PERSONKEYS_HELD || (result == PERSONKEYS_OK && owner->versions == 0));
    lower_are_passed(which);
    check_version(which);
}

static void after_a_start(uint8_t which) {
    if (model[which].versions == ERASED) {
        require(personkeys_destroy(personkeys_kit_store(), owner_at(which), model_now) == PERSONKEYS_OK);
    } else if (model[which].in_doubt) {
        doubt_ends(which);
    }
}

static void model_restart(void) {
    require(personkeys_kit_restart() == PERSONKEYS_OK);
    for (uint8_t which = 0; which < OWNERS_KNOWN; which++) after_a_start(which);
    personkeys_marks marks = digests_now();
    require(marks.count > 0u && marks.mark[0].number >= 1u);
    model_digests = marks.count;
    model_newest = marks.mark[0].number;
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

static void model_clock(uint8_t which) {
    static const uint64_t days[OWNERS_KNOWN] = {0, 1, 29, 30, 31, 400, 1, 30, 400};
    uint64_t change = days[which] * PERSONKEYS_KIT_DAY + which % 2u;
    model_now = which < 6u ? model_now + change : model_now - change;
}

static void copy_older(void) {
    if (personkeys_kit_look(&image)) older = image;
}

static void check_older(void) {
    require(personkeys_kit_put_book(older.book, older.book_bytes) && personkeys_kit_restart() == PERSONKEYS_OK);
    for (uint8_t which = 0; which < OWNERS_KNOWN; which++) {
        personkeys_rc result = personkeys_make(personkeys_kit_store(), owner_at(which), model_now);
        if (model[which].versions == ERASED) require(result == PERSONKEYS_ERASED);
        if (model[which].versions > 0 && waits(which)) require(result == PERSONKEYS_HELD || result == PERSONKEYS_ERASED);
    }
}

static void step_of_a_key(uint8_t kind, uint8_t which) {
    if (kind == 0u) model_make(which);
    if (kind == 1u) model_change(which);
    if (kind == 2u) model_destroy(which);
    if (kind == 3u || kind == 4u) model_seal(which);
}

static void step_of_all(uint8_t kind, uint8_t which) {
    if (kind == 5u) model_digest_begin(which);
    if (kind == 6u) model_digest_end();
    if (kind == 7u) model_restart();
    if (kind == 8u) model_fault(which);
    if (kind == 9u) model_clock(which);
    if (kind == 10u) copy_older();
}

static void model_step(uint8_t kind, uint8_t which) {
    if (kind < 5u) step_of_a_key(kind, which);
    if (kind >= 5u) step_of_all(kind, which);
}

static void check_script(const uint8_t *data, size_t size) {
    require(personkeys_kit_fresh());
    memset(model, 0, sizeof model);
    model_digests = 1;
    model_newest = 1;
    copy_older();
    for (size_t step = 0; step < STEPS_MOST && (step + 1u) * STEP_BYTES <= size; step++) {
        model_step(data[step * STEP_BYTES] % KINDS, data[step * STEP_BYTES + 1u] % OWNERS_KNOWN);
        check_texts();
    }
    model_restart();
    check_texts();
    check_older();
}

static void check_opened(void) {
    personkeys *store = personkeys_kit_store();
    uint32_t erasures = personkeys_erasures(store);
    require(personkeys_kit_look(&image) && personkeys_make(store, owner_at(0), model_now) != PERSONKEYS_E_SHUT);
    require(personkeys_destroy(store, owner_at(1), model_now) != PERSONKEYS_E_SHUT && personkeys_erasures(store) - erasures <= 1u);
    require(personkeys_kit_look(&image) && personkeys_kit_restart() == PERSONKEYS_OK);
    require(personkeys_kit_look(&again) && personkeys_kit_same(&image, &again));
}

static bool seed_files(void) {
    personkeys *store = personkeys_kit_store();
    return personkeys_kit_fresh() && personkeys_make(store, owner_at(0), model_now) == PERSONKEYS_OK &&
           personkeys_make(store, owner_at(4), model_now) == PERSONKEYS_OK &&
           personkeys_make(store, owner_at(2), model_now) == PERSONKEYS_OK &&
           personkeys_destroy(store, owner_at(5), model_now) == PERSONKEYS_OK &&
           personkeys_make(store, owner_at(8), model_now) == PERSONKEYS_OK && personkeys_destroy(store, owner_at(3), model_now) == PERSONKEYS_OK &&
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
    model_now = PERSONKEYS_KIT_NOW;
    if (way == 0u) check_script(data + 1, size - 1u);
    if (way == 1u) check_patched(data + 1, size - 1u, true);
    if (way == 2u) check_patched(data + 1, size - 1u, false);
    if (size < PERSONKEYS_KIT_HEAD_BYTES) check_raw(data, size);
    return 0;
}
