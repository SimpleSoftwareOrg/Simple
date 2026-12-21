#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "tools/deskimage/deskimage.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static deskimage_work deskimage_fuzz_work;
static char deskimage_fuzz_input[DESKIMAGE_MAX_PLAYBOOK_BYTES];

static void deskimage_fuzz_require(bool holds) {
    if (!holds) {
        abort();
    }
}

static void deskimage_fuzz_check_hosts(const deskimage_work *work) {
    deskimage_fuzz_require(work->hosts.count >= 1u && work->hosts.count <= 8u);
    for (uint32_t index = 0; index < work->hosts.count; index++) {
        const deskimage_host_entry *entry = &work->hosts.entries[index];
        deskimage_fuzz_require(entry->length >= 4u && entry->length <= 128u);
        deskimage_fuzz_require(memchr(entry->name, '.', entry->length) != NULL);
    }
}

static void deskimage_fuzz_check_parse(size_t size) {
    size_t source_size = size > DESKIMAGE_MAX_PLAYBOOK_BYTES ? DESKIMAGE_MAX_PLAYBOOK_BYTES + 1u : size;
    deskimage_source source = {deskimage_fuzz_input, source_size, "fuzz"};
    bool parsed = deskimage_parse_playbook(&deskimage_fuzz_work, &source);
    if (parsed) {
        deskimage_fuzz_require(!deskimage_fuzz_work.error.set);
        deskimage_fuzz_check_hosts(&deskimage_fuzz_work);
    } else {
        deskimage_fuzz_require(deskimage_fuzz_work.error.set);
        deskimage_fuzz_require(deskimage_fuzz_work.error.text[0] != '\0');
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t copy_size = size < sizeof deskimage_fuzz_input ? size : sizeof deskimage_fuzz_input;
    if (copy_size > 0u) {
        memcpy(deskimage_fuzz_input, data, copy_size);
    }
    deskimage_work_reset(&deskimage_fuzz_work);
    deskimage_fuzz_check_parse(size);
    deskimage_work_reset(&deskimage_fuzz_work);
    core_str_t candidate = {deskimage_fuzz_input, copy_size};
    bool valid = deskimage_validate_hostname(&deskimage_fuzz_work, candidate);
    if (valid) {
        deskimage_fuzz_require(copy_size >= 4u && copy_size <= 128u);
    } else {
        deskimage_fuzz_require(deskimage_fuzz_work.error.set);
    }
    return 0;
}
