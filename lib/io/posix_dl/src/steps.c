#include "lib/io/posix_dl/src/steps.h"

#include <string.h>

#include "lib/fmt/sha256/sha256.h"
#include "lib/io/posix_dl/src/alone.h"
#include "lib/io/posix_dl/src/sys.h"

_Static_assert((int)PDL_DIGEST_BYTES == (int)SHA256_BYTES, "a digest is a SHA-256");

static void keep_reason(pdl_file *file) {
    const char *reason = pdl_sys_reason();
    size_t length = 0;
    while (length < PDL_REASON_CAP - 1u && reason[length] != '\0') {
        file->reason[length] = reason[length];
        length++;
    }
    file->reason[length] = '\0';
}

pdl_result pdl_step_copy(pdl_file *file, const pdl_order *order) {
    file->copy = pdl_sys_sealed_copy(order->source, PDL_FILE_MAX, &file->size);
    if (file->copy < 0) return PDL_COPY;
    return file->size == 0 || file->size > PDL_FILE_MAX ? PDL_SIZE : PDL_OK;
}

pdl_result pdl_step_check(const pdl_file *file, const pdl_order *order) {
    uint8_t found[SHA256_BYTES];
    void *bytes = pdl_sys_map(file->copy, file->size);
    if (bytes == NULL) return PDL_COPY;
    bool hashed = sha256_of(bytes, file->size, found);
    bool alone = pdl_alone(bytes, file->size);
    pdl_sys_unmap(bytes, file->size);
    if (!hashed) return PDL_COPY;
    if (memcmp(found, order->digest, sizeof found) != 0) return PDL_DIGEST;
    return alone ? PDL_OK : PDL_SHAPE;
}

pdl_result pdl_step_load(pdl_file *file, const pdl_order *order) {
    file->handle = pdl_sys_load(file->copy);
    if (file->handle == NULL) {
        keep_reason(file);
        return PDL_LOAD;
    }
    size_t bytes = order->number_count * sizeof order->numbers[0];
    file->exported = pdl_sys_symbol(file->handle, order->symbol, bytes);
    if (file->exported == NULL) return PDL_SYMBOL;
    bool same = memcmp(file->exported, order->numbers, bytes) == 0;
    return same ? PDL_OK : PDL_NUMBERS;
}

pdl_result pdl_step_end(pdl_file *file, pdl_result result) {
    file->exported = NULL;
    if (file->handle != NULL && !pdl_sys_unload(file->handle)) {
        keep_reason(file);
        return PDL_CLOSE;
    }
    if (file->copy >= 0) pdl_sys_drop(file->copy);
    file->handle = NULL;
    file->copy = -1;
    return result;
}

pdl_result pdl_steps(pdl_file *file, const pdl_order *order, bool has_loader) {
    *file = (pdl_file){.copy = -1};
    if (!has_loader) return PDL_STATIC;
    pdl_result result = pdl_step_copy(file, order);
    if (result == PDL_OK) result = pdl_step_check(file, order);
    if (result == PDL_OK) result = pdl_step_load(file, order);
    return result == PDL_OK ? PDL_OK : pdl_step_end(file, result);
}
