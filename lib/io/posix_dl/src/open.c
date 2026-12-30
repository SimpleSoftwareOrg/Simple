#include "lib/io/posix_dl/posix_dl.h"

#include <string.h>

#include "lib/io/posix_dl/src/steps.h"
#include "lib/io/posix_dl/src/sys.h"

static const char *const result_names[] = {"ok",   "arg",    "static",  "copy", "size", "digest",
                                           "shape", "load", "symbol", "numbers", "close"};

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

static bool order_whole(const pdl_order *order) {
    return order != NULL && order->source >= 0 && order->digest != NULL && order->symbol != NULL &&
           order->symbol[0] != '\0' && order->numbers != NULL && order->number_count > 0;
}

pdl_result pdl_open(pdl_file *file, const pdl_order *order) {
    if (file == NULL || !order_whole(order)) return PDL_ARG;
    return pdl_steps(file, order, pdl_sys_has_loader());
}

pdl_result pdl_close(pdl_file *file) {
    if (file == NULL || file->handle == NULL) return PDL_ARG;
    return pdl_step_end(file, PDL_OK);
}
