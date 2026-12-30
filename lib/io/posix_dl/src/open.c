#include "lib/io/posix_dl/posix_dl.h"

#include <string.h>

#include "lib/io/posix_dl/src/steps.h"
#include "lib/io/posix_dl/src/sys.h"

static const char *const result_names[] = {"ok",   "arg",    "static",  "copy", "size", "digest",
                                           "shape", "load", "symbol", "numbers", "close", "going"};

const char *pdl_result_name(pdl_result result) {
    size_t index = (size_t)result;
    return index < sizeof result_names / sizeof result_names[0] ? result_names[index] : "unknown";
}

static const char no_memory[] = ": Cannot allocate memory";

static bool says_no_memory(const char *reason) {
    const char *end = memchr(reason, '\0', PDL_REASON_CAP);
    size_t length = sizeof no_memory - 1u;
    return end != NULL && (size_t)(end - reason) >= length && memcmp(end - length, no_memory, length) == 0;
}

bool pdl_may_pass(const pdl_file *file, pdl_result result) {
    return result == PDL_COPY || (result == PDL_LOAD && file != NULL && says_no_memory(file->reason));
}

static bool names_whole(const pdl_order *order) {
    return order != NULL && order->digest != NULL && order->symbol != NULL && order->symbol[0] != '\0' &&
           order->numbers != NULL && order->number_count > 0;
}

pdl_result pdl_begin(pdl_file *file, const pdl_order *order) {
    if (file == NULL || !names_whole(order) || order->source < 0) return PDL_ARG;
    return pdl_steps(file, order, pdl_sys_has_loader());
}

pdl_result pdl_turn(pdl_file *file, const pdl_order *order) {
    pdl_result result;
    if (file == NULL || !names_whole(order) || file->size == 0 || file->handle != NULL) return PDL_ARG;
    result = pdl_step_hash(file);
    if (result == PDL_GOING) return result;
    if (result == PDL_OK) result = pdl_step_load(file, order);
    return result == PDL_OK ? PDL_OK : pdl_step_end(file, result);
}

pdl_result pdl_open(pdl_file *file, const pdl_order *order) {
    pdl_result result = pdl_begin(file, order);
    while (result == PDL_GOING) result = pdl_turn(file, order);
    return result;
}

pdl_result pdl_close(pdl_file *file) {
    if (file == NULL || file->handle == NULL) return PDL_ARG;
    return pdl_step_end(file, PDL_OK);
}
