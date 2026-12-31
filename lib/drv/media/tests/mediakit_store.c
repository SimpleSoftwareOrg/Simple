#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "lib/drv/media/tests/mediakit.h"
#include "mbedtls/sha256.h"

enum {
    STORAGE_BYTES = MEDIAKIT_FILES * 80 + MEDIAKIT_DATA_BYTES,
    LISTING = 32,
    NAME_HEX = 64,
    STAGING_BYTES = 16,
    SHA256_NOT_224 = 0,
    BYTE_SHIFT = 24
};

static const uint32_t SEED_STEP = 2654435761u;

media_store mediakit_store;
simfs_t mediakit_fs;
media_window mediakit_window;
unsigned char mediakit_body[MEDIA_PART_BYTES_MAX + 1];
media_stored mediakit_stored;

static _Alignas(16) unsigned char storage[STORAGE_BYTES];
static unsigned char compared[MEDIA_PART_BYTES_MAX + 1];
static char hash_text[NAME_HEX + 1];
static const char HEX_DIGITS[] = "0123456789abcdef";

bool mediakit_start(size_t part_bytes, uint64_t reserve_bytes) {
    media_store_config config;
    if (!simfs_init(&mediakit_fs, (simfs_storage){storage, sizeof storage}, MEDIAKIT_FILES, MEDIAKIT_DATA_BYTES)) return false;
    config = (media_store_config){.files = simfs_port(&mediakit_fs), .reserve_bytes = reserve_bytes,
                                  .cap_bytes = MEDIAKIT_CAP_BYTES, .part_bytes = part_bytes};
    return media_store_init(&mediakit_store, &config);
}

ports_kfs_t mediakit_files(void) {
    return simfs_port(&mediakit_fs);
}

void mediakit_fill(unsigned char *bytes, size_t len, uint32_t seed) {
    uint32_t state = seed;
    for (size_t index = 0; index < len; index++) {
        state = state * SEED_STEP + 1u;
        bytes[index] = state >> BYTE_SHIFT;
    }
}

void mediakit_let(uint32_t upload) {
    media_release(&mediakit_store, upload);
    if (mediakit_store.promised[0].upload != 0) media_release(&mediakit_store, mediakit_store.promised[0].upload);
    mediakit_store.promised[0] = (media_promise){.bytes = MEDIA_TOTAL_BYTES_MAX, .upload = upload};
}

media_outcome mediakit_write(uint32_t upload, uint32_t part, size_t len, uint32_t seed) {
    mediakit_fill(mediakit_body, len, seed);
    mediakit_let(upload);
    return media_part_write(&mediakit_store, (media_part_id){.upload = upload, .part = part}, mediakit_body, len);
}

bool mediakit_exists(core_str_t name) {
    size_t size = 0;
    ports_kfs_t files = mediakit_files();
    ports_kfs_err_t probe = files.ops->read_all(files.ctx, name, (ports_room_t){NULL, 0}, &size);
    return probe == PORTS_KFS_OK || probe == PORTS_KFS_E_TOO_BIG;
}

core_str_t mediakit_staging_name(uint32_t upload, uint32_t part) {
    static char name[STAGING_BYTES + 1];
    memcpy(name, "part-", 5u);
    for (uint32_t index = 0; index < 8u; index++) name[5u + index] = HEX_DIGITS[(upload >> (28u - 4u * index)) & 15u];
    name[13] = '-';
    name[14] = HEX_DIGITS[(part >> 4u) & 15u];
    name[15] = HEX_DIGITS[part & 15u];
    name[16] = '\0';
    return (core_str_t){.ptr = name, .len = STAGING_BYTES};
}

bool mediakit_staging_exists(uint32_t upload, uint32_t part) {
    return mediakit_exists(mediakit_staging_name(upload, part));
}

