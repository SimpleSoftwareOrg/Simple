#include <string.h>

#include "lib/drv/secrets/tests/secrets_fuzz_book.h"
#include "lib/drv/secrets/tests/secrets_fuzz_model.h"
#include "lib/sim/simfs/simfs.h"
#include "lib/sim/simrng/simrng.h"

enum {
    FUZZ_BOOK_STEPS = 6,
    FUZZ_BOOK_FILES = 2,
    FUZZ_BOOK_DATA = 3 * KEYBOOK_FILE_BYTES,
    FUZZ_BOOK_DISK = FUZZ_BOOK_FILES * 1024 + FUZZ_BOOK_DATA,
    FUZZ_BOOK_LONG = KEYBOOK_VALUE_MAX + 1
};

typedef enum { FUZZ_BOOK_ABSENT, FUZZ_BOOK_GOOD, FUZZ_BOOK_BROKEN } fuzz_book_disk;

typedef struct fuzz_book_key {
    bool held;
    size_t current_len;
    size_t previous_len;
    char current[KEYBOOK_VALUE_MAX];
    char previous[KEYBOOK_VALUE_MAX];
} fuzz_book_key;

typedef struct fuzz_book_model {
    secrets_book_state state;
    fuzz_book_disk disk;
    size_t broken_at;
    size_t steps;
    fuzz_book_key keys[FUZZ_BOOK_RULES];
    size_t parked_at;
    fuzz_book_key parked;
} fuzz_book_model;

static const char fuzz_book_name[] = "keys.book";

static const keybook_rule fuzz_book_rules[FUZZ_BOOK_RULES] = {
    {3, 2, KEYBOOK_FORM_LONG_KEY, 1, "ALPHA", {"api.example.com", "a.example", NULL, NULL}, "Fuzz", "Alpha", ""},
    {1, 1, KEYBOOK_FORM_NUMBER, 2, "PIN", {"api.example.com", NULL, NULL, NULL}, "Fuzz", "Pin", ""},
    {8, 0, KEYBOOK_FORM_SHORT_SECRET, 0, "LOCAL", {NULL, NULL, NULL, NULL}, "Fuzz", "Local", ""},
    {5, 1, KEYBOOK_FORM_LONG_KEY, 1, "V_KEY", {"login.example", NULL, NULL, NULL}, "Fuzz", "Key", ""},
    {32, 0, KEYBOOK_FORM_LONG_KEY, 0, "SECRET", {NULL, NULL, NULL, NULL}, "Fuzz", "Secret", ""},
    {2, 1, KEYBOOK_FORM_BOT_TOKEN, 2, "A", {"example.com", NULL, NULL, NULL}, "Fuzz", "Token", ""},
};

static fuzz_book_model book_model;
static simfs_t book_disk;
static _Alignas(16) unsigned char book_disk_memory[FUZZ_BOOK_DISK];
static uint8_t book_file[KEYBOOK_FILE_BYTES];
static simrng_t book_random;
static char book_long[FUZZ_BOOK_LONG];

void fuzz_book_close(void) { book_model.state = SECRETS_BOOK_CLOSED; }

void fuzz_book_begin(void) {
    memset(&book_model, 0, sizeof book_model);
    memset(book_long, 'k', sizeof book_long);
    simrng_seed(&book_random, 5);
    secrets_fuzz_require(simfs_init(&book_disk, (simfs_storage){book_disk_memory, sizeof book_disk_memory}, FUZZ_BOOK_FILES, FUZZ_BOOK_DATA));
}

static size_t fuzz_book_named(core_str_t name) {
    for (size_t index = 0; index < FUZZ_BOOK_RULES; index++) {
        if (core_str_eq(core_str_from_cstr(fuzz_book_rules[index].name), name)) {
            return index;
        }
    }
    return FUZZ_BOOK_RULES;
}

