#include "apps/factory/root/factory_dirs.h"

#include <limits.h>
#include <string.h>

typedef struct dirs_name {
    const char *first;
    const char *rest;
    size_t rest_len;
} dirs_name;

static const char dirs_brief_handle[] = "gh";
static const char dirs_runs_handle[] = "runs/";
static const char dirs_cache_head[] = "cache/";
static const char dirs_mountpoint[] = "/gate/toolchains/prefetched";
static const char dirs_login_unreadable[] = "factory: agy's login file cannot be read: sign in with agy again\n";
static const char dirs_login_wide[] = "factory: agy's login file must have mode 0600 or narrower\n";
static const char dirs_no_toolchains[] = "factory: FACTORY_TOOLCHAINS must be an existing directory\n";

_Static_assert(sizeof dirs_mountpoint <= FACTORY_DIRS_SUFFIX, "the mountpoint fits after the longest name");

enum { DIRS_SLASH_AND_END = sizeof "/" };

static bool dirs_starts(const char *handle, size_t len, const char *text) {
    size_t text_len = strlen(text);
    return len >= text_len && memcmp(handle, text, text_len) == 0;
}

static bool dirs_path(factory_dirs *dirs, dirs_name name) {
    size_t root_len = strlen(dirs->root);
    size_t first_len = strlen(name.first);
    char *path = dirs->path;
    if (root_len + first_len + name.rest_len + DIRS_SLASH_AND_END > FACTORY_DIRS_NAME) return false;
    memcpy(path, dirs->root, root_len);
    path[root_len] = '/';
    memcpy(path + root_len + 1u, name.first, first_len);
    memcpy(path + root_len + 1u + first_len, name.rest, name.rest_len);
    path[root_len + 1u + first_len + name.rest_len] = 0;
    return true;
}

static void dirs_make(factory_dirs *dirs) {
    char *path = dirs->path;
    for (size_t index = strlen(dirs->root) + 1u; path[index] != 0; index++) {
        if (path[index] != '/') continue;
        path[index] = 0;
        (void)dirs->sys->mkdir(dirs->sys_ctx, path, FACTORY_DIRS_MODE);
        path[index] = '/';
    }
    (void)dirs->sys->mkdir(dirs->sys_ctx, path, FACTORY_DIRS_MODE);
}

static bool dirs_make_named(factory_dirs *dirs, dirs_name name) {
    if (!dirs_path(dirs, name)) return false;
    dirs_make(dirs);
    return true;
}

static bool dirs_make_cache(factory_dirs *dirs, const char *handle, size_t len) {
    size_t head = sizeof dirs_runs_handle - 1u;
    return dirs_make_named(dirs, (dirs_name){dirs_cache_head, handle + head, len - head});
}

static void dirs_make_mountpoint(factory_dirs *dirs) {
    size_t len = strlen(dirs->path);
    if (!dirs->other_tools && (dirs->toolchains == NULL || dirs->toolchains[0] == 0)) return;
    memcpy(dirs->path + len, dirs_mountpoint, sizeof dirs_mountpoint);
    (void)dirs->sys->mkdir(dirs->sys_ctx, dirs->path, FACTORY_DIRS_MODE);
    dirs->path[len] = 0;
}

static const char *dirs_secret_refusal(factory_dirs *dirs) {
    factory_model_rc result = dirs->login ? factory_model_login(&dirs->model, dirs->key)
                                          : factory_model_check(&dirs->model, dirs->key, &dirs->scratch);
    if (result == FACTORY_MODEL_OK || result == FACTORY_MODEL_NONE) return NULL;
    if (!dirs->login) return factory_model_text(result);
    return result == FACTORY_MODEL_WIDE ? dirs_login_wide : dirs_login_unreadable;
}

static bool dirs_has_agent(const factory_dirs *dirs) {
    return dirs->login || (dirs->key != NULL && dirs->key[0] != 0);
}

const char *factory_dirs_refusal(factory_dirs *dirs) {
    const char *refusal = dirs_secret_refusal(dirs);
    int64_t descriptor;
    if (refusal == NULL && dirs_has_agent(dirs)) refusal = factory_leaks_refusal(&dirs->model, dirs->scan);
    if (refusal != NULL) return refusal;
    if (dirs->toolchains == NULL || dirs->toolchains[0] == 0) return NULL;
    descriptor = dirs->sys->open_dir(dirs->sys_ctx, dirs->toolchains);
    if (descriptor < 0) return dirs_no_toolchains;
    factory_dirs_close(dirs, descriptor);
    return NULL;
}

static bool dirs_ready(factory_dirs *dirs, const char *handle, size_t len) {
    bool brief = len == sizeof dirs_brief_handle - 1u && dirs_starts(handle, len, dirs_brief_handle);
    return !brief || factory_dirs_refusal(dirs) == NULL;
}

static bool dirs_prepare(factory_dirs *dirs, const char *handle, size_t len) {
    bool run = dirs_starts(handle, len, dirs_runs_handle);
    (void)dirs->sys->mkdir(dirs->sys_ctx, dirs->root, FACTORY_DIRS_MODE);
    if (run && !dirs_make_cache(dirs, handle, len)) return false;
    if (!dirs_make_named(dirs, (dirs_name){"", handle, len})) return false;
    if (run) dirs_make_mountpoint(dirs);
    return true;
}

int64_t factory_dirs_open(void *ctx, const char *handle, size_t len) {
    factory_dirs *dirs = ctx;
    if (dirs == NULL || dirs->sys == NULL || dirs->root == NULL || handle == NULL) return FACTORY_DIRS_FAILED;
    if (len == 0u || handle[0] == '/' || !dirs_ready(dirs, handle, len)) return FACTORY_DIRS_FAILED;
    if (!dirs_prepare(dirs, handle, len)) return FACTORY_DIRS_FAILED;
    return dirs->sys->open_dir(dirs->sys_ctx, dirs->path);
}

void factory_dirs_close(void *ctx, int64_t descriptor) {
    const factory_dirs *dirs = ctx;
    if (dirs == NULL || dirs->sys == NULL || descriptor < 0 || descriptor > INT_MAX) return;
    (void)dirs->sys->close(dirs->sys_ctx, descriptor & INT_MAX);
}
