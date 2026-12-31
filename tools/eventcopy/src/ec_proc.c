#include "tools/eventcopy/src/ec_internal.h"
#include "tools/machinewatch/childrun.h"
#include "tools/machinewatch/timerutil.h"

#include <dirent.h>
#include <errno.h>
#include <linux/fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

extern int openat(int dir_fd, const char *path, int flags, ...);
extern int fstatat(int dir_fd, const char *path, struct stat *info, int flags);
extern int unlinkat(int dir_fd, const char *path, int flags);
extern DIR *fdopendir(int desc);
extern int dirfd(DIR *handle);
extern uid_t geteuid(void);

typedef struct ec_clean_cfg {
    int64_t now;
    uint32_t uid;
    bool check_age;
    bool quiet;
} ec_clean_cfg;

static char prove_out[EC_JSON_ROOM];
static char temp_buf[EC_PATH_ROOM];
static uint64_t temp_seq;

bool ec_split_cmd(const char *cmd, ec_cmd_vec *vec) {
    timerutil_words words = {vec->storage, sizeof vec->storage, 0, vec->items, EC_MAX_ARGV, 0};
    if (!timerutil_split_words(core_str_from_cstr(cmd), &words) || words.count == 0u) return false;
    vec->count = words.count;
    for (uint32_t idx = 0; idx < words.count; idx++) vec->argv[idx] = (char *)(uintptr_t)words.items[idx].ptr;
    vec->argv[words.count] = NULL;
    return true;
}

bool ec_program_digest(const char *cmd, char out[EC_HEX_BYTES]) {
    static ec_cmd_vec vec;
    static char found[CHILDRUN_PATH_ROOM];
    uint64_t size = 0;
    uint8_t digest[SHA256_BYTES];
    out[0] = '\0';
    if (cmd == NULL || cmd[0] == '\0' || !ec_split_cmd(cmd, &vec)) return true;
    if (!childrun_find_exe(vec.argv[vec.count - 1u], found, sizeof found)) return true;
    if (!tk_file_size(found, &size) || !ec_hash_prefix(found, size, digest)) return false;
    ec_hex_of(digest, out);
    return true;
}

static bool is_lower_hex(const char *val) {
    if (val[0] == '\0') return false;
    for (size_t idx = 0; val[idx] != '\0'; idx++) {
        unsigned char byte = (unsigned char)val[idx];
        if (!core_ascii_digit(byte) && (byte < 'a' || byte > 'f')) return false;
    }
    return true;
}

static bool match_key(const char *tok, size_t klen, const char *name) {
    return klen == strlen(name) && strncmp(tok, name, klen) == 0;
}

static uint32_t parse_prove_u64(const char *tok, size_t klen, core_str_t val, ec_proof *out) {
    if (match_key(tok, klen, "records") && core_parse_u64(val, &out->records)) return 1u;
    if (match_key(tok, klen, "torn") && core_parse_u64(val, &out->torn)) return 2u;
    if (match_key(tok, klen, "skipped") && core_parse_u64(val, &out->skipped)) return 4u;
    return 0u;
}

static uint32_t parse_prove_tok(const char *tok, ec_proof *out) {
    const char *eq_pos = strchr(tok, '=');
    if (eq_pos == NULL || eq_pos == tok || !is_lower_hex(eq_pos + 1)) return 0u;
    size_t klen = (size_t)(eq_pos - tok);
    core_str_t val = core_str_from_cstr(eq_pos + 1);
    uint32_t bit = parse_prove_u64(tok, klen, val, out);
    if (bit != 0u) return bit;
    if (match_key(tok, klen, "digest") && val.len < EC_HEX_BYTES) {
        (void)snprintf(out->digest, sizeof out->digest, "%s", eq_pos + 1);
        return 8u;
    }
    return 0u;
}

static uint32_t parse_prove_output(char *text, ec_proof *out) {
    uint32_t seen = 0;
    for (char *pos = text; *pos != '\0';) {
        while (tk_is_ws(*pos)) pos++;
        char *start = pos;
        while (*pos != '\0' && !tk_is_ws(*pos)) pos++;
        if (pos == start) break;
        char saved = *pos;
        *pos = '\0';
        seen |= parse_prove_tok(start, out);
        *pos = saved;
    }
    return seen;
}