bool fuzz_book_covers(core_str_t name) {
    size_t index = fuzz_book_named(name);
    if (index == FUZZ_BOOK_RULES || book_model.state == SECRETS_BOOK_CLOSED) {
        return false;
    }
    return book_model.state == SECRETS_BOOK_UNUSABLE || book_model.keys[index].held;
}

static core_str_t fuzz_book_current(size_t index) {
    const fuzz_book_key *key = &book_model.keys[index];
    bool silent = key->current_len == 0 || book_model.state == SECRETS_BOOK_UNUSABLE;
    return silent ? (core_str_t){NULL, 0} : (core_str_t){key->current, key->current_len};
}

core_str_t fuzz_book_local(core_str_t name) {
    size_t index = fuzz_book_named(name);
    return fuzz_book_rules[index].host_count == 0 ? fuzz_book_current(index) : (core_str_t){NULL, 0};
}

core_str_t fuzz_book_for_host(core_str_t name, core_str_t host) {
    size_t index = fuzz_book_named(name);
    for (uint32_t place = 0; place < fuzz_book_rules[index].host_count; place++) {
        if (model_same_host(host, core_str_from_cstr(fuzz_book_rules[index].hosts[place]))) {
            return fuzz_book_current(index);
        }
    }
    return (core_str_t){NULL, 0};
}

core_str_t fuzz_book_at(core_str_t host, size_t *left) {
    for (size_t index = 0; index < FUZZ_BOOK_RULES; index++) {
        core_str_t name = core_str_from_cstr(fuzz_book_rules[index].name);
        core_str_t value = fuzz_book_covers(name) ? fuzz_book_for_host(name, host) : (core_str_t){NULL, 0};
        if (value.ptr == NULL) {
            continue;
        }
        if (*left == 0) {
            return value;
        }
        (*left)--;
    }
    return (core_str_t){NULL, 0};
}

static secrets_rc fuzz_book_model_open(void) {
    if (book_model.state == SECRETS_BOOK_UNSURE && book_model.disk != FUZZ_BOOK_ABSENT) {
        book_model.keys[book_model.parked_at] = book_model.parked;
    }
    if (book_model.disk == FUZZ_BOOK_BROKEN) {
        book_model.state = SECRETS_BOOK_UNUSABLE;
        return SECRETS_E_FILE;
    }
    if (book_model.disk == FUZZ_BOOK_ABSENT) {
        memset(book_model.keys, 0, sizeof book_model.keys);
    }
    book_model.state = SECRETS_BOOK_READY;
    for (size_t index = 0; index < FUZZ_BOOK_RULES; index++) {
        model_drop_taken(&fuzz_book_rules[index]);
    }
    return SECRETS_OK;
}

static secrets_key_rc fuzz_book_model_bring(fuzz_book_key *key, core_str_t value) {
    if (key->current_len == value.len && memcmp(key->current, value.ptr, value.len) == 0) {
        return SECRETS_KEY_E_SAME;
    }
    memcpy(key->previous, key->current, sizeof key->previous);
    key->previous_len = key->current_len;
    memset(key->current, 0, sizeof key->current);
    memcpy(key->current, value.ptr, value.len);
    key->current_len = value.len;
    key->held = true;
    return SECRETS_KEY_OK;
}

static secrets_key_rc fuzz_book_model_back(fuzz_book_key *key) {
    static fuzz_book_key kept;
    if (key->previous_len == 0) {
        return SECRETS_KEY_E_ABSENT;
    }
    kept = *key;
    memcpy(key->current, kept.previous, sizeof key->current);
    memcpy(key->previous, kept.current, sizeof key->previous);
    key->current_len = kept.previous_len;
    key->previous_len = kept.current_len;
    return SECRETS_KEY_OK;
}

static secrets_key_rc fuzz_book_model_remove(fuzz_book_key *key) {
    if (!key->held) {
        return SECRETS_KEY_E_ABSENT;
    }
    if (key->current_len == 0 && key->previous_len == 0) {
        return SECRETS_KEY_E_SAME;
    }
    memset(key, 0, sizeof *key);
    key->held = true;
    return SECRETS_KEY_OK;
}

