#include <stdlib.h>
#include <string.h>

#include "tools/deskproxy/deskproxy.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static char fuzz_head[DESKPROXY_HEAD_BYTES];

static void fuzz_require(bool holds) {
    if (!holds) {
        abort();
    }
}

static void fuzz_inside(core_str_t part, size_t size) {
    size_t offset = (size_t)(part.ptr - fuzz_head);
    fuzz_require(part.ptr >= fuzz_head && offset <= size && part.len <= size - offset);
    for (size_t index = 0; index < part.len; index++) {
        fuzz_require(part.ptr[index] > ' ' && part.ptr[index] <= '~');
    }
}

static void fuzz_log(const deskproxy_request *request) {
    char line[DESKPROXY_LINE_BYTES];
    const deskproxy_record record = {request->host, request->port, DESKPROXY_NOT_LISTED};
    size_t length = deskproxy_line_write(&record, 0, line, sizeof line);
    fuzz_require(length > 0u && line[length - 1u] == '\n');
    for (size_t index = 0; index + 1u < length; index++) {
        fuzz_require(line[index] >= ' ' && line[index] <= '~');
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    deskproxy_request request;
    if (size > sizeof fuzz_head) {
        return 0;
    }
    if (size > 0u) {
        memcpy(fuzz_head, data, size);
    }
    if (!deskproxy_request_read((core_str_t){fuzz_head, size}, &request)) {
        return 0;
    }
    fuzz_require(request.port != 0u);
    fuzz_inside(request.host, size);
    fuzz_log(&request);
    return 0;
}
