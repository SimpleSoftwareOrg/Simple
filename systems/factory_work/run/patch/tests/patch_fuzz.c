#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "systems/factory_work/run/patch/patch.h"

static const char good_patch[] =
    "diff --git a/a b/a\n"
    "new file mode 100644\n"
    "index 0000000..1111111\n"
    "--- /dev/null\n"
    "+++ b/a\n"
    "@@ -0,0 +1 @@\n"
    "+x\n";

static patch_sum g_first;
static patch_sum g_second;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) {
        abort();
    }
}

static void check_row(const char *line, size_t len) {
    size_t offset = 0;
    size_t spaces = 0;
    while (offset < len && spaces < 3) {
        if (line[offset] == ' ') {
            spaces += 1u;
        }
        offset += 1u;
    }
    require(spaces == 3);
    require(offset <= len);
    require(patch_path_ok(line + offset, len - offset));
    require(!patch_path_denied(line + offset, len - offset));
}

static void check_rows(const patch_sum *sum) {
    size_t offset = 0;
    while (offset < sum->rows_bytes) {
        const char *line = sum->rows + offset;
        size_t left = sum->rows_bytes - offset;
        const char *end = memchr(line, '\n', left);
        require(end != NULL);
        size_t len = (size_t)(end - line);
        check_row(line, len);
        offset += len + 1u;
    }
}

static void check_one(const uint8_t *data, size_t size) {
    uint8_t verdict = patch_check(data, size, &g_first);
    uint8_t again = patch_check(data, size, &g_second);
    require(verdict <= PATCH_BAD_MODE);
    require(verdict == again);
    require(memcmp(&g_first, &g_second, sizeof g_first) == 0);
    require(g_first.rows_bytes <= PATCH_ROWS_BYTES);
    require(g_first.files <= PATCH_FILES_MAX);
    if (verdict == PATCH_GOOD) {
        check_rows(&g_first);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    check_one((const uint8_t *)good_patch, sizeof good_patch - 1u);
    check_one(data, size);
    return 0;
}
