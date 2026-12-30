#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "lib/view/mockuppage/src/mockuppage_internal.h"

enum { DIGEST_BEFORE, DIGEST_NAME, DIGEST_TEXT, DIGEST_PARTS };

_Static_assert((size_t)MOCKUPPAGE_HASH_BYTES == (size_t)SHA256_BYTES, "a digest is a SHA-256");

static int digest_compare(core_str_t left, core_str_t right) {
    size_t shorter = left.len < right.len ? left.len : right.len;
    int order = shorter == 0 ? 0 : memcmp(left.ptr, right.ptr, shorter);
    if (order != 0 || left.len == right.len) return order;
    return left.len < right.len ? -1 : 1;
}

static const mockup_file *digest_after(const mockup_files *files, const mockup_file *last) {
    const mockup_file *next = NULL;
    for (uint32_t index = 0; index < files->count; index++) {
        const mockup_file *file = &files->rows[index];
        if (last != NULL && digest_compare(file->name, last->name) <= 0) continue;
        if (next == NULL || digest_compare(file->name, next->name) < 0) next = file;
    }
    return next;
}

static bool digest_add(uint8_t digest[MOCKUPPAGE_HASH_BYTES], const mockup_file *file) {
    uint8_t room[DIGEST_PARTS][MOCKUPPAGE_HASH_BYTES];
    memcpy(room[DIGEST_BEFORE], digest, sizeof room[DIGEST_BEFORE]);
    return sha256_of(file->name.ptr, file->name.len, room[DIGEST_NAME]) && sha256_of(file->text.ptr, file->text.len, room[DIGEST_TEXT]) &&
           sha256_of(room, sizeof room, digest);
}

bool mockuppage_digest(const mockup_files *files, uint8_t digest[MOCKUPPAGE_HASH_BYTES]) {
    const mockup_file *file = NULL;
    memset(digest, 0, MOCKUPPAGE_HASH_BYTES);
    if (files->count == 0 || files->count > MOCKUP_FILES_MAX) return false;
    for (uint32_t taken = 0; taken < files->count; taken++) {
        file = digest_after(files, file);
        if (file == NULL || !digest_add(digest, file)) return false;
    }
    return true;
}