bool ec_run_prove(const char *cmd, const char *folder, ec_proof *out) {
    static ec_cmd_vec vec;
    memset(out, 0, sizeof *out);
    if (cmd == NULL || cmd[0] == '\0' || !ec_split_cmd(cmd, &vec) || vec.count >= EC_MAX_ARGV) return false;
    vec.argv[vec.count] = (char *)(uintptr_t)folder;
    vec.argv[vec.count + 1u] = NULL;
    childrun_spec spec = {vec.argv, prove_out, sizeof prove_out, (uint64_t)EC_PROVE_TIMEOUT_S * 1000u, false, false, false, NULL, NULL};
    childrun_result ran = childrun_run(&spec);
    if (!ran.started || ran.timed_out || ran.code != 0) return false;
    out->valid = (parse_prove_output(prove_out, out) == 15u);
    return out->valid;
}

static bool next_temp_path(const char *room, char *out_path, size_t cap) {
    const char *base = (room != NULL && room[0] != '\0') ? room : getenv("TMPDIR");
    if (base == NULL || base[0] == '\0') base = "/tmp";
    int32_t len = snprintf(out_path, cap, "%s/eventcopy-%ld-%llu", base, (long)getpid(), (unsigned long long)(++temp_seq));
    return len >= 0 && (size_t)len < cap;
}

int32_t ec_open_temp_in(const char *room, char *out_path, size_t cap) {
    for (uint32_t tries = 0; tries < 64u; tries++) {
        if (!next_temp_path(room, out_path, cap)) return -1;
        int32_t desc = openat(AT_FDCWD, out_path, O_RDWR | O_CREAT | O_EXCL, 0600);
        if (desc >= 0 || errno != EEXIST) return desc;
    }
    return -1;
}

bool ec_make_temp_dir(const char *room, char *out_path, size_t cap) {
    for (uint32_t tries = 0; tries < 64u; tries++) {
        if (!next_temp_path(room, out_path, cap)) return false;
        if (mkdir(out_path, 0700) == 0) return true;
        if (errno != EEXIST) return false;
    }
    return false;
}

static bool scan_passes(const ec_options *opts, const char *path) {
    static ec_cmd_vec vec;
    for (uint32_t idx = 0; idx < opts->scan_count; idx++) {
        if (!ec_split_cmd(opts->scans[idx], &vec) || vec.count >= EC_MAX_ARGV) return false;
        vec.argv[vec.count] = (char *)(uintptr_t)path;
        vec.argv[vec.count + 1u] = NULL;
        childrun_spec spec = {vec.argv, NULL, 0u, (uint64_t)EC_SCAN_TIMEOUT_S * 1000u, true, false, false, NULL, NULL};
        childrun_result ran = childrun_run(&spec);
        if (!ran.started || ran.timed_out || ran.code != 0) return false;
    }
    return true;
}

bool ec_scan_buffer(const ec_options *opts, const unsigned char *data, size_t len) {
    if (opts->scan_count == 0u || len == 0u) return true;
    int32_t desc = ec_open_temp_in(opts->room, temp_buf, sizeof temp_buf);
    if (desc < 0) return false;
    bool good = tk_write_all(desc, data, len) && close(desc) == 0 && scan_passes(opts, temp_buf);
    (void)unlink(temp_buf);
    return good;
}

static void say_left(const char *parent, const char *name, bool quiet) {
    if (!quiet) (void)fprintf(stderr, "eventcopy: left in room: %s/%s\n", parent, name);
}

static bool age_owner_ok(const struct stat *info, const ec_clean_cfg *cfg) {
    return (uint32_t)info->st_uid == cfg->uid && (!cfg->check_age || cfg->now - (int64_t)info->st_mtime > EC_ROOM_TIMEOUT_S);
}

