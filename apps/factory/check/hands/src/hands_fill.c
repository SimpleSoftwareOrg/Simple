#include "apps/factory/check/hands/hands.h"

#include <string.h>

#include "lib/fmt/sha256/sha256.h"

enum { HANDS_DECIMAL = 10 };

static const char hands_work_path[] = "/data/work";
static const char hands_run_token[] = "{run}";
static const char *const hands_agent_command[] = {"agent"};
static const container_mount hands_mounts[] = {
    {.source = "/data/runs", .target = "/work/repo", .per_run = true},
    {.source = "/data/cache", .target = "/cache", .per_run = true},
    {.source = "/data/briefs", .target = "/work/brief", .per_run = true, .read_only = true}};
static const container_mount hands_mounts_all[] = {
    {.source = "/data/runs", .target = "/work/repo", .per_run = true},
    {.source = "/data/cache", .target = "/cache", .per_run = true},
    {.source = "/data/briefs", .target = "/work/brief", .per_run = true, .read_only = true},
    {.source = "/data/toolchains", .target = "/work/repo/gate/toolchains/prefetched", .read_only = true},
    {.source = "/data/login", .target = "/run/factory/agy-login", .read_only = true},
    {.source = "/data/out/1/box", .target = "/run/factory/out", .read_only = true},
    {.source = "/data/out/1/box/hosts", .target = "/etc/hosts", .read_only = true}};
static const container_mount hands_mounts_all_second[] = {
    {.source = "/data/runs", .target = "/work/repo", .per_run = true},
    {.source = "/data/cache", .target = "/cache", .per_run = true},
    {.source = "/data/briefs", .target = "/work/brief", .per_run = true, .read_only = true},
    {.source = "/data/toolchains", .target = "/work/repo/gate/toolchains/prefetched", .read_only = true},
    {.source = "/data/login", .target = "/run/factory/agy-login", .read_only = true},
    {.source = "/data/out/2/box", .target = "/run/factory/out", .read_only = true},
    {.source = "/data/out/2/box/hosts", .target = "/etc/hosts", .read_only = true}};
static const container_mount hands_mounts_all_third[] = {
    {.source = "/data/runs", .target = "/work/repo", .per_run = true},
    {.source = "/data/cache", .target = "/cache", .per_run = true},
    {.source = "/data/briefs", .target = "/work/brief", .per_run = true, .read_only = true},
    {.source = "/data/toolchains", .target = "/work/repo/gate/toolchains/prefetched", .read_only = true},
    {.source = "/data/login", .target = "/run/factory/agy-login", .read_only = true},
    {.source = "/data/out/3/box", .target = "/run/factory/out", .read_only = true},
    {.source = "/data/out/3/box/hosts", .target = "/etc/hosts", .read_only = true}};
static const container_mount hands_mounts_all_fourth[] = {
    {.source = "/data/runs", .target = "/work/repo", .per_run = true},
    {.source = "/data/cache", .target = "/cache", .per_run = true},
    {.source = "/data/briefs", .target = "/work/brief", .per_run = true, .read_only = true},
    {.source = "/data/toolchains", .target = "/work/repo/gate/toolchains/prefetched", .read_only = true},
    {.source = "/data/login", .target = "/run/factory/agy-login", .read_only = true},
    {.source = "/data/out/4/box", .target = "/run/factory/out", .read_only = true},
    {.source = "/data/out/4/box/hosts", .target = "/etc/hosts", .read_only = true}};
static const char *const hands_env_allow[] = {
    "LC_ALL", "PATH", "GIT_CONFIG_NOSYSTEM", "GIT_CONFIG_GLOBAL", "GIT_TERMINAL_PROMPT",
    "GIT_ATTR_NOSYSTEM", "GH_PROMPT_DISABLED", "GH_NO_UPDATE_NOTIFIER", "NO_COLOR", "HOME", "GH_CONFIG_DIR"};
static const char hands_digest_hex[] = "0123456789abcdef";

