#include "lib/io/posix_dl/src/steps.h"

#include <dlfcn.h>
#include <stdio.h>
#include <string.h>

#include "lib/io/posix_dl/src/alone.h"
#include "lib/io/posix_dl/src/place.h"
#include "lib/io/posix_dl/src/sys.h"

enum { PATH_CAP = 32 };

_Static_assert((int)PDL_DIGEST_BYTES == (int)SHA256_BYTES, "a digest is a SHA-256");

static void keep_reason(pdl_file *file) {
    const char *told = dlerror();
    const char *reason = told != NULL ? told : "the loader still knows a file of this name";
    size_t length = 0;
    while (length < PDL_REASON_CAP - 1u && reason[length] != '\0') {
        file->reason[length] = reason[length];
        length++;
    }
    file->reason[length] = '\0';
}

pdl_result pdl_step_copy(pdl_file *file, const pdl_order *order) {
    const char *label = order->label == NULL ? "part" : order->label;
    file->copy = pdl_sys_sealed_copy(order->source, label, PDL_FILE_MAX, &file->size);
    if (file->copy < 0) return PDL_COPY;
    return file->size == 0 || file->size > PDL_FILE_MAX ? PDL_SIZE : PDL_OK;
}

static void unmapped(pdl_file *file) {
    if (file->mapped != NULL) pdl_sys_unmap(file->mapped, file->size);
    file->mapped = NULL;
}

static bool mapped(pdl_file *file) {
    if (file->mapped != NULL) return true;
    file->mapped = pdl_sys_map(file->copy, file->size);
    sha256_steps_begin(&file->hash);
    return file->mapped != NULL;
}

pdl_result pdl_step_hash(pdl_file *file) {
    size_t left = file->size - file->hashed;
    size_t part = left < PDL_TURN_BYTES ? left : PDL_TURN_BYTES;
    if (!pdl_sys_is_sealed(file->copy, file->size)) return PDL_COPY;
    if (left == 0) return PDL_OK;
    if (!mapped(file)) return PDL_COPY;
    sha256_steps_add(&file->hash, file->mapped + file->hashed, part);
    file->hashed += part;
    return PDL_GOING;
}

static pdl_result compared(pdl_file *file, const pdl_order *order) {
    uint8_t found[SHA256_BYTES];
    pdl_result result = pdl_step_hash(file);
    while (result == PDL_GOING) result = pdl_step_hash(file);
    if (result != PDL_OK) return result;
    if (!sha256_steps_end(&file->hash, found)) return PDL_COPY;
    if (memcmp(found, order->digest, sizeof found) != 0) return PDL_DIGEST;
    return pdl_alone(file->mapped, file->size) ? PDL_OK : PDL_SHAPE;
}

static pdl_result checked(pdl_file *file, const pdl_order *order) {
    pdl_result result = compared(file, order);
    unmapped(file);
    return result;
}

static void *loaded(int32_t copy) {
    char path[PATH_CAP];
    int length = snprintf(path, sizeof path, "/proc/self/fd/%d", copy);
    if (length <= 0 || (size_t)length >= sizeof path) return NULL;
    void *known = dlopen(path, RTLD_NOW | RTLD_NOLOAD);
    if (known != NULL) {
        (void)dlclose(known);
        return NULL;
    }
    return pdl_place_open(copy, path);
}

pdl_result pdl_step_load(pdl_file *file, const pdl_order *order) {
    pdl_result result = checked(file, order);
    if (result != PDL_OK) return result;
    file->handle = loaded(file->copy);
    if (file->handle == NULL) {
        keep_reason(file);
        return PDL_LOAD;
    }
    size_t bytes = order->number_count * sizeof order->numbers[0];
    const void *table = dlsym(file->handle, order->symbol);
    if (table == NULL || !pdl_sys_is_table(file->handle, table, bytes)) return PDL_SYMBOL;
    memcpy(&file->found, table, sizeof file->found);
    if (memcmp(table, order->numbers, bytes) != 0) return PDL_NUMBERS;
    file->exported = table;
    return PDL_OK;
}

pdl_result pdl_step_end(pdl_file *file, pdl_result result) {
    pdl_span place;
    const bool is_placed = pdl_range(file, &place);
    file->exported = NULL;
    unmapped(file);
    if (file->handle != NULL && dlclose(file->handle) != 0) {
        keep_reason(file);
        return PDL_CLOSE;
    }
    if (is_placed) pdl_sys_never_again(place);
    if (file->copy >= 0) pdl_sys_drop(file->copy);
    file->handle = NULL;
    file->copy = -1;
    return result;
}

pdl_result pdl_steps(pdl_file *file, const pdl_order *order, bool has_loader) {
    *file = (pdl_file){.copy = -1};
    if (!has_loader) return PDL_STATIC;
    pdl_result result = pdl_step_copy(file, order);
    return result == PDL_OK ? PDL_GOING : pdl_step_end(file, result);
}
