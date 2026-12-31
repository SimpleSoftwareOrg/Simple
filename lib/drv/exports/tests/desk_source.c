#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/exports/tests/desk.h"
#include "mbedtls/sha256.h"

enum { DESK_FIRST_LEN = 300, HASH_NAME_BYTES = 64, PAGE = 16, CAP_BYTES = 4 * 1024 * 1024 };

uint32_t desk_len;
uint32_t desk_told;
uint8_t desk_outcome;
uint32_t desk_made;
exports_ask desk_asked;
uint64_t desk_cap;
uint64_t desk_floor;

static unsigned char wanted[EXPORT_BYTES_LIMIT];
static unsigned char read_back[EXPORT_BYTES_LIMIT];

void desk_source_reset(void) {
    desk_len = DESK_FIRST_LEN;
    desk_told = 0;
    desk_outcome = EXPORT_OK;
    desk_made = 0;
    desk_cap = CAP_BYTES;
    desk_floor = 0;
    memset(&desk_asked, 0, sizeof desk_asked);
}

void desk_text(uint32_t case_id, unsigned char *bytes, uint32_t len) {
    static const char letters[] = "abcdefghijklmnopqrstuvwxyz\n";
    for (uint32_t index = 0; index < len; index++) {
        memcpy(&bytes[index], &letters[(case_id * 5u + index * 7u + (index >> 8)) % (sizeof letters - 1u)], 1);
    }
}

static uint8_t make(const void *context, const exports_ask *ask, exports_text *text) {
    const uint32_t *lost_case = context;
    desk_made++;
    desk_asked = *ask;
    if (ask->case_id == *lost_case) return EXPORT_NO_CASE;
    desk_text(ask->case_id, text->bytes, desk_len < text->capacity ? desk_len : text->capacity);
    text->len = desk_told != 0 ? desk_told : desk_len;
    return desk_outcome;
}

static const exports_source_ops desk_source_ops = {.make = make};

exports_source desk_source(void) {
    static const uint32_t lost_case = DESK_LOST_CASE;
    return (exports_source){.context = &lost_case, .ops = &desk_source_ops};
}

static void digest(const unsigned char *bytes, size_t len, uint8_t *hash) {
    (void)mbedtls_sha256(bytes, len, hash, 0);
}

void desk_hash(uint32_t case_id, uint32_t len, uint8_t *hash) {
    desk_text(case_id, wanted, len);
    digest(wanted, len, hash);
}

static void name_of(const uint8_t *hash, char *name) {
    static const char digits[] = "0123456789abcdef";
    for (uint32_t index = 0; index < EXPORT_HASH_BYTES; index++) {
        name[2 * index] = digits[hash[index] >> 4];
        name[2 * index + 1] = digits[hash[index] & 15u];
    }
}

static bool named_for_content(const ports_kfs_dirent_t *entry) {
    ports_kfs_t files = simfs_port(&desk_files);
    core_str_t key = {.ptr = entry->name, .len = entry->name_len};
    uint8_t hash[EXPORT_HASH_BYTES];
    char name[HASH_NAME_BYTES];
    size_t got = 0;
    if (entry->name_len != HASH_NAME_BYTES) return false;
    if (files.ops->read_all(files.ctx, key, (ports_room_t){read_back, sizeof read_back}, &got) != PORTS_KFS_OK) return false;
    digest(read_back, got, hash);
    name_of(hash, name);
    return memcmp(name, entry->name, sizeof name) == 0;
}

bool desk_holds(const uint8_t *hash, uint32_t case_id, uint32_t len) {
    static media_window window;
    size_t got = 0;
    desk_text(case_id, wanted, len);
    if (!media_part_read(&desk_store, hash, &window, &got)) return false;
    return got == len && memcmp(window.bytes, wanted, len) == 0;
}

desk_census desk_count(void) {
    static ports_kfs_dirent_t page[PAGE];
    ports_kfs_t files = simfs_port(&desk_files);
    desk_census census = {0, 0, 0};
    uint32_t count = 0;
    bool more = false;
    if (files.ops->list(files.ctx, (core_str_t){.ptr = "", .len = 0}, (ports_kfs_page_t){page, PAGE, &count, &more}) != PORTS_KFS_OK || more) {
        census.unsound++;
    }
    for (uint32_t index = 0; index < count; index++) {
        if (page[index].name_len > 5 && memcmp(page[index].name, "part-", 5) == 0) census.stagings++;
        else if (named_for_content(&page[index])) census.files++;
        else census.unsound++;
    }
    return census;
}

bool desk_fault(simfs_fault_kind_t kind, uint64_t arg) {
    simfs_fault_t fault = {.kind = kind, .arg = arg};
    return simfs_fault(&desk_files, &fault);
}
