#include "lib/drv/personkeys/tests/personkeys_kit.h"

#include <string.h>

#include "ctest/ctest.h"
#include "lib/fmt/sha256/sha256.h"
#include "lib/sim/simrng/simrng.h"
#include "lib/sim/testfit/testfit.h"

enum { KIT_FILES = 4, KIT_CONTENT = 8 << 20, KIT_HEADS = 4096, KIT_SEED = 1554, KIT_MODE = 0600 };

static const char kit_book_name[] = "people.keys";
static const char kit_list_name[] = "people.gone";

static personkeys kit_store;
static simfs_t kit_disk;
static simrng_t kit_random;
static bool kit_random_fails;
static _Alignas(16) uint8_t kit_storage[KIT_CONTENT + KIT_HEADS];
static uint8_t kit_text[PERSONKEYS_KIT_SEALED_BYTES];
static size_t kit_text_length;

personkeys *personkeys_kit_store(void) { return &kit_store; }

simfs_t *personkeys_kit_disk(void) { return &kit_disk; }

void personkeys_kit_random_fails(bool fails) { kit_random_fails = fails; }

static ports_random_err_t random_fill(void *context, void *bytes, size_t length) {
    uint8_t *place = bytes;
    for (size_t index = 0; index < length; index++) place[index] = testfit_low_u8((int64_t)simrng_u64(context));
    return kit_random_fails ? PORTS_RANDOM_E_FAIL : PORTS_RANDOM_OK;
}

personkeys_config personkeys_kit_config(void) {
    static const ports_random_ops_t random_ops = {.fill = random_fill};
    return (personkeys_config){.dir = simfs_port(&kit_disk),
                               .file = core_str_from_cstr(kit_book_name),
                               .list_dir = simfs_port(&kit_disk),
                               .list_file = core_str_from_cstr(kit_list_name),
                               .random = {.ops = &random_ops, .ctx = &kit_random},
                               .may_begin = false};
}

bool personkeys_kit_empty_disk(void) {
    simrng_seed(&kit_random, KIT_SEED);
    kit_random_fails = false;
    personkeys_forget(&kit_store);
    return simfs_init(&kit_disk, (simfs_storage){kit_storage, sizeof kit_storage}, KIT_FILES, KIT_CONTENT);
}

personkeys_rc personkeys_kit_begin(void) {
    personkeys_config config = personkeys_kit_config();
    config.may_begin = true;
    testfit_sure(simfs_revive(&kit_disk));
    return personkeys_start(&kit_store, &config);
}

personkeys_rc personkeys_kit_restart(void) {
    personkeys_config config = personkeys_kit_config();
    testfit_sure(simfs_revive(&kit_disk));
    return personkeys_start(&kit_store, &config);
}

bool personkeys_kit_fresh(void) { return personkeys_kit_empty_disk() && personkeys_kit_begin() == PERSONKEYS_OK; }

bool personkeys_kit_fault(simfs_fault_kind_t kind, uint64_t step) {
    return simfs_fault(&kit_disk, &(simfs_fault_t){kind, step});
}

static bool look_at(const char *name, uint8_t *bytes, size_t *length) {
    simfs_read read = {bytes, PERSONKEYS_KIT_IMAGE_BYTES, length};
    *length = 0;
    memset(bytes, 0, PERSONKEYS_KIT_IMAGE_BYTES);
    return simfs_read_all(&kit_disk, core_str_from_cstr(name), &read) == PORTS_KFS_OK;
}

bool personkeys_kit_look(personkeys_kit_image *image) {
    bool book = look_at(kit_book_name, image->book, &image->book_bytes);
    return look_at(kit_list_name, image->list, &image->list_bytes) && book;
}

bool personkeys_kit_same(const personkeys_kit_image *left, const personkeys_kit_image *right) {
    return left->book_bytes == right->book_bytes && left->list_bytes == right->list_bytes &&
           memcmp(left->book, right->book, sizeof left->book) == 0 && memcmp(left->list, right->list, sizeof left->list) == 0;
}

static bool put(const char *name, const uint8_t *bytes, size_t length) {
    ports_kfs_t port = simfs_port(&kit_disk);
    return port.ops->replace(port.ctx, core_str_from_cstr(name), (ports_bytes_t){bytes, length}, KIT_MODE) == PORTS_KFS_OK;
}

bool personkeys_kit_put_book(const uint8_t *bytes, size_t length) { return put(kit_book_name, bytes, length); }

bool personkeys_kit_put_list(const uint8_t *bytes, size_t length) { return put(kit_list_name, bytes, length); }

bool personkeys_kit_remove(const char *name) { return simfs_remove(&kit_disk, core_str_from_cstr(name)) == PORTS_KFS_OK; }

void personkeys_kit_sum(uint8_t *file, size_t length) {
    sha256_must(file + SHA256_BYTES, length - SHA256_BYTES, file);
}

bool personkeys_kit_holds(const void *memory, size_t length, core_str_t words) {
    ctest_raw(memory, length);
    return core_str_find((core_str_t){memory, length}, words) != CORE_NPOS;
}

personkeys_owner personkeys_kit_person(uint32_t number) {
    return (personkeys_owner){.number = number, .sort = PERSONSEAL_OF_PERSON};
}

personkeys_owner personkeys_kit_invitation(uint32_t number) {
    return (personkeys_owner){.number = number, .sort = PERSONSEAL_OF_INVITATION};
}

personkeys_owner personkeys_kit_waiting(uint32_t number) {
    return (personkeys_owner){.number = number, .sort = PERSONSEAL_OF_WAITING};
}

personkeys_owner personkeys_kit_installation(void) { return personkeys_kit_person(0); }

personkeys_rc personkeys_kit_seal(personkeys_owner owner, uint8_t text_sort, const char *words, personkeys_kit_text *text) {
    personseal_room room = {text->sealed, sizeof text->sealed, 0};
    text->label = (personseal_label){.key_number = owner.number, .key_sort = owner.sort, .text_sort = text_sort};
    personkeys_rc result = personkeys_seal(&kit_store, &text->label, core_str_from_cstr(words), &room);
    text->length = room.length;
    return result;
}

personkeys_rc personkeys_kit_open(const personkeys_kit_text *text) {
    personseal_room room = {kit_text, sizeof kit_text, 0};
    core_str_t sealed = {(const char *)text->sealed, text->length};
    memset(kit_text, 0, sizeof kit_text);
    personkeys_rc result = personkeys_open(&kit_store, &text->label, sealed, &room);
    kit_text_length = room.length;
    return result;
}

core_str_t personkeys_kit_opened(void) { return (core_str_t){(const char *)kit_text, kit_text_length}; }

bool personkeys_kit_reads(const personkeys_kit_text *text, const char *words) {
    return personkeys_kit_open(text) == PERSONKEYS_OK && core_str_eq(personkeys_kit_opened(), core_str_from_cstr(words));
}
