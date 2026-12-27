#include <string.h>

#include "tools/landfit/landfit.h"

static landfit_room g_room;
static landfit_folder_set g_dirs;
static char g_store[LANDFIT_FOLDER_BYTES];
static landorder_step g_step;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    core_str_t input = {(const char *)data, size};
    landfit_commit_info info;
    core_str_t name;
    core_str_t email;
    (void)landfit_parse_commit(input, &info);
    (void)landfit_parse_author_line(input, &name, &email);
    for (int32_t code = -1; code < 13; code++) (void)landfit_parse_guard(input, code, 1u);
    (void)landfit_path_is_layout(input);
    (void)landfit_relative_safe(input);
    uint32_t found = 0u;
    uint32_t kept = 0u;
    (void)landfit_collect_conflicts(input, &g_room, &found, &kept);
    memset(&g_dirs, 0, sizeof g_dirs);
    if (size > 0u) {
        size_t limit = size > 64u ? 64u : size;
        (void)landfit_folder_add(&g_dirs, (core_str_t){(const char *)data, limit});
        memset(&g_step, 0, sizeof g_step);
        size_t used = 0u;
        landfit_collapse_folders(&g_dirs, &g_step, g_store, &used);
    }
    return 0;
}