bool mediakit_holds(core_str_t name, const unsigned char *bytes, size_t len) {
    size_t got = 0;
    ports_kfs_t files = mediakit_files();
    if (files.ops->read_all(files.ctx, name, (ports_room_t){compared, sizeof compared}, &got) != PORTS_KFS_OK) return false;
    return got == len && memcmp(compared, bytes, len) == 0;
}

core_str_t mediakit_hash_name(const unsigned char *hash) {
    for (uint32_t index = 0; index < MEDIA_HASH_BYTES; index++) {
        hash_text[2u * index] = HEX_DIGITS[hash[index] >> 4u];
        hash_text[2u * index + 1u] = HEX_DIGITS[hash[index] & 15u];
    }
    hash_text[NAME_HEX] = '\0';
    return (core_str_t){.ptr = hash_text, .len = NAME_HEX};
}

void mediakit_digest(const unsigned char *bytes, size_t len, unsigned char *hash) {
    static const unsigned char nothing[1] = {0};
    if (mbedtls_sha256(len == 0 ? nothing : bytes, len, hash, SHA256_NOT_224) != 0) memset(hash, 0, MEDIA_HASH_BYTES);
}

bool mediakit_final_holds(const unsigned char *hash, const unsigned char *bytes, size_t len) {
    return mediakit_holds(mediakit_hash_name(hash), bytes, len);
}

static bool hex_name(const ports_kfs_dirent_t *entry) {
    if (entry->name_len != NAME_HEX) return false;
    for (uint32_t index = 0; index < NAME_HEX; index++) {
        if (strchr(HEX_DIGITS, entry->name[index]) == NULL) return false;
    }
    return true;
}

static bool final_sound(const ports_kfs_dirent_t *entry) {
    unsigned char hash[MEDIA_HASH_BYTES];
    size_t got = 0;
    ports_kfs_t files = mediakit_files();
    core_str_t name = {.ptr = entry->name, .len = entry->name_len};
    if (files.ops->read_all(files.ctx, name, (ports_room_t){compared, sizeof compared}, &got) != PORTS_KFS_OK) return false;
    mediakit_digest(compared, got, hash);
    return memcmp(mediakit_hash_name(hash).ptr, entry->name, NAME_HEX) == 0;
}

static void count_entry(const ports_kfs_dirent_t *entry, mediakit_census *census) {
    if (hex_name(entry)) {
        census->finals++;
        census->final_bytes += entry->size;
        if (!final_sound(entry)) census->unsound++;
        return;
    }
    if (entry->name_len == STAGING_BYTES && memcmp(entry->name, "part-", 5u) == 0) {
        census->stagings++;
        return;
    }
    census->others++;
}

mediakit_census mediakit_count(void) {
    static ports_kfs_dirent_t listing[LISTING];
    mediakit_census census = {.finals = 0};
    ports_kfs_t files = mediakit_files();
    char after[PORTS_KFS_NAME_MAX + 1] = {0};
    bool more = true;
    while (more) {
        uint32_t count = 0;
        if (files.ops->list(files.ctx, (core_str_t){.ptr = after, .len = strlen(after)}, (ports_kfs_page_t){listing, LISTING, &count, &more}) !=
            PORTS_KFS_OK) {
            census.unsound++;
            return census;
        }
        for (uint32_t index = 0; index < count; index++) count_entry(&listing[index], &census);
        if (count == 0) return census;
        memcpy(after, listing[count - 1u].name, listing[count - 1u].name_len + 1u);
    }
    return census;
}

bool mediakit_put_file(core_str_t name, const unsigned char *bytes, size_t len) {
    ports_kfs_t files = mediakit_files();
    return files.ops->replace(files.ctx, name, (ports_bytes_t){bytes, len}, MEDIA_FILE_MODE) == PORTS_KFS_OK;
}

bool mediakit_fault(simfs_fault_kind_t kind, uint64_t arg) {
    simfs_fault_t fault = {.kind = kind, .arg = arg};
    return simfs_fault(&mediakit_fs, &fault);
}