static bool clean_dir_entries(DIR *sub, const char *label, bool quiet) {
    int32_t sub_fd = dirfd(sub);
    bool clean = true;
    struct dirent *entry;
    while ((entry = readdir(sub)) != NULL) {
        struct stat info;
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) continue;
        if (fstatat(sub_fd, entry->d_name, &info, AT_SYMLINK_NOFOLLOW) != 0 ||
            !S_ISREG(info.st_mode) || unlinkat(sub_fd, entry->d_name, 0) != 0) {
            say_left(label, entry->d_name, quiet);
            clean = false;
        }
    }
    return clean;
}

static bool open_dir_checked(int32_t room_fd, const char *name, const ec_clean_cfg *cfg, int32_t *out_fd) {
    struct stat info;
    int32_t sub_fd = openat(room_fd, name, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
    if (sub_fd < 0) {
        if (errno != ENOENT) say_left("room", name, cfg->quiet);
        return false;
    }
    if (fstat(sub_fd, &info) != 0 || !age_owner_ok(&info, cfg)) {
        (void)close(sub_fd);
        return false;
    }
    *out_fd = sub_fd;
    return true;
}

static void remove_left_dir(int32_t room_fd, const char *name, const ec_clean_cfg *cfg) {
    int32_t sub_fd = -1;
    if (!open_dir_checked(room_fd, name, cfg, &sub_fd)) return;
    DIR *sub = fdopendir(sub_fd);
    if (sub == NULL) {
        (void)close(sub_fd);
        say_left("room", name, cfg->quiet);
        return;
    }
    bool clean = clean_dir_entries(sub, name, cfg->quiet);
    (void)closedir(sub);
    if (clean) (void)unlinkat(room_fd, name, AT_REMOVEDIR);
}

static void remove_left_file(int32_t room_fd, const char *name, const ec_clean_cfg *cfg) {
    struct stat info;
    int32_t file_fd = openat(room_fd, name, O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC);
    if (file_fd < 0) {
        if (errno != ENOENT) say_left("room", name, cfg->quiet);
        return;
    }
    bool drop = fstat(file_fd, &info) == 0 && S_ISREG(info.st_mode) && age_owner_ok(&info, cfg);
    (void)close(file_fd);
    if (drop) (void)unlinkat(room_fd, name, 0);
}

void ec_remove_run_dir(const char *dir, bool quiet) {
    static char parent[EC_PATH_ROOM];
    const char *slash = strrchr(dir, '/');
    size_t plen = slash != NULL ? (size_t)(slash - dir) : 0u;
    if (plen >= sizeof parent) return;
    if (slash == NULL) parent[0] = '.';
    else if (plen == 0u) parent[0] = '/';
    else memcpy(parent, dir, plen);
    parent[plen == 0u ? 1u : plen] = '\0';
    int32_t parent_fd = openat(AT_FDCWD, parent, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (parent_fd < 0) return;
    ec_clean_cfg cfg = {0, (uint32_t)geteuid(), false, quiet};
    remove_left_dir(parent_fd, slash != NULL ? slash + 1 : dir, &cfg);
    (void)close(parent_fd);
}

static void maybe_remove_left(int32_t scan_fd, const char *name, const ec_clean_cfg *cfg) {
    struct stat info;
    if (strncmp(name, "eventcopy-", 10u) != 0 || fstatat(scan_fd, name, &info, AT_SYMLINK_NOFOLLOW) != 0) return;
    if (S_ISDIR(info.st_mode)) remove_left_dir(scan_fd, name, cfg);
    else if (S_ISREG(info.st_mode)) remove_left_file(scan_fd, name, cfg);
    else say_left("room", name, cfg->quiet);
}

void ec_clear_room(const ec_options *opts) {
    if (opts->room == NULL || opts->room[0] == '\0') return;
    int32_t room_fd = openat(AT_FDCWD, opts->room, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (room_fd < 0) return;
    DIR *handle = fdopendir(room_fd);
    if (handle == NULL) {
        (void)close(room_fd);
        return;
    }
    ec_clean_cfg cfg = {ec_now_epoch(opts), (uint32_t)geteuid(), true, opts->quiet_stderr};
    int32_t scan_fd = dirfd(handle);
    struct dirent *entry;
    while ((entry = readdir(handle)) != NULL) maybe_remove_left(scan_fd, entry->d_name, &cfg);
    (void)closedir(handle);
}