static const factory_programs_spec hands_spec = {
    .container = {
        .docker = "/tools/docker",
        .prefix = "check",
        .image = "box@sha256:0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef",
        .command = hands_agent_command,
        .mounts = hands_mounts,
        .memory_bytes = 67108864u,
        .command_count = 1u,
        .mount_count = 3u,
        .cpu_millis = 1000u,
        .pids = 64u,
        .place = CONTAINER_FIRST_PLACE},
    .beside = {
        {
            .docker = "/tools/docker",
            .prefix = "check",
            .image = "box@sha256:0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef",
            .command = hands_agent_command,
            .mounts = hands_mounts,
            .memory_bytes = 67108864u,
            .command_count = 1u,
            .mount_count = 3u,
            .cpu_millis = 1000u,
            .pids = 64u,
            .place = CONTAINER_SECOND_PLACE},
        {
            .docker = "/tools/docker",
            .prefix = "check",
            .image = "box@sha256:0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef",
            .command = hands_agent_command,
            .mounts = hands_mounts,
            .memory_bytes = 67108864u,
            .command_count = 1u,
            .mount_count = 3u,
            .cpu_millis = 1000u,
            .pids = 64u,
            .place = CONTAINER_SECOND_PLACE + 1},
        {
            .docker = "/tools/docker",
            .prefix = "check",
            .image = "box@sha256:0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef",
            .command = hands_agent_command,
            .mounts = hands_mounts,
            .memory_bytes = 67108864u,
            .command_count = 1u,
            .mount_count = 3u,
            .cpu_millis = 1000u,
            .pids = 64u,
            .place = CONTAINER_LAST_PLACE}},
    .clone = {.git = "/tools/git", .usage = "/tools/du", .mirror = "/data/mirror", .hooks = "/data/hooks",
              .gate = "/data/gate", .blobs = "/data/blobs"},
    .brief = {.github = "/tools/gh", .git = "/tools/git", .install = "/tools/install", .home = "/data/gh-home",
              .config = "/data/gh-config", .blobs = "/data/blobs", .repository = "owner/repo"},
    .issues = {.github = "/tools/gh", .home = "/data/gh-home", .config = "/data/gh-config",
               .label = "factory", .repository = "owner/repo"},
    .scan = {.scan = "/tools/scan", .key_file = "/data/scan-key", .blobs = "/data/blobs"},
    .said = {.said = "/tools/said", .key_file = "/data/said-key", .blobs = "/data/blobs"},
    .disk = {.disk = "/tools/disk", .work = "/data/work", .roots = ""},
    .publish = {.git = "/tools/git", .hub = "/tools/gh", .blobs = "/data/blobs", .home = "/data/gh-home",
                .config = "/data/gh-config", .repository = "owner/repo"},
    .discard = {.remove = "/tools/rm", .work = "/data/work"},
    .pull = {.program = "/tools/gh", .home = "/data/gh-home", .config = "/data/gh-config",
             .repository = "owner/repo"}};

static const factory_programs_spec hands_spec_all = {
    .container = {
        .docker = "/tools/docker",
        .prefix = "check",
        .image = "box@sha256:0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef",
        .env_file = "/data/env",
        .command = hands_agent_command,
        .mounts = hands_mounts_all,
        .memory_bytes = 67108864u,
        .command_count = 1u,
        .mount_count = 7u,
        .cpu_millis = 1000u,
        .pids = 64u,
        .offline = true,
        .place = CONTAINER_FIRST_PLACE},
    .beside = {
        {
            .docker = "/tools/docker",
            .prefix = "check",
            .image = "box@sha256:0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef",
            .env_file = "/data/env",
            .command = hands_agent_command,
            .mounts = hands_mounts_all_second,
            .memory_bytes = 67108864u,
            .command_count = 1u,
            .mount_count = 7u,
            .cpu_millis = 1000u,
            .pids = 64u,
            .offline = true,
            .place = CONTAINER_SECOND_PLACE},
        {
            .docker = "/tools/docker",
            .prefix = "check",
            .image = "box@sha256:0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef",
            .env_file = "/data/env",
            .command = hands_agent_command,
            .mounts = hands_mounts_all_third,
            .memory_bytes = 67108864u,
            .command_count = 1u,
            .mount_count = 7u,
            .cpu_millis = 1000u,
            .pids = 64u,
            .offline = true,
            .place = CONTAINER_SECOND_PLACE + 1},
        {
            .docker = "/tools/docker",
            .prefix = "check",
            .image = "box@sha256:0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef",
            .env_file = "/data/env",
            .command = hands_agent_command,
            .mounts = hands_mounts_all_fourth,
            .memory_bytes = 67108864u,
            .command_count = 1u,
            .mount_count = 7u,
            .cpu_millis = 1000u,
            .pids = 64u,
            .offline = true,
            .place = CONTAINER_LAST_PLACE}},
    .clone = {.git = "/tools/git", .usage = "/tools/du", .mirror = "/data/mirror", .hooks = "/data/hooks",
              .gate = "/data/gate", .blobs = "/data/blobs"},
    .brief = {.github = "/tools/gh", .git = "/tools/git", .install = "/tools/install", .home = "/data/gh-home",
              .config = "/data/gh-config", .blobs = "/data/blobs", .repository = "owner/repo"},
    .issues = {.github = "/tools/gh", .home = "/data/gh-home", .config = "/data/gh-config",
               .label = "factory", .repository = "owner/repo"},
    .scan = {.scan = "/tools/scan", .key_file = "/data/scan-key", .blobs = "/data/blobs"},
    .said = {.said = "/tools/said", .key_file = "/data/said-key", .blobs = "/data/blobs"},
    .disk = {.disk = "/tools/disk", .work = "/data/work", .roots = "/data/extra-one:0:1,/data/extra-two:0:1"},
    .publish = {.git = "/tools/git", .hub = "/tools/gh", .blobs = "/data/blobs", .home = "/data/gh-home",
                .config = "/data/gh-config", .bare = "/data/bare", .repository = "owner/repo"},
    .discard = {.remove = "/tools/rm", .work = "/data/work"},
    .pull = {.program = "/tools/gh", .home = "/data/gh-home", .config = "/data/gh-config",
             .repository = "owner/repo"}};

