#include <limits.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "apps/factory/said/said_run.h"
#include "apps/factory/said/said_work.h"
#include "apps/factory/scan/scan_login.h"
#include "lib/fmt/sha256/sha256.h"
#include "lib/io/posix_fs/posix_fs.h"

enum { SAID_KEY_FILE_MAX = 8192, SAID_PATH_MAX = 512, SAID_DIGIT_BITS = 4, SAID_DIGIT_MASK = 15 };

static char said_file[SCAN_BYTES_MAX + 1];
static char said_list[SAID_LIST_MAX];
static scan_key said_key;
static scan_tokens said_tokens;
static scan_login_room said_login;
static said_work said_all;

static bool read_all(int descriptor, core_str_t *text) {
    size_t used = 0;
    while (used < sizeof said_file) {
        ssize_t got = read(descriptor, said_file + used, sizeof said_file - used);
        if (got < 0) return false;
        if (got == 0) break;
        used += (size_t)got;
    }
    *text = (core_str_t){said_file, used};
    return used < sizeof said_file;
}

static bool load(const char *path, core_str_t *text) {
    struct stat facts;
    int64_t opened = posix_fs_open_file(path);
    int descriptor;
    bool loaded;
    if (opened < 0 || opened > INT_MAX) return false;
    descriptor = opened & INT_MAX;
    loaded = fstat(descriptor, &facts) == 0 && S_ISREG(facts.st_mode) && read_all(descriptor, text);
    (void)close(descriptor);
    return loaded;
}

static bool load_key(const char *path) {
    core_str_t text;
    if (!load(path, &text) || text.len > SAID_KEY_FILE_MAX) return false;
    return scan_key_take((const unsigned char *)text.ptr, text.len, &said_key);
}

static bool load_login_file(const char *path) {
    core_str_t text;
    if (!load(path, &text) || text.len > SCAN_LOGIN_FILE_MAX) return false;
    return scan_login_take((const unsigned char *)text.ptr, text.len, &said_login, &said_tokens);
}

static bool open_said_work(const said_paths *paths, const said_list_head *head) {
    if (paths->agy_login) {
        if (!load_login_file(paths->key_file)) return false;
        said_begin_tokens(&said_all, &said_tokens, head);
        return true;
    }
    if (!load_key(paths->key_file)) return false;
    said_begin(&said_all, &said_key, head);
    return true;
}

static bool load_list(const char *path, said_list_head *head) {
    core_str_t text;
    if (!load(path, &text) || text.len > sizeof said_list || !said_list_open(text, head)) return false;
    memcpy(said_list, text.ptr, text.len);
    return true;
}

static bool is_named(core_str_t text, const char *hash) {
    uint8_t real[SHA256_BYTES];
    return sha256_of(text.ptr, text.len, real) && memcmp(real, hash, sizeof real) == 0;
}

static bool feed_chunk(const char *store, const char *hash) {
    static const char digits[] = "0123456789abcdef";
    static char path[SAID_PATH_MAX];
    core_buf_t name;
    core_str_t text;
    (void)core_buf_init(&name, path, sizeof path);
    core_buf_put_str(&name, core_str_from_cstr(store));
    core_buf_put_char(&name, '/');
    for (size_t index = 0; index < SAID_HASH_BYTES; index++) {
        unsigned char byte = (unsigned char)hash[index];
        core_buf_put_char(&name, digits[byte >> SAID_DIGIT_BITS]);
        core_buf_put_char(&name, digits[byte & SAID_DIGIT_MASK]);
    }
    if (core_buf_overflow(&name) || !load(path, &text) || !is_named(text, hash)) return false;
    said_feed(&said_all, text.ptr, text.len);
    return true;
}

bool said_run(const said_paths *paths, core_buf_t *into) {
    said_list_head head;
    if (!load_list(paths->list, &head) || !open_said_work(paths, &head)) return false;
    for (size_t index = 0; index < head.chunks; index++) {
        if (!feed_chunk(paths->store, said_list + SAID_LIST_HEAD + index * SAID_HASH_BYTES)) return false;
    }
    return said_finish(&said_all, into);
}
