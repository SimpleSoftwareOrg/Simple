#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "lib/io/gitrun/tests/gitrun_kit.h"
#include "lib/sim/testfit/testfit.h"

static char gitrun_kit_output[GITRUN_OUTPUT_BYTES];
static uint32_t gitrun_kit_sequence;

void gitrun_kit_fill_id(gitrun_id *identifier, char digit) {
    memset(identifier->hex, digit, GITRUN_ID_BYTES);
    identifier->hex[GITRUN_ID_BYTES] = '\0';
}

static bool join_path(char *out_path, size_t capacity, const char *dir, const char *name) {
    int wrote = snprintf(out_path, capacity, "%s/%s", dir, name);
    return wrote > 0 && (size_t)wrote < capacity;
}

bool gitrun_kit_path_of(const gitrun_kit *kit, const char *name, char *out_path, size_t capacity) {
    return join_path(out_path, capacity, kit->home, name);
}

bool gitrun_kit_folder(const gitrun_kit *kit, const char *name, char *out_path, size_t capacity) {
    return join_path(out_path, capacity, kit->base, name) && mkdir(out_path, 0700) == 0;
}

bool gitrun_kit_write_file(const char *path, const char *bytes, size_t length) {
    FILE *stream = fopen(path, "wb");
    if (stream == NULL) {
        return false;
    }
    bool wrote = length == 0u || fwrite(bytes, 1u, length, stream) == length;
    return fclose(stream) == 0 && wrote;
}

size_t gitrun_kit_read_file(const char *path, char *buffer, size_t capacity) {
    FILE *stream = fopen(path, "rb");
    if (stream == NULL) {
        return 0u;
    }
    size_t got = fread(buffer, 1u, capacity, stream);
    (void)fclose(stream);
    return got;
}

bool gitrun_kit_exists(const char *path) {
    struct stat info;
    return stat(path, &info) == 0;
}

bool gitrun_kit_id_zero(const gitrun_id *identifier) {
    for (size_t index = 0u; index < sizeof identifier->hex; index++) {
        if (identifier->hex[index] != '\0') {
            return false;
        }
    }
    return true;
}

bool gitrun_kit_joined_zero(const gitrun_joined *joined) {
    return gitrun_kit_id_zero(&joined->tree) && joined->paths.ptr == NULL && joined->paths.len == 0u;
}

bool gitrun_kit_script(const gitrun_kit *kit, const char *body) {
    static const char head[] = "#!/bin/sh\n";
    (void)remove(kit->program);
    FILE *stream = fopen(kit->program, "wb");
    if (stream == NULL) {
        return false;
    }
    bool head_ok = fwrite(head, 1u, sizeof head - 1u, stream) == sizeof head - 1u;
    size_t body_len = strlen(body);
    bool body_ok = body_len == 0u || fwrite(body, 1u, body_len, stream) == body_len;
    bool end_ok = fwrite("\n", 1u, 1u, stream) == 1u;
    return fclose(stream) == 0 && head_ok && body_ok && end_ok && chmod(kit->program, 0700) == 0;
}

static bool make_base(gitrun_kit *kit) {
    const char *root = getenv("TMPDIR");
    if (root == NULL || root[0] == '\0') {
        return false;
    }
    gitrun_kit_sequence += 1u;
    long process_id = (long)getpid();
    int wrote = snprintf(kit->base, sizeof kit->base, "%s/gitrun_%ld_%u", root, process_id, gitrun_kit_sequence);
    return wrote > 0 && (size_t)wrote < sizeof kit->base && mkdir(kit->base, 0700) == 0;
}

static bool make_kit_dirs(gitrun_kit *kit) {
    if (!make_base(kit) || !join_path(kit->program, sizeof kit->program, kit->base, "git")) {
        return false;
    }
    if (!join_path(kit->home, sizeof kit->home, kit->base, "home") || mkdir(kit->home, 0700) != 0) {
        return false;
    }
    return join_path(kit->work, sizeof kit->work, kit->base, "work") && mkdir(kit->work, 0700) == 0;
}

bool gitrun_kit_setup(gitrun_kit *kit, gitrun *git, uint32_t time_ms, size_t output_bytes) {
    memset(kit, 0, sizeof *kit);
    gitrun_kit_fill_id(&kit->first, 'a');
    gitrun_kit_fill_id(&kit->second, 'b');
    gitrun_kit_fill_id(&kit->third, 'c');
    gitrun_kit_fill_id(&kit->zero, '0');
    if (!make_kit_dirs(kit)) {
        return false;
    }
    gitrun_setup setup = {
        .program = kit->program,
        .home = kit->home,
        .output = gitrun_kit_output,
        .output_bytes = output_bytes,
        .time_ms = time_ms,
    };
    return gitrun_open(git, &setup);
}