typedef struct hands_builder {
    char *bytes;
    size_t used;
    size_t cap;
    const char *next;
    size_t left;
    uint32_t taken;
    const char *root;
    uint64_t run_id;
    char run_digits[HANDS_UINT_DIGITS];
    size_t run_len;
    bool normalize_run;
} hands_builder;

static uint8_t byte_at(const char *text, size_t index) {
    return (unsigned char)text[index];
}

static bool name_byte(uint8_t letter) {
    bool lower = letter >= 'a' && letter <= 'z';
    bool upper = letter >= 'A' && letter <= 'Z';
    return lower || upper || (letter >= '0' && letter <= '9');
}

static bool word_byte(uint8_t letter) {
    return name_byte(letter) || letter == '.' || letter == '_' || letter == '-';
}

bool hands_ident_ok(const char *text, size_t len) {
    if (len == 0u || !name_byte(byte_at(text, 0u))) return false;
    for (size_t index = 1u; index < len; index++) {
        if (!word_byte(byte_at(text, index))) return false;
    }
    return true;
}

bool hands_uint_ok(const char *text, size_t len) {
    if (len == 0u || len > HANDS_UINT_DIGITS) return false;
    for (size_t index = 0u; index < len; index++) {
        uint8_t digit = byte_at(text, index);
        if (digit < '0' || digit > '9') return false;
    }
    return true;
}

static bool segment_ok(const char *text, size_t len) {
    if (len == 0u) return false;
    if (text[0] == '.' && (len == 1u || (len == 2u && text[1] == '.'))) return false;
    for (size_t index = 0u; index < len; index++) {
        if (!word_byte(byte_at(text, index))) return false;
    }
    return true;
}

bool hands_path_ok(const char *text, size_t len) {
    size_t begin = 0u;
    if (len == 0u) return false;
    for (size_t index = 0u; index <= len; index++) {
        if (index < len && text[index] != '/') continue;
        if (!segment_ok(text + begin, index - begin)) return false;
        begin = index + 1u;
    }
    return true;
}

size_t hands_decimal(uint64_t value, char *out) {
    static const char digits[] = "0123456789";
    char reversed[HANDS_UINT_DIGITS];
    uint64_t rest = value;
    size_t count = 0u;
    do {
        reversed[count] = digits[rest % HANDS_DECIMAL];
        rest /= HANDS_DECIMAL;
        count++;
    } while (rest != 0u);
    for (size_t index = 0u; index < count; index++) {
        out[index] = reversed[count - 1u - index];
    }
    return count;
}

const char *hands_work_root(void) {
    return hands_work_path;
}

bool hands_default_programs(factory_programs *programs) {
    return factory_programs_build(programs, &hands_spec);
}

const factory_programs_spec *hands_base_spec(uint32_t index) {
    if (index == 0u) return &hands_spec;
    if (index == 1u) return &hands_spec_all;
    return NULL;
}

bool hands_programs_set(uint32_t index, factory_programs *programs, const char **name) {
    const factory_programs_spec *spec = hands_base_spec(index);
    if (spec == NULL) return false;
    if (name != NULL) *name = index == 0u ? "least" : "all";
    return factory_programs_build(programs, spec);
}

