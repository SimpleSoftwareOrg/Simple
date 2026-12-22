#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/drv/rootkeys/rootkeys.h"

enum { ROOT_KEYS_FUZZ_TEXTS = 5, ROOT_KEYS_FUZZ_BYTES = 8192 };

static char root_keys_fuzz_room[ROOT_KEYS_FUZZ_BYTES + 1];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void root_keys_fuzz_require(bool holds) {
    if (!holds) abort();
}

static void root_keys_fuzz_split(size_t len, core_str_t *texts) {
    size_t start = 0;
    uint32_t found = 0;
    for (size_t index = 0; index <= len && found < ROOT_KEYS_FUZZ_TEXTS; index++) {
        if (index < len && root_keys_fuzz_room[index] != '\n') continue;
        root_keys_fuzz_room[index] = '\0';
        texts[found] = (core_str_t){root_keys_fuzz_room + start, index - start};
        start = index + 1u;
        found++;
    }
}

static bool root_keys_fuzz_has(core_str_t text, const char *part) {
    return core_str_find(text, core_str_from_cstr(part)) != CORE_NPOS;
}

static void root_keys_fuzz_dir(core_str_t dir, core_str_t data_dir) {
    core_str_t rest = dir;
    root_keys_fuzz_require(dir.len >= 1 && dir.len <= 4096 && dir.ptr[0] == '/');
    root_keys_fuzz_require(!root_keys_fuzz_has(dir, "/../") && !root_keys_fuzz_has(dir, "/./"));
    root_keys_fuzz_require(!core_str_eq(dir, data_dir));
    if (!core_str_starts_with(dir, data_dir)) return;
    rest.ptr += data_dir.len;
    rest.len -= data_dir.len;
    root_keys_fuzz_require(rest.ptr[0] != '/' && data_dir.ptr[data_dir.len - 1u] != '/');
}

static void root_keys_fuzz_passed(const core_str_t *texts, const root_keys_verdict *verdict) {
    core_str_t audience = texts[3];
    root_keys_fuzz_require(verdict->dir_usable && verdict->port != 0 && verdict->port != 8080);
    root_keys_fuzz_require(core_str_starts_with(texts[2], core_str_from_cstr("https://")) && texts[2].len > 8 && texts[2].len <= 251);
    root_keys_fuzz_require(audience.len >= 1 && audience.len <= 128);
    root_keys_fuzz_require(!core_str_eq(audience, core_str_from_cstr("connector")));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    size_t len = size < ROOT_KEYS_FUZZ_BYTES ? size : ROOT_KEYS_FUZZ_BYTES;
    core_str_t texts[ROOT_KEYS_FUZZ_TEXTS] = {{NULL, 0}};
    root_keys_lines lines;
    root_keys_around around = {.issuer = core_str_from_cstr("https://issuer.example"),
                               .audience = core_str_from_cstr("connector"),
                               .ports = {8080, 0, 0}};
    root_keys_verdict verdict;
    if (len > 0) memcpy(root_keys_fuzz_room, data, len);
    root_keys_fuzz_split(len, texts);
    lines = (root_keys_lines){.dir = texts[0], .port = texts[1], .origin = texts[2], .audience = texts[3]};
    around.data_dir = texts[4].ptr;
    verdict = root_keys_judge(&lines, &around);
    if (verdict.dir_usable) root_keys_fuzz_dir(texts[0], core_str_from_cstr(around.data_dir));
    if (verdict.problem == NULL) root_keys_fuzz_passed(texts, &verdict);
    return 0;
}