bool gitrun_kit_append_line(gitrun_kit_buf *target, const char *line) {
    size_t length = strlen(line);
    if (length + 1u >= target->capacity - target->used) {
        return false;
    }
    memcpy(target->data + target->used, line, length);
    target->used += length;
    target->data[target->used] = '\n';
    target->used += 1u;
    target->data[target->used] = '\0';
    return true;
}

bool gitrun_kit_append_pair(gitrun_kit_buf *target, const char *first, const char *second) {
    size_t first_len = strlen(first);
    size_t second_len = strlen(second);
    if (first_len + second_len + 1u >= target->capacity - target->used) {
        return false;
    }
    memcpy(target->data + target->used, first, first_len);
    target->used += first_len;
    memcpy(target->data + target->used, second, second_len);
    target->used += second_len;
    target->data[target->used] = '\n';
    target->used += 1u;
    target->data[target->used] = '\0';
    return true;
}

void gitrun_kit_add_common_words(gitrun_kit_buf *target) {
    static const char *const pairs[] = {
        "core.hooksPath=/dev/null",
        "core.fsmonitor=false",
        "core.attributesFile=/dev/null",
        "core.autocrlf=false",
        "core.eol=lf",
        "i18n.commitEncoding=UTF-8",
    };
    for (size_t index = 0u; index < sizeof pairs / sizeof pairs[0]; index++) {
        testfit_sure(gitrun_kit_append_line(target, "-c"));
        testfit_sure(gitrun_kit_append_line(target, pairs[index]));
    }
}

static bool env_line_allowed(core_str_t line) {
    return core_str_starts_with(line, core_str_from_cstr("PWD=")) ||
           core_str_starts_with(line, core_str_from_cstr("OLDPWD=")) ||
           core_str_starts_with(line, core_str_from_cstr("SHLVL=")) ||
           core_str_starts_with(line, core_str_from_cstr("_="));
}

static bool env_has_line(core_str_t text, const char *wanted, size_t wanted_len) {
    core_str_t rest = text;
    core_str_t line = {NULL, 0u};
    core_str_t target = {wanted, wanted_len};
    while (core_str_split_once(rest, core_str_from_cstr("\n"), &line, &rest)) {
        if (core_str_eq(line, target)) {
            return true;
        }
    }
    return false;
}

static const char *const env_required_lines[] = {
    "PATH=/usr/bin:/bin",
    "LC_ALL=C",
    "HOME=/nonexistent",
    "GIT_CONFIG_NOSYSTEM=1",
    "GIT_CONFIG_GLOBAL=/dev/null",
    "GIT_TERMINAL_PROMPT=0",
    "GIT_NO_REPLACE_OBJECTS=1",
    "GIT_NO_LAZY_FETCH=1",
    "GIT_OPTIONAL_LOCKS=0",
    "GIT_ATTR_NOSYSTEM=1",
    "GIT_ATTR_SOURCE=4b825dc642cb6eb9a060e54bf8d69288fbee4904",
};

static bool env_required_present(core_str_t text, const char *home) {
    static char home_line[GITRUN_KIT_PATH];
    int wrote = snprintf(home_line, sizeof home_line, "GIT_DIR=%s", home);
    if (wrote <= 0 || !env_has_line(text, home_line, (size_t)wrote)) {
        return false;
    }
    size_t count = sizeof env_required_lines / sizeof env_required_lines[0];
    for (size_t index = 0u; index < count; index++) {
        const char *line = env_required_lines[index];
        if (!env_has_line(text, line, strlen(line))) {
            return false;
        }
    }
    return true;
}

bool gitrun_kit_env_common_ok(const char *text, size_t length, const char *home) {
    core_str_t all = {text, length};
    if (!env_required_present(all, home)) {
        return false;
    }
    size_t required_seen = 0u;
    core_str_t rest = all;
    core_str_t line = {NULL, 0u};
    while (core_str_split_once(rest, core_str_from_cstr("\n"), &line, &rest)) {
        if (!env_line_allowed(line)) {
            required_seen += 1u;
        }
    }
    return rest.len == 0u && required_seen == 12u;
}