const procd_program *hands_find_program(const procd_program *rows, uint32_t count, const char *name, size_t len) {
    if (rows == NULL || name == NULL) return NULL;
    for (uint32_t index = 0u; index < count; index++) {
        if (strlen(rows[index].name) == len && memcmp(rows[index].name, name, len) == 0) return &rows[index];
    }
    return NULL;
}

bool hands_env_name(const char *pair, size_t len, size_t *name_len) {
    const char *eq_pos = (pair == NULL || len == 0u) ? NULL : memchr(pair, '=', len);
    if (eq_pos == NULL || eq_pos == pair) return false;
    *name_len = (size_t)(eq_pos - pair);
    return true;
}

static bool env_name_allowed(const char *name, size_t name_len) {
    size_t count = sizeof hands_env_allow / sizeof hands_env_allow[0];
    for (size_t index = 0u; index < count; index++) {
        const char *entry = hands_env_allow[index];
        if (strlen(entry) == name_len && memcmp(entry, name, name_len) == 0) return true;
    }
    return false;
}

bool hands_env_digest(const char *pair, size_t len, size_t name_len, char out[HANDS_DIGEST_HEX]) {
    uint8_t hash[SHA256_BYTES];
    size_t val_start = name_len + 1u;
    if (pair == NULL || out == NULL || val_start > len || !env_name_allowed(pair, name_len)) return false;
    if (!sha256_of(pair + val_start, len - val_start, hash)) return false;
    for (size_t index = 0u; index < HANDS_DIGEST_HEX / 2u; index++) {
        out[index * 2u] = hands_digest_hex[hash[index] >> 4u];
        out[index * 2u + 1u] = hands_digest_hex[hash[index] & 0x0Fu];
    }
    return true;
}

static bool put_bytes(hands_builder *build, const char *source, size_t len) {
    if (len > build->cap - build->used) return false;
    if (len > 0u) memcpy(build->bytes + build->used, source, len);
    build->used += len;
    return true;
}

static bool put_text(hands_builder *build, const char *source) {
    return source == NULL || put_bytes(build, source, strlen(source));
}

static bool put_end(hands_builder *build) {
    return put_bytes(build, "", 1u);
}

static bool next_value(hands_builder *build, const char **value, size_t *len) {
    const char *end = build->left == 0u ? NULL : memchr(build->next, '\0', build->left);
    if (end == NULL) return false;
    *value = build->next;
    *len = (size_t)(end - build->next);
    build->left -= *len + 1u;
    build->next = end + 1;
    build->taken++;
    return true;
}

static bool slot_ok(uint8_t slot, const char *value, size_t len) {
    if (slot == PROCD_SLOT_IDENT) return hands_ident_ok(value, len);
    if (slot == PROCD_SLOT_UINT) return hands_uint_ok(value, len);
    return hands_path_ok(value, len);
}

static bool is_run_value(const hands_builder *build, uint8_t slot, const char *value, size_t len) {
    if (!build->normalize_run || slot != PROCD_SLOT_UINT || build->run_id == 0u) return false;
    return len == build->run_len && memcmp(value, build->run_digits, len) == 0;
}

static bool put_root(hands_builder *build, uint8_t slot) {
    if (slot != PROCD_SLOT_PATH) return true;
    return put_text(build, build->root) && put_bytes(build, "/", 1u);
}

static hands_reason take_slot_text(hands_builder *build, hands_filled *out, const procd_template *item,
                                   hands_text_view *slot) {
    const char *value = NULL;
    size_t len = 0u;
    if (item->source == PROCD_FROM_RUN_ID) {
        *slot = (hands_text_view){build->normalize_run ? hands_run_token : build->run_digits,
                                  build->normalize_run ? sizeof hands_run_token - 1u : build->run_len};
        return HANDS_OK;
    }
    if (!next_value(build, &value, &len)) return HANDS_WRONG_FORM;
    if (!slot_ok(item->slot, value, len)) return HANDS_WRONG_VALUE;
    if (is_run_value(build, item->slot, value, len)) {
        value = hands_run_token;
        len = sizeof hands_run_token - 1u;
    }
    out->val_src[out->val_count] = value;
    out->val_lens[out->val_count] = len;
    out->val_count++;
    *slot = (hands_text_view){value, len};
    return HANDS_OK;
}

