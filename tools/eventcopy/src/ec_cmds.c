#include "tools/eventcopy/src/ec_internal.h"
#include "tools/machinewatch/childrun.h"
#include "lib/fmt/eutime/eutime.h"

#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

static volatile sig_atomic_t stop_sig;

static void on_term(int sig) { stop_sig = sig; }

typedef struct ec_join_cfg {
    ec_cmd_vec give_vec;
    ec_cmd_vec take_vec;
    int64_t seconds;
    uint32_t flags;
} ec_join_cfg;

static bool set_cmd_opt(const char *rest, ec_cmd_vec *vec, uint32_t *flags, uint32_t bit) {
    if ((*flags & bit) != 0u || !ec_split_cmd(rest, vec)) return false;
    *flags |= bit;
    return true;
}

static bool parse_signed_seconds(const char *rest, int64_t *out) {
    bool neg = rest[0] == '-';
    uint64_t val = 0u;
    if (!core_parse_u64(core_str_from_cstr(neg ? rest + 1 : rest), &val) || val > (uint64_t)INT64_MAX) return false;
    *out = neg ? -(int64_t)val : (int64_t)val;
    return true;
}

static bool apply_join_pair(const char *key, const char *rest, ec_join_cfg *cfg) {
    if (rest[0] == '\0') return false;
    if (strcmp(key, "give") == 0) return set_cmd_opt(rest, &cfg->give_vec, &cfg->flags, 1u);
    if (strcmp(key, "take") == 0) return set_cmd_opt(rest, &cfg->take_vec, &cfg->flags, 2u);
    if (strcmp(key, "seconds") == 0 && !(cfg->flags & 4u) && parse_signed_seconds(rest, &cfg->seconds)) {
        cfg->flags |= 4u;
        return true;
    }
    return false;
}

static bool apply_join_line(char *ptr, uint32_t lineno, ec_join_cfg *cfg, char *err) {
    char *sep = strchr(ptr, ' ');
    if (sep != NULL) {
        *sep = '\0';
        const char *rest = sep + 1;
        while (*rest == ' ') rest++;
        if (apply_join_pair(ptr, rest, cfg)) return true;
    }
    (void)snprintf(err, EC_ERR_ROOM, "line %u of the settings is wrong", lineno);
    return false;
}

static bool parse_join_buf(char *buf, size_t len, ec_join_cfg *cfg, char *err) {
    size_t start = 0;
    uint32_t lineno = 0;
    while (start < len) {
        const char *eol = memchr(buf + start, '\n', len - start);
        size_t end = eol != NULL ? (size_t)(eol - buf) : len;
        buf[end] = '\0';
        char *ptr = buf + start;
        while (*ptr == ' ' || *ptr == '\t') ptr++;
        start = eol != NULL ? end + 1u : len;
        lineno++;
        if (*ptr != '\0' && *ptr != '#' && !apply_join_line(ptr, lineno, cfg, err)) return false;
    }
    if ((cfg->flags & 3u) == 3u) return true;
    (void)snprintf(err, EC_ERR_ROOM, "the settings need a line give and a line take");
    return false;
}

static bool load_join_settings(const char *path, ec_join_cfg *cfg, char *err) {
    static char buf[EC_CHUNK];
    size_t len = 0;
    memset(cfg, 0, sizeof *cfg);
    cfg->seconds = EC_JOIN_DEFAULT;
    if (tk_read_text(path, buf, sizeof buf, &len)) return parse_join_buf(buf, len, cfg, err);
    (void)snprintf(err, EC_ERR_ROOM, "cannot read settings");
    return false;
}

