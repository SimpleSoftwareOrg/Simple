#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lib/ds/shgit/tests/shgit_kit.h"

enum { FUZZ_WORDS = 32, FUZZ_FILES = 6, FUZZ_TEXT = 64, FUZZ_NAMES = 6, WHOLE = 1 << 20 };

static const char *const g_names[FUZZ_NAMES] = {"a", "b", "d/a", "d/b", "d.c", "e/f/g"};
static core_str_t g_words[FUZZ_WORDS];
static char g_path[TREEROWS_PATH_ROOM];
static shgit_kit_said g_said;
static char g_texts[2][FUZZ_FILES][FUZZ_TEXT];
static size_t g_lengths[2][FUZZ_FILES];

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static void require(bool holds) {
    if (!holds) abort();
}

static void fuzz_words(const uint8_t *data, size_t size) {
    shgit_call call = {
        .words = g_words,
        .place = {"/tree", 5},
        .title = {"workspace 4 on version 12", 25},
        .work = shgit_kit_port(SHGIT_KIT_WORK),
        .version = shgit_kit_port(SHGIT_KIT_VERSION),
        .latest = shgit_kit_port(SHGIT_KIT_LATEST),
        .memory = shgit_kit_memory(),
    };
    core_str_t rest = {(const char *)data + 1u, size - 1u};
    bool more = true;
    require(shgit_kit_open());
    g_words[call.count++] = core_str_from_cstr("git");
    while (more && call.count < FUZZ_WORDS) {
        more = core_str_split_once(rest, core_str_from_cstr("|"), &g_words[call.count], &rest);
        call.count++;
    }
    shgit_kit_call(&call, WHOLE, SHGIT_KIT_ROOM, &g_said);
    require(!g_said.over && g_said.turns <= 4000000u);
    require(g_said.answer == SHGIT_DONE || g_said.answer == SHGIT_NOT_OURS);
    require(g_said.exit_code == 0 || g_said.change_count == 0);
}

static size_t fill_text(const uint8_t *data, size_t size, size_t *pos, char *into) {
    static const char *const lines[] = {"x", "y", "z", ""};
    size_t count = *pos < size ? data[(*pos)++] % 21u : 0;
    size_t len = 0;
    for (size_t index = 0; index < count; index++) {
        size_t kind = *pos < size ? data[(*pos)++] & 3u : 0;
        size_t no_end = (index + 1u == count && *pos < size) ? (data[(*pos)++] & 1u) : 0;
        if (kind < 3u) into[len++] = lines[kind][0];
        if (!no_end) into[len++] = '\n';
    }
    return len;
}

static void fill_side(size_t side, const uint8_t *data, size_t size, size_t *pos) {
    for (size_t index = 0; index < FUZZ_FILES; index++) {
        uint8_t mode_byte = *pos < size ? data[(*pos)++] & 3u : 0;
        if (mode_byte == TREEROWS_GONE) continue;
        g_lengths[side][index] = fill_text(data, size, pos, g_texts[side][index]);
        require(shgit_kit_set(side, g_names[index], (treerows_mode)mode_byte, (core_str_t){g_texts[side][index], g_lengths[side][index]}));
    }
}

static bool only_added_lines(core_str_t text) {
    size_t pos = 0;
    while (pos < text.len) {
        if (text.ptr[pos] != 'A') return false;
        while (pos < text.len && text.ptr[pos] != '\n') pos++;
        if (pos < text.len) pos++;
    }
    return true;
}

static void fuzz_trees(const uint8_t *data, size_t size) {
    size_t pos = 1u;
    size_t budget = 1u + (pos < size ? data[pos++] % 255u : 0);
    size_t room = 1u + (pos < size ? data[pos++] % 255u : 0);
    require(shgit_kit_clear());
    fill_side(SHGIT_KIT_VERSION, data, size, &pos);
    fill_side(SHGIT_KIT_WORK, data, size, &pos);
    shgit_kit_run("git|diff", budget, room, &g_said);
    require(!g_said.over && g_said.answer == SHGIT_DONE && g_said.exit_code == 0);
    require(shgit_kit_apply((core_str_t){g_said.output, g_said.output_length}));
    shgit_kit_run("git|restore|.", budget, room, &g_said);
    require(!g_said.over && g_said.answer == SHGIT_DONE && g_said.exit_code == 0);
    for (size_t index = 0; index < g_said.change_count; index++) {
        shgit_change change;
        require(shgit_kit_change(index, &change));
        memcpy(g_path, change.path.ptr, change.path.len);
        g_path[change.path.len] = '\0';
        require(shgit_kit_set(SHGIT_KIT_WORK, g_path, change.mode, change.content));
    }
    shgit_kit_run("git|status|-s", WHOLE, SHGIT_KIT_ROOM, &g_said);
    require(!g_said.over && g_said.answer == SHGIT_DONE && g_said.exit_code == 0);
    require(only_added_lines((core_str_t){g_said.output, g_said.output_length}));
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    if (size < 1u) return 0;
    if ((data[0] & 1u) == 0) fuzz_words(data, size);
    else fuzz_trees(data, size);
    return 0;
}
