#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/base/core/buf.h"
#include "lib/base/core/str.h"
#include "lib/view/diffrows/diffrows.h"
#include "lib/view/diffrows/tests/diffrows_kit.h"

enum { HEAD = 5, CONTEXTS = 13, KINDS = 8, LONG_RUN = 10, RAW = 1, BROKEN = 2, SAMPLES = 64, WINDOWS = 50 };
enum { OLD_OPEN = 4, NEW_OPEN = 8, BARE = 16 };

static diffrows g_rows;
static kit_change g_change;
static kit_file g_old;
static kit_file g_new;
static char g_room[KIT_CHANGE_BYTES];
static char g_tight[KIT_CHANGE_BYTES];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static void add_steps(uint8_t byte) {
    uint32_t choice = byte % KINDS;
    uint32_t lines = choice == KINDS - 1 ? LONG_RUN : 1;
    for (uint32_t line = 0; line < lines && g_change.count < KIT_STEPS; line++) {
        g_change.kinds[g_change.count] = choice == DIFFROWS_ADDED || choice == DIFFROWS_REMOVED ? (diffrows_kind)choice : DIFFROWS_SAME;
        g_change.words[g_change.count++] = byte / KINDS % KIT_WORDS;
    }
}

static core_str_t patch_of(const uint8_t *data, size_t size) {
    core_buf_t patch;
    size_t length;
    g_change.count = 0;
    g_change.context = data[1] % CONTEXTS;
    g_change.old_open = (data[0] & OLD_OPEN) != 0;
    g_change.new_open = (data[0] & NEW_OPEN) != 0;
    g_change.bare_blanks = (data[0] & BARE) != 0;
    for (size_t index = HEAD; index < size; index++) add_steps(data[index]);
    diffrows_kit_settle(&g_change);
    require(core_buf_init(&patch, g_room, sizeof g_room));
    diffrows_kit_write(&g_change, &patch);
    require(!core_buf_overflow(&patch));
    length = core_buf_len(&patch);
    memcpy(g_tight + sizeof g_tight - length, g_room, length);
    return (core_str_t){.ptr = g_tight + sizeof g_tight - length, .len = length};
}

static void check_rows(uint32_t size) {
    uint32_t stride = g_rows.row_count / SAMPLES + 1u;
    require(diffrows_kit_goes_back(&g_rows, stride));
    require(diffrows_kit_windows_fit(&g_rows, size));
}

static void check_all(core_str_t patch, uint32_t size) {
    diffrows_result result = diffrows_index(&g_rows, patch);
    require(result.answer == DIFFROWS_READ || g_rows.row_count == 0);
    check_rows(size);
    require(diffrows_kit_unfold_all(&g_rows) <= DIFFROWS_FOLDS);
    check_rows(size);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_str_t patch;
    if (size < HEAD) return 0;
    if ((data[0] & RAW) != 0) {
        check_all((core_str_t){.ptr = (const char *)data + HEAD, .len = size - HEAD}, data[1] % WINDOWS + WINDOWS);
        return 0;
    }
    patch = patch_of(data, size);
    if ((data[0] & BROKEN) != 0) {
        size_t place = ((size_t)data[2] << 8 | data[3]) % patch.len;
        g_tight[sizeof g_tight - patch.len + place] = (char)data[4];
        check_all(patch, data[1] % WINDOWS + WINDOWS);
        return 0;
    }
    diffrows_kit_file_of(&g_change, DIFFROWS_ADDED, &g_old);
    diffrows_kit_file_of(&g_change, DIFFROWS_REMOVED, &g_new);
    require(diffrows_index(&g_rows, patch).answer == DIFFROWS_READ);
    require(diffrows_kit_rows_fit(&g_rows, &g_old, &g_new));
    check_all(patch, data[1] % WINDOWS + 1u);
    require(diffrows_kit_rows_fit(&g_rows, &g_old, &g_new));
    return 0;
}
