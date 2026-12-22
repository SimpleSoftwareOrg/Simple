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

static const char *const pieces[] = {
    "diff --git a/x b/x\n", "diff --git a/run.sh b/run.sh\n", "diff --git a/.github/x b/.github/x\n",
    "diff --git a/x b/y\n", "new file mode 100644\n", "new file mode 100755\n", "new file mode 120000\n",
    "deleted file mode 100644\n", "old mode 100644\n", "new mode 100755\n", "new mode 100644\n",
    "new mode 120000\n", "index 1111111..2222222 100644\n", "index 1111111..2222222\n",
    "index 1111111..2222222 160000\n", "index 11111111111111111111111111111111111111111..2222222 100644\n",
    "similarity index 100%\n", "rename from x\n", "rename to y\n", "GIT binary patch\n",
    "--- a/x\n", "+++ b/x\n", "--- /dev/null\n", "+++ /dev/null\n", "--- a/run.sh\n", "+++ b/run.sh\n",
    "@@ -1 +1 @@\n", "@@ -0,0 +1 @@\n", "@@ -1 +0,0 @@\n", "@@ -1,2 +1,2 @@ text\n", "@@ -1,0 +1,0 @@\n",
    "-old\n", "+new\n", " same\n", "\\ No newline at end of file\n", "\\ x\n", "\n", "text\n"};

enum { PIECE_COUNT = sizeof pieces / sizeof pieces[0], PIECES_MOST = 256, PIECE_BYTES = 80 };

static uint8_t g_built[PIECES_MOST * PIECE_BYTES];
static patch_sum g_first;
static patch_sum g_second;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) {
        abort();
    }
}

static size_t check_letter(const char *line, size_t len) {
    require(len > 3);
    require(line[0] == 'A' || line[0] == 'D' || line[0] == 'M');
    if (line[1] == ' ') {
        return 1;
    }
    require(line[0] != 'D' && line[2] == 'x' && line[3] == ' ');
    require(line[1] == '+' || (line[0] == 'M' && line[1] == '-'));
    return 3;
}

static void check_row(const char *line, size_t len) {
    size_t offset = check_letter(line, len);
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

static void check_pieces(const uint8_t *data, size_t size) {
    size_t used = 0;
    for (size_t index = 0; index < size && index < PIECES_MOST; index++) {
        const char *piece = pieces[data[index] % PIECE_COUNT];
        size_t len = strlen(piece);
        require(len <= PIECE_BYTES);
        memcpy(g_built + used, piece, len);
        used += len;
    }
    check_one(g_built, used);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    check_pieces(data, size);
    check_one((const uint8_t *)good_patch, sizeof good_patch - 1u);
    check_one(data, size);
    return 0;
}