static secrets_key_rc fuzz_book_model_apply(size_t index, const secrets_change *change) {
    fuzz_book_key *key = &book_model.keys[index];
    core_str_t name = core_str_from_cstr(fuzz_book_rules[index].name);
    if (change->kind == SECRETS_KEY_BACK) {
        return fuzz_book_model_back(key);
    }
    if (change->kind == SECRETS_KEY_REMOVE) {
        return fuzz_book_model_remove(key);
    }
    if (change->kind == SECRETS_KEY_RENEW && (key->held ? key->current_len : model_value(name).len) == 0) {
        return SECRETS_KEY_E_ABSENT;
    }
    return fuzz_book_model_bring(key, change->value);
}

static bool fuzz_book_brings(secrets_key_kind kind) { return kind == SECRETS_KEY_SET || kind == SECRETS_KEY_RENEW; }

static bool fuzz_book_shaped(const secrets_change *change) {
    if (change->kind == SECRETS_KEY_BACK || change->kind == SECRETS_KEY_REMOVE) {
        return change->value.len == 0;
    }
    return fuzz_book_brings(change->kind);
}

static secrets_key_rc fuzz_book_model_refusal(size_t index, const secrets_change *change) {
    if (book_model.state == SECRETS_BOOK_CLOSED || !fuzz_book_shaped(change)) {
        return SECRETS_KEY_E_ARG;
    }
    if (index >= FUZZ_BOOK_RULES) {
        return SECRETS_KEY_E_RULE;
    }
    if (fuzz_book_brings(change->kind) && !keybook_form_ok(&fuzz_book_rules[index], change->value)) {
        return SECRETS_KEY_E_FORM;
    }
    if (book_model.state == SECRETS_BOOK_UNSURE) {
        return SECRETS_KEY_E_FILE;
    }
    if (book_model.state != SECRETS_BOOK_READY && fuzz_book_model_open() != SECRETS_OK) {
        return SECRETS_KEY_E_FILE;
    }
    return SECRETS_KEY_OK;
}

static bool fuzz_book_never_written(void) {
    for (size_t index = 0; index < FUZZ_BOOK_RULES; index++) {
        if (book_model.keys[index].held) {
            return false;
        }
    }
    return true;
}

static secrets_key_rc fuzz_book_model_fail(size_t index, const fuzz_book_key *kept) {
    book_model.keys[index] = *kept;
    if (book_model.disk == FUZZ_BOOK_GOOD || (book_model.disk == FUZZ_BOOK_ABSENT && fuzz_book_never_written())) {
        return SECRETS_KEY_E_FILE;
    }
    book_model.parked_at = index;
    book_model.parked = *kept;
    memset(&book_model.keys[index], 0, sizeof book_model.keys[index]);
    book_model.keys[index].held = true;
    book_model.state = SECRETS_BOOK_UNSURE;
    model_drop_taken(&fuzz_book_rules[index]);
    return SECRETS_KEY_E_UNSURE;
}

static secrets_key_rc fuzz_book_model_change(size_t index, const secrets_change *change, bool fails) {
    static fuzz_book_key kept;
    secrets_key_rc result = fuzz_book_model_refusal(index, change);
    if (result != SECRETS_KEY_OK) {
        return result;
    }
    kept = book_model.keys[index];
    result = fuzz_book_model_apply(index, change);
    if (result == SECRETS_KEY_OK && fails) {
        return fuzz_book_model_fail(index, &kept);
    }
    if (result == SECRETS_KEY_OK) {
        book_model.disk = FUZZ_BOOK_GOOD;
        model_drop_taken(&fuzz_book_rules[index]);
    }
    return result;
}

static bool fuzz_book_same(core_str_t got, core_str_t want) {
    return got.len == want.len && (got.ptr == NULL) == (want.ptr == NULL) && (want.len == 0 || memcmp(got.ptr, want.ptr, want.len) == 0);
}

