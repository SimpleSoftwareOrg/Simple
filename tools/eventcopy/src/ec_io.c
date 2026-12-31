#include "tools/eventcopy/src/ec_internal.h"
#include "tools/machinewatch/timerutil.h"

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "lib/io/posix_clock/posix_clock.h"
#include "lib/io/posix_fs/posix_fs.h"

static unsigned char json_arena_mem[EC_CHUNK];
static core_arena_t json_arena;
static unsigned char io_chunk[EC_CHUNK];

int32_t ec_in_fd(const ec_options *opts) { return opts->custom_fds ? opts->in_fd : STDIN_FILENO; }
int32_t ec_out_fd(const ec_options *opts) { return opts->custom_fds ? opts->out_fd : STDOUT_FILENO; }

void ec_hex_of(const uint8_t digest[SHA256_BYTES], char out[EC_HEX_BYTES]) {
    core_hex_write(out, digest, SHA256_BYTES);
    out[EC_BLOB_LEN] = '\0';
}

bool ec_hex_to_bytes(const char *hex, uint8_t out[SHA256_BYTES]) {
    return core_hex_read(out, core_str_from_cstr(hex), SHA256_BYTES);
}

static int cmp_blob(const void *left, const void *right) { return memcmp(left, right, SHA256_BYTES); }

void ec_blob_sort(ec_blob_list *list) {
    if (list->count > 1u) qsort(list->ids, list->count, SHA256_BYTES, cmp_blob);
}

bool ec_blob_contains(const ec_blob_list *list, const uint8_t target[SHA256_BYTES]) {
    return list->count > 0u && bsearch(target, list->ids, list->count, SHA256_BYTES, cmp_blob) != NULL;
}

static bool list_err(char *err, const char *msg) {
    if (err != NULL && err[0] == '\0') (void)snprintf(err, EC_ERR_ROOM, "%s", msg);
    return false;
}

static bool finish_blobs_scan(ec_blob_list *list, uint64_t total, char *err) {
    if (errno != 0) return list_err(err, "cannot read blobs directory");
    if (total > EC_MAX_BLOBS) {
        if (err != NULL) (void)snprintf(err, EC_ERR_ROOM, "too many blobs: %llu exceeds %u", (unsigned long long)total, (unsigned)EC_MAX_BLOBS);
        return false;
    }
    list->count = (uint32_t)total;
    return true;
}

static bool scan_blobs_dir(DIR *handle, const char *dir, ec_blob_list *list, char *err) {
    static char full[EC_PATH_ROOM];
    posix_fs_lstat_info info;
    uint8_t raw[SHA256_BYTES];
    uint64_t total = 0u;
    struct dirent *entry;
    errno = 0;
    while ((entry = readdir(handle)) != NULL) {
        if (!ec_hex_to_bytes(entry->d_name, raw) || !tk_join_path(dir, entry->d_name, full, sizeof full)) continue;
        if (posix_fs_lstat(full, &info) != POSIX_FS_LSTAT_REGULAR) continue;
        if (total < EC_MAX_BLOBS) memcpy(list->ids[total], raw, SHA256_BYTES);
        total++;
    }
    return finish_blobs_scan(list, total, err);
}

int32_t ec_list_blobs(const char *dir, ec_blob_list *list, char *err) {
    struct stat info;
    list->count = 0u;
    if (stat(dir, &info) != 0) return errno == ENOENT ? 0 : (list_err(err, "cannot read blobs directory") ? 0 : -1);
    if (!S_ISDIR(info.st_mode)) return 0;
    DIR *handle = opendir(dir);
    if (handle == NULL) {
        (void)list_err(err, "cannot read blobs directory");
        return -1;
    }
    bool good = scan_blobs_dir(handle, dir, list, err);
    (void)closedir(handle);
    if (!good) return -1;
    ec_blob_sort(list);
    return (int32_t)list->count;
}

bool ec_hash_fd(int32_t desc, uint64_t size, sha256_steps *steps) {
    uint64_t left = size;
    while (left > 0u) {
        size_t ask = left < EC_CHUNK ? (size_t)left : EC_CHUNK;
        ssize_t got = read(desc, io_chunk, ask);
        if (got < 0 && errno == EINTR) continue;
        if (got <= 0) return false;
        sha256_steps_add(steps, io_chunk, (size_t)got);
        left -= (uint64_t)got;
    }
    return true;
}

bool ec_hash_prefix(const char *path, uint64_t size, uint8_t digest[SHA256_BYTES]) {
    int32_t desc = open(path, O_RDONLY);
    if (desc < 0) return false;
    sha256_steps steps;
    sha256_steps_begin(&steps);
    bool read_ok = ec_hash_fd(desc, size, &steps);
    (void)close(desc);
    return sha256_steps_end(&steps, digest) && read_ok;
}

bool ec_parse_json(char *text, size_t len, const json_value_t **root) {
    size_t offset = 0;
    if (!core_arena_init(&json_arena, json_arena_mem, sizeof json_arena_mem)) return false;
    json_output_t out = {root, &offset};
    return json_parse(&json_arena, (core_str_t){text, len}, NULL, out) == JSON_OK && json_type(*root) == JSON_OBJECT;
}

bool ec_send_json(int32_t desc, core_buf_t *buf) {
    core_buf_put_char(buf, '\n');
    return !core_buf_overflow(buf) && tk_write_all(desc, core_buf_cstr(buf), core_buf_len(buf));
}

int64_t ec_now_epoch(const ec_options *opts) {
    posix_clock_t clk;
    if (opts->has_now) return opts->now_s;
    return posix_clock_init_real(&clk) ? posix_clock_utc_us(&clk) / 1000000 : 0;
}

void ec_now_stamp(const ec_options *opts, char out[32]) {
    if (!timerutil_format_utc(ec_now_epoch(opts), out)) out[0] = '\0';
}

bool ec_good_from_status(const char *home, char out[64]) {
    static char status_path[EC_PATH_ROOM];
    static char text[EC_LINE_ROOM];
    size_t len = 0;
    (void)snprintf(out, 64u, "never");
    if (!tk_join_path(home, "STATUS", status_path, sizeof status_path) ||
        !tk_read_text(status_path, text, sizeof text, &len)) return false;
    const char *cur = text;
    while ((cur = strstr(cur, "good=")) != NULL && cur != text && cur[-1] != ' ') cur++;
    if (cur == NULL) return false;
    size_t pos = 0;
    while (cur[5u + pos] != '\0' && !tk_is_ws(cur[5u + pos]) && pos + 1u < 64u) {
        out[pos] = cur[5u + pos];
        pos++;
    }
    out[pos] = '\0';
    return pos > 0u;
}
