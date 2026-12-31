#include <string.h>

#include "lib/drv/secrets/tests/secrets_book_kit.h"
#include "lib/sim/simrng/simrng.h"

enum { BOOK_KIT_FILES = 2, BOOK_KIT_DATA = 3 * KEYBOOK_FILE_BYTES, BOOK_KIT_DISK = BOOK_KIT_FILES * 1024 + BOOK_KIT_DATA };

const char book_kit_credentials[] = "ALPHA_TOKEN=fake-file-alpha-0001\n"
                                    "ALPHA_TOKEN_HOSTS=api.example.com,old.example\n"
                                    "HOOK_SECRET=fake-file-hook-0002\n"
                                    "OTHER_KEY=fake-file-other-0003\n"
                                    "OTHER_KEY_HOSTS=api.example.com\n"
                                    "PASS_TAKEN_HOSTS=pay.example.net,api.example.com\n";

static const char book_kit_name[] = "keys.book";

static const keybook_rule book_kit_rules[] = {
    {BOOK_KIT_ALPHA, 2, KEYBOOK_FORM_LONG_KEY, KEYBOOK_ACCOUNT_TEST, "ALPHA_TOKEN",
     {"api.example.com", "up.example.com", NULL, NULL}, "Alpha", "Token", "paste"},
    {BOOK_KIT_BETA, 1, KEYBOOK_FORM_NUMBER, KEYBOOK_ACCOUNT_LIVE, "BETA_ID",
     {"api.example.com", NULL, NULL, NULL}, "Beta", "Number", "digits"},
    {BOOK_KIT_HOOK, 0, KEYBOOK_FORM_SHORT_SECRET, KEYBOOK_ACCOUNT_NONE, "HOOK_SECRET",
     {NULL, NULL, NULL, NULL}, "Hook", "Secret", "paste"},
    {BOOK_KIT_GAMMA, 1, KEYBOOK_FORM_LONG_KEY, KEYBOOK_ACCOUNT_LIVE, "GAMMA_KEY",
     {"pay.example.net", NULL, NULL, NULL}, "Gamma", "Key", "paste"},
};

static simfs_t book_kit_files;
static _Alignas(16) unsigned char book_kit_memory[BOOK_KIT_DISK];
static simrng_t book_kit_random;
static keybook_fact book_kit_fact;

simfs_t *book_kit_disk(void) { return &book_kit_files; }

ports_kfs_t book_kit_dir(void) { return simfs_port(&book_kit_files); }

secrets_keys_config book_kit_config(void) {
    return (secrets_keys_config){book_kit_dir(), core_str_from_cstr(book_kit_name), simrng_port(&book_kit_random), book_kit_rules,
                                 sizeof book_kit_rules / sizeof book_kit_rules[0]};
}

bool book_kit_disk_clear(void) {
    simrng_seed(&book_kit_random, 41);
    return simfs_init(&book_kit_files, (simfs_storage){book_kit_memory, sizeof book_kit_memory}, BOOK_KIT_FILES, BOOK_KIT_DATA);
}

bool book_kit_disk_put(const void *bytes, size_t len) {
    ports_kfs_t dir = book_kit_dir();
    return dir.ops->replace(dir.ctx, core_str_from_cstr(book_kit_name), (ports_bytes_t){bytes, len}, 0600) == PORTS_KFS_OK;
}

bool book_kit_disk_empty(void) {
    uint16_t mode = 0;
    return !simfs_mode(&book_kit_files, core_str_from_cstr(book_kit_name), &mode);
}

bool book_kit_disk_take(uint8_t *bytes) {
    ports_kfs_t dir = book_kit_dir();
    size_t len = 0;
    memset(bytes, 0, KEYBOOK_FILE_BYTES);
    return dir.ops->read_all(dir.ctx, core_str_from_cstr(book_kit_name), (ports_room_t){bytes, KEYBOOK_FILE_BYTES}, &len) == PORTS_KFS_OK;
}

secrets_rc book_kit_reopen(void) {
    secrets_keys_config config = book_kit_config();
    if (kit_load(book_kit_credentials) != SECRETS_OK || !kit_reset_why(KIT_WHY_BYTES)) {
        return SECRETS_E_ARG;
    }
    return secrets_keys_open(kit_store(), &config, kit_why());
}

bool book_kit_fresh(void) { return book_kit_disk_clear() && book_kit_reopen() == SECRETS_OK; }

secrets_key_rc secrets_book_kit_apply(secrets_key_kind kind, uint32_t number, const char *value) {
    secrets_change change = {kind, number, core_str_from_cstr(value), 6, 1700000000};
    return secrets_key_change(kit_store(), &change, &book_kit_fact);
}

secrets_key_rc secrets_book_kit_set(uint32_t number, const char *value) { return secrets_book_kit_apply(SECRETS_KEY_SET, number, value); }

const keybook_fact *book_kit_facts(void) { return &book_kit_fact; }

const keybook_row *book_kit_row(const char *name) {
    const keybook *book = &kit_store()->keys.book;
    for (size_t index = 0; index < book->count && index < KEYBOOK_KEYS; index++) {
        core_str_t held = {book->rows[index].name, book->rows[index].name_len};
        if (core_str_eq(held, core_str_from_cstr(name))) {
            return &book->rows[index];
        }
    }
    return NULL;
}

size_t book_kit_count(const char *needle) {
    core_str_t left = {(const char *)kit_store(), sizeof *kit_store()};
    core_str_t wanted = core_str_from_cstr(needle);
    size_t found = 0;
    size_t place = core_str_find(left, wanted);
    while (place != CORE_NPOS) {
        found++;
        left = (core_str_t){left.ptr + place + 1u, left.len - place - 1u};
        place = core_str_find(left, wanted);
    }
    return found;
}

bool book_kit_scratch_zero(void) {
    const secrets_keys *keys = &kit_store()->keys;
    const unsigned char *draft = (const unsigned char *)&keys->draft;
    unsigned char seen = 0;
    for (size_t index = 0; index < sizeof keys->draft; index++) {
        seen |= draft[index];
    }
    for (size_t index = 0; index < sizeof keys->file; index++) {
        seen |= keys->file[index];
    }
    return seen == 0;
}