static void fuzz_book_check_host(const secrets *store, core_str_t host) {
    for (uint16_t position = 0; position <= SECRETS_KEYS + FUZZ_BOOK_RULES; position++) {
        core_str_t want = model_for_host_at(host, position);
        secrets_fuzz_require(fuzz_book_same(secrets_for_host_at(store, host, position), want));
        if (want.ptr == NULL) {
            return;
        }
    }
}

static void fuzz_book_check(const secrets *store) {
    static const keybook blank;
    static const uint8_t blank_file[KEYBOOK_FILE_BYTES];
    secrets_fuzz_require(store->keys.state == book_model.state);
    secrets_fuzz_require(memcmp(&store->keys.draft, &blank, sizeof blank) == 0);
    secrets_fuzz_require(memcmp(store->keys.file, blank_file, sizeof blank_file) == 0);
    for (size_t index = 0; index < FUZZ_BOOK_RULES; index++) {
        const keybook_rule *rule = &fuzz_book_rules[index];
        core_str_t name = core_str_from_cstr(rule->name);
        secrets_fuzz_require(fuzz_book_same(secrets_local(store, name), secrets_model_local(name)));
        for (uint32_t place = 0; place < rule->host_count; place++) {
            core_str_t host = core_str_from_cstr(rule->hosts[place]);
            secrets_fuzz_require(fuzz_book_same(secrets_for_host(store, name, host), model_for_host(name, host)));
            fuzz_book_check_host(store, host);
        }
    }
}

static void fuzz_book_check_facts(const secrets *store, size_t index, const keybook_fact *told) {
    const fuzz_book_key *key = &book_model.keys[index];
    keybook_fact facts;
    secrets_fuzz_require(secrets_key_facts(store, fuzz_book_rules[index].number, &facts) == SECRETS_KEY_OK);
    secrets_fuzz_require(facts.set == (key->current_len > 0) && facts.has_previous == (key->previous_len > 0));
    secrets_fuzz_require(facts.change == told->change && facts.change == store->keys.book.changes);
}

static core_str_t fuzz_book_choice(size_t choice) {
    static const char *const texts[] = {"", "fake-long-key-value-one", "fake-long-key-value-two", "123456789012345678",
                                        "123456:abcdefghijklmnopqrstuvwxyz-0123456789", "fake key with a blank"};
    size_t count = sizeof texts / sizeof texts[0];
    if (choice < count) {
        return core_str_from_cstr(texts[choice]);
    }
    return (core_str_t){book_long, choice == count ? KEYBOOK_VALUE_MAX : FUZZ_BOOK_LONG};
}

static secrets_change fuzz_book_asked(size_t index, const unsigned char *operation) {
    static const secrets_key_kind kinds[5] = {[1] = SECRETS_KEY_SET, [2] = SECRETS_KEY_BACK, [3] = SECRETS_KEY_REMOVE, [4] = SECRETS_KEY_RENEW};
    secrets_change change = {kinds[operation[1] % 5u], 6, fuzz_book_choice(operation[0] / 10u % 8u), 4, operation[2]};
    if (index < FUZZ_BOOK_RULES) {
        change.number = fuzz_book_rules[index].number;
    }
    if (!fuzz_book_brings(change.kind) && operation[2] < 250u) {
        change.value.len = 0;
    }
    return change;
}

static void fuzz_book_change(secrets *store, const unsigned char *operation) {
    size_t index = operation[2] % (FUZZ_BOOK_RULES + 1u);
    bool fails = operation[1] / 5u % 4u == 3u;
    secrets_change change = fuzz_book_asked(index, operation);
    secrets_key_rc want = fuzz_book_model_change(index, &change, fails);
    keybook_fact facts;
    secrets_fuzz_require(!fails || simfs_fault(&book_disk, &(simfs_fault_t){SIMFS_FAULT_RENAME_IO, 1}));
    secrets_fuzz_require(secrets_key_change(store, &change, &facts) == want);
    secrets_fuzz_require(simfs_fault(&book_disk, &(simfs_fault_t){SIMFS_FAULT_NONE, 0}));
    if (want == SECRETS_KEY_OK) {
        fuzz_book_check_facts(store, index, &facts);
    }
}

