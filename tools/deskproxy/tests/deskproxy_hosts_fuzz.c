#include <stdlib.h>
#include <string.h>

#include "tools/deskproxy/deskproxy.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static deskproxy_hosts fuzz_hosts;
static char fuzz_text[DESKPROXY_HOSTS_FILE_BYTES];

static void fuzz_require(bool holds) {
    if (!holds) {
        abort();
    }
}

static void fuzz_row(const deskproxy_host *row) {
    char below[DESKPROXY_HOST_BYTES + 2] = "a.";
    core_str_t name = {row->name, row->length};
    fuzz_require(row->length >= 4u && row->length <= DESKPROXY_HOST_BYTES);
    fuzz_require(deskproxy_name_valid(name));
    fuzz_require(row->below || deskproxy_hosts_allow(&fuzz_hosts, name));
    memcpy(below + 2, row->name, row->length);
    if (row->below && row->length + 2u <= DESKPROXY_HOST_BYTES) {
        fuzz_require(deskproxy_hosts_allow(&fuzz_hosts, (core_str_t){below, row->length + 2u}));
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size > sizeof fuzz_text) {
        return 0;
    }
    if (size > 0u) {
        memcpy(fuzz_text, data, size);
    }
    bool taken = deskproxy_hosts_read(&fuzz_hosts, (core_str_t){fuzz_text, size});
    fuzz_require(fuzz_hosts.count <= DESKPROXY_HOSTS_MAX);
    fuzz_require(taken == (fuzz_hosts.count > 0u));
    fuzz_require(!deskproxy_hosts_allow(&fuzz_hosts, core_str_from_cstr("127.0.0.1")));
    for (uint32_t index = 0; index < fuzz_hosts.count; index++) {
        fuzz_row(&fuzz_hosts.rows[index]);
    }
    return 0;
}