static hands_reason fill_one(hands_builder *build, hands_filled *out, const procd_template *item) {
    size_t start = build->used;
    hands_text_view slot = {0};
    if (!put_text(build, item->prefix)) return HANDS_WRONG_FORM;
    if (item->slot != PROCD_SLOT_NONE) {
        hands_reason status = take_slot_text(build, out, item, &slot);
        if (status != HANDS_OK) return status;
        if (!put_root(build, item->slot) || !put_bytes(build, slot.data, slot.len)) return HANDS_WRONG_FORM;
    }
    if (!put_text(build, item->suffix) || !put_end(build)) return HANDS_WRONG_FORM;
    out->argv[out->arg_count] = build->bytes + start;
    out->arg_count++;
    return HANDS_OK;
}

static uint32_t request_slots(const procd_program *row) {
    uint32_t count = 0u;
    for (uint32_t index = 0u; index < row->template_count; index++) {
        const procd_template *item = &row->templates[index];
        if (item->slot != PROCD_SLOT_NONE && item->source == PROCD_FROM_REQUEST) count++;
    }
    return count;
}

static bool fill_env(hands_builder *build, hands_filled *out, const procd_program *row) {
    build->cap = sizeof out->text;
    for (uint32_t index = 0u; index < row->env_count; index++) {
        out->envp[index] = build->bytes + build->used;
        if (!put_text(build, row->environment[index]) || !put_end(build)) return false;
    }
    out->env_count = row->env_count;
    out->envp[row->env_count] = NULL;
    return true;
}

static bool copy_vals(hands_builder *build, hands_filled *out) {
    for (uint32_t index = 0u; index < out->val_count; index++) {
        out->vals[index] = build->bytes + build->used;
        if (!put_bytes(build, out->val_src[index], out->val_lens[index]) || !put_end(build)) return false;
    }
    return true;
}

static hands_reason check_args(const procd_program *row, const hands_wish *wish) {
    if (row == NULL || wish == NULL) return HANDS_WRONG_FORM;
    if (wish->arg_count != request_slots(row)) return HANDS_WRONG_COUNT;
    if (wish->args_bytes > 0u && wish->args == NULL) return HANDS_WRONG_FORM;
    if (row->template_count + 1u >= HANDS_ARGS_MAX || row->env_count > HANDS_ENV_MAX) return HANDS_WRONG_FORM;
    return HANDS_OK;
}

static hands_reason fill_argv(hands_builder *build, const procd_program *row, hands_filled *out) {
    out->argv[0] = build->bytes;
    if (!put_text(build, row->path) || !put_end(build)) return HANDS_WRONG_FORM;
    out->arg_count = 1u;
    for (uint32_t index = 0u; index < row->template_count; index++) {
        hands_reason status = fill_one(build, out, &row->templates[index]);
        if (status != HANDS_OK) return status;
    }
    out->argv[out->arg_count] = NULL;
    return HANDS_OK;
}

static void init_builder(hands_builder *build, const hands_wish *wish, hands_filled *out) {
    memset(build, 0, sizeof *build);
    build->bytes = out->text;
    build->cap = HANDS_TEXT_BYTES;
    build->next = wish->args;
    build->left = wish->args_bytes;
    build->root = wish->work_root;
    build->run_id = wish->run_id;
    build->normalize_run = wish->normalize_run;
    build->run_len = hands_decimal(wish->run_id, build->run_digits);
    out->arg_count = 0u;
    out->val_count = 0u;
    out->env_count = 0u;
}

static void copy_limits(hands_filled *out, const procd_program *row) {
    out->mem_default_bytes = row->mem_default_bytes;
    out->cpu_default_ms = row->cpu_default_ms;
    out->nproc_limit = row->nproc_limit;
    out->untrusted = row->untrusted ? 1u : 0u;
}

hands_reason hands_fill_row(const procd_program *row, const hands_wish *wish, hands_filled *out) {
    hands_builder build;
    hands_reason status;
    if (out == NULL) return HANDS_WRONG_FORM;
    status = check_args(row, wish);
    if (status != HANDS_OK) return status;
    init_builder(&build, wish, out);
    status = fill_argv(&build, row, out);
    if (status != HANDS_OK) return status;
    if (build.left != 0u || build.taken != wish->arg_count) return HANDS_WRONG_FORM;
    if (!fill_env(&build, out, row) || !copy_vals(&build, out)) return HANDS_WRONG_FORM;
    copy_limits(out, row);
    out->used = build.used;
    return HANDS_OK;
}