static void fuzz_book_break(size_t place) {
    ports_kfs_t dir = simfs_port(&book_disk);
    core_str_t name = core_str_from_cstr(fuzz_book_name);
    size_t len = 0;
    if (book_model.disk == FUZZ_BOOK_ABSENT) {
        return;
    }
    secrets_fuzz_require(dir.ops->read_all(dir.ctx, name, (ports_room_t){book_file, sizeof book_file}, &len) == PORTS_KFS_OK && len == sizeof book_file);
    book_model.broken_at = book_model.disk == FUZZ_BOOK_GOOD ? place : book_model.broken_at;
    book_file[book_model.broken_at] ^= 0x20u;
    book_model.disk = book_model.disk == FUZZ_BOOK_GOOD ? FUZZ_BOOK_BROKEN : FUZZ_BOOK_GOOD;
    secrets_fuzz_require(dir.ops->replace(dir.ctx, name, (ports_bytes_t){book_file, len}, 0600) == PORTS_KFS_OK);
}

static secrets_rc fuzz_book_open_real(secrets *store) {
    static char why_room[256];
    core_buf_t why;
    secrets_keys_config config = {simfs_port(&book_disk), core_str_from_cstr(fuzz_book_name), simrng_port(&book_random), fuzz_book_rules,
                                  FUZZ_BOOK_RULES};
    secrets_fuzz_require(core_buf_init(&why, why_room, sizeof why_room));
    return secrets_keys_open(store, &config, &why);
}

static void fuzz_book_remove(void) {
    const ports_kfs_err_t said = simfs_remove(&book_disk, core_str_from_cstr(fuzz_book_name));
    secrets_fuzz_require(said == PORTS_KFS_OK || said == PORTS_KFS_E_NOT_FOUND);
    book_model.disk = FUZZ_BOOK_ABSENT;
}

static void fuzz_book_file(secrets *store, const unsigned char *operation) {
    switch (operation[1] % 4u) {
    case 0:
        fuzz_book_break(((size_t)operation[2] * 281u + operation[1]) % KEYBOOK_FILE_BYTES);
        break;
    case 1:
        fuzz_book_remove();
        break;
    default:
        secrets_fuzz_require(fuzz_book_open_real(store) == fuzz_book_model_open());
    }
}

void fuzz_book_step(secrets *store, const unsigned char *operation) {
    if (book_model.steps >= FUZZ_BOOK_STEPS) {
        return;
    }
    book_model.steps++;
    if (operation[0] % 10u == 8u) {
        fuzz_book_change(store, operation);
    } else {
        fuzz_book_file(store, operation);
    }
    fuzz_book_check(store);
}

void fuzz_book_scenario(secrets *store) {
    static const unsigned char steps[][3] = {
        {18, 1, 0}, {9, 2, 0},  {18, 1, 0}, {28, 16, 0}, {28, 1, 0}, {8, 2, 0},  {28, 4, 0},  {9, 0, 40},
        {38, 1, 1}, {9, 2, 0},  {9, 0, 9},  {9, 2, 0},   {18, 1, 0}, {9, 0, 0},  {18, 1, 0},  {48, 1, 5},
        {9, 0, 7},  {9, 2, 0},  {9, 1, 0},  {18, 1, 0},  {68, 1, 0}, {78, 1, 0}, {18, 1, 6},  {9, 0, 7},
        {28, 16, 0}, {18, 1, 0}, {9, 0, 7}, {9, 2, 0},  {28, 1, 0}, {8, 3, 0},
    };
    fuzz_book_begin();
    for (size_t index = 0; index < sizeof steps / sizeof steps[0]; index++) {
        book_model.steps = 0;
        fuzz_book_step(store, steps[index]);
    }
    secrets_fuzz_require(book_model.state == SECRETS_BOOK_READY && book_model.keys[0].held && book_model.keys[0].current_len == 0);
}
