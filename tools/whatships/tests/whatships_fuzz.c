#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#include "tools/whatships/whatships.h"

enum { OUT_BYTES = 262144 };

static whatships_shot shot;
static whatships_shot other;
static whatships_change change;
static char out[OUT_BYTES];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static uint32_t lines_of(const uint8_t *data, size_t size) {
    uint32_t lines = 0;
    for (size_t index = 0; index < size; index++) lines += data[index] == '\n' ? 1u : 0u;
    return lines;
}

static void check_shot(uint32_t lines) {
    uint32_t rows = 2;
    uint32_t parts = 0;
    for (uint32_t index = 0; index < shot.app_count; index++) {
        const whatships_app *app = &shot.apps[index];
        require(app->first == parts && app->rooms > 0 && app->systems <= WHATSHIPS_SYSTEMS);
        parts += app->count;
        rows += 1u + app->rooms + app->count;
    }
    require(parts == shot.part_count && rows == lines);
}

static void check_walk(const whatships_shot *before, const whatships_shot *after, whatships_program expected) {
    whatships_walk walk = {.before = before, .after = after};
    uint32_t apps = 0;
    core_buf_t text;
    require(core_buf_init(&text, out, sizeof out));
    while (whatships_next(&walk, &change)) {
        require(change.program == expected && (expected != WHATSHIPS_SAME || change.folders_changed == 0));
        whatships_write(&change, &text);
        whatships_write_memory(&change, 1, &text);
        apps++;
    }
    require(apps == shot.app_count);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    const core_str_t text = {(const char *)data, size};
    const uint32_t lines = lines_of(data, size);
    const uint32_t refused = whatships_read(text, &shot);
    require(refused <= lines + 1u);
    if (refused != 0) return 0;
    check_shot(lines);
    memset(&other, 0, sizeof other);
    check_walk(&shot, &shot, WHATSHIPS_SAME);
    check_walk(&shot, &other, WHATSHIPS_GONE);
    check_walk(&other, &shot, WHATSHIPS_NEW);
    return 0;
}