int32_t ec_cmd_join(ec_options *opts) {
    static ec_join_cfg cfg;
    if (!load_join_settings(opts->settings, &cfg, opts->error)) {
        (void)fprintf(stderr, "eventcopy: %s\n", opts->error);
        return EC_USAGE;
    }
    stop_sig = 0;
    (void)signal(SIGTERM, on_term);
    uint64_t secs = cfg.seconds <= 0 ? 0u : (uint64_t)cfg.seconds;
    uint64_t limit = secs > UINT64_MAX / 1000u ? UINT64_MAX : secs * 1000u;
    childrun_pair pair = {cfg.give_vec.argv, cfg.take_vec.argv, limit, &stop_sig, false, NULL, NULL};
    int32_t code = childrun_pump(&pair);
    if (pair.timed_out) (void)fprintf(stderr, "eventcopy: not done within %lld seconds\n", (long long)cfg.seconds);
    return code;
}

bool ec_parse_most(const char *text, int64_t *out) {
    uint64_t val = 0;
    if (text == NULL || !core_parse_u64(core_str_from_cstr(text), &val) || val > (uint64_t)INT64_MAX) return false;
    *out = (int64_t)val;
    return true;
}

int32_t ec_cmd_age(ec_options *opts) {
    char good[64];
    int64_t good_s = 0;
    (void)ec_good_from_status(opts->folder, good);
    if (!eutime_utc_read(core_str_from_cstr(good), &good_s)) {
        (void)printf("old: no good copy yet in %s\n", opts->folder);
        return EC_FAILED;
    }
    int64_t age = ec_now_epoch(opts) - good_s;
    bool is_old = age > opts->most_age_s;
    (void)printf("%s: the last good copy is %lld seconds old\n", is_old ? "old" : "fresh", (long long)age);
    return is_old ? EC_FAILED : EC_DONE;
}

static uint32_t verify_all_blobs(const char *bl_dir, const ec_blob_list *blobs) {
    static char full[EC_PATH_ROOM];
    static char want_hex[EC_HEX_BYTES];
    uint32_t bad = 0;
    for (uint32_t idx = 0; idx < blobs->count; idx++) {
        uint64_t size = 0;
        uint8_t digest[SHA256_BYTES];
        ec_hex_of(blobs->ids[idx], want_hex);
        if (!tk_join_path(bl_dir, want_hex, full, sizeof full) || !tk_file_size(full, &size) ||
            !ec_hash_prefix(full, size, digest) || memcmp(digest, blobs->ids[idx], SHA256_BYTES) != 0) {
            bad++;
        }
    }
    return bad;
}

static bool open_check_copy(ec_options *opts, char bl_dir[EC_PATH_ROOM], ec_blob_list *blobs) {
    static char ev_path[EC_PATH_ROOM];
    struct stat info;
    (void)tk_join_path(opts->folder, "events.raw", ev_path, sizeof ev_path);
    if (stat(ev_path, &info) != 0 || !S_ISREG(info.st_mode)) {
        (void)printf("no copy in %s\n", opts->folder);
        return false;
    }
    (void)tk_join_path(opts->folder, "blobs", bl_dir, EC_PATH_ROOM);
    if (ec_list_blobs(bl_dir, blobs, opts->error) < 0) {
        if (!opts->quiet_stderr) (void)fprintf(stderr, "eventcopy: %s\n", opts->error);
        return false;
    }
    return true;
}

int32_t ec_cmd_check(ec_options *opts) {
    static char bl_dir[EC_PATH_ROOM];
    static ec_blob_list blobs;
    ec_proof proof;
    if (!open_check_copy(opts, bl_dir, &blobs)) return EC_FAILED;
    uint32_t bad = verify_all_blobs(bl_dir, &blobs);
    memset(&proof, 0, sizeof proof);
    bool has_prove = opts->prove != NULL && opts->prove[0] != '\0';
    if (has_prove) (void)ec_run_prove(opts->prove, opts->folder, &proof);
    if (proof.valid) {
        (void)printf("blobs=%u bad=%u records=%llu torn=%llu skipped=%llu digest=%s\n", blobs.count, bad,
                     (unsigned long long)proof.records, (unsigned long long)proof.torn,
                     (unsigned long long)proof.skipped, proof.digest);
    } else {
        (void)printf("blobs=%u bad=%u not proven\n", blobs.count, bad);
    }
    return (bad > 0u || (has_prove && !proof.valid)) ? EC_FAILED : EC_DONE;
}
