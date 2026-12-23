#include <limits.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "apps/factory/scan/scan_files.h"
#include "apps/factory/scan/scan_login.h"
#include "apps/factory/scan/scan_report.h"
#include "lib/io/posix_fs/posix_fs.h"

enum {
    SCAN_WORDS = 4,
    SCAN_KEY_WORD = 1,
    SCAN_PATCH_WORD = 2,
    SCAN_REPORT_WORD = 3,
    SCAN_THIRD_WORD = 4,
    SCAN_WORDS_THIRD = 5,
    SCAN_LOGIN_ONLY_WORDS = 3,
    SCAN_LOGIN_WORDS = 5,
    SCAN_LOGIN_WORDS_THIRD = 6,
    SCAN_LOGIN_FILE_WORD = 2,
    SCAN_LOGIN_PATCH_WORD = 3,
    SCAN_LOGIN_REPORT_WORD = 4,
    SCAN_LOGIN_THIRD_WORD = 5,
    SCAN_KEY_FILE_MAX = 8192
};

static const char scan_login_flag[] = "--agy-login";
static unsigned char scan_file[SCAN_BYTES_MAX + 1];
static scan_key scan_wanted;
static scan_tokens scan_login_set;
static scan_login_room scan_login_buf;
static scan_room scan_decoded;

static bool read_all(int descriptor, unsigned char *into, size_t cap, size_t *len) {
    size_t used = 0;
    while (used < cap) {
        ssize_t got = read(descriptor, into + used, cap - used);
        if (got < 0) return false;
        if (got == 0) break;
        used += (size_t)got;
    }
    *len = used;
    return used < cap;
}

static bool load(const char *path, size_t cap, size_t *len) {
    struct stat facts;
    int64_t opened = posix_fs_open_file(path);
    int descriptor;
    bool loaded;
    if (opened < 0 || opened > INT_MAX) return false;
    descriptor = opened & INT_MAX;
    loaded = fstat(descriptor, &facts) == 0 && S_ISREG(facts.st_mode) && read_all(descriptor, scan_file, cap, len);
    (void)close(descriptor);
    return loaded;
}

static uint8_t scan_patch(size_t len) {
    return scan_holds(&scan_wanted, scan_file, len) ? SCAN_FOUND : SCAN_CLEAN;
}

static uint8_t scan_one(const char *path, bool report) {
    size_t len = 0;
    if (!load(path, sizeof scan_file, &len)) return SCAN_UNCHECKED;
    return report ? scan_report(&scan_wanted, &scan_decoded, scan_file, len) : scan_patch(len);
}

static uint8_t scan_single(const char *path) {
    size_t len = 0;
    if (!load(path, sizeof scan_file, &len)) return SCAN_UNCHECKED;
    if (scan_is_patch(scan_file, len)) return scan_patch(len);
    return scan_report(&scan_wanted, &scan_decoded, scan_file, len);
}

static uint8_t scan_worse(uint8_t first, uint8_t second) {
    if (first == SCAN_FOUND || second == SCAN_FOUND) return SCAN_FOUND;
    return first == SCAN_CLEAN ? second : first;
}

static uint8_t scan_pair(const char *patch, const char *report) {
    if (strcmp(patch, report) == 0) return scan_single(patch);
    return scan_worse(scan_one(patch, false), scan_one(report, true));
}

static bool scan_has_login_flag(int32_t count, char *const *words, int32_t from) {
    for (int32_t idx = from; idx < count; idx++) {
        if (strcmp(words[idx], scan_login_flag) == 0) return true;
    }
    return false;
}

static uint8_t scan_login_patch(size_t len) {
    return scan_tokens_hold(&scan_login_set, scan_file, len) ? SCAN_FOUND : SCAN_CLEAN;
}

static uint8_t scan_login_one(const char *path, bool report) {
    size_t len = 0;
    if (!load(path, sizeof scan_file, &len)) return SCAN_UNCHECKED;
    return report ? scan_report_tokens(&scan_login_set, &scan_decoded, scan_file, len) : scan_login_patch(len);
}

static uint8_t scan_login_single(const char *path) {
    size_t len = 0;
    if (!load(path, sizeof scan_file, &len)) return SCAN_UNCHECKED;
    if (scan_is_patch(scan_file, len)) return scan_login_patch(len);
    return scan_report_tokens(&scan_login_set, &scan_decoded, scan_file, len);
}

static uint8_t scan_login_pair(const char *patch, const char *report) {
    if (strcmp(patch, report) == 0) return scan_login_single(patch);
    return scan_worse(scan_login_one(patch, false), scan_login_one(report, true));
}

static bool scan_login_open_file(const char *path) {
    size_t len = 0;
    if (!load(path, SCAN_LOGIN_FILE_MAX + 1u, &len)) {
        scan_login_buf.fault = len > SCAN_LOGIN_FILE_MAX ? SCAN_LOGIN_TOO_LONG : SCAN_LOGIN_NO_FILE;
        return false;
    }
    return scan_login_take(scan_file, len, &scan_login_buf, &scan_login_set);
}

static uint8_t scan_login_only(const char *path) {
    return scan_login_open_file(path) ? SCAN_CLEAN : scan_login_buf.fault;
}

static uint8_t scan_login_files(int32_t count, char *const *words) {
    uint8_t pair;
    if (count == SCAN_LOGIN_ONLY_WORDS) return scan_login_only(words[SCAN_LOGIN_FILE_WORD]);
    if (count != SCAN_LOGIN_WORDS && count != SCAN_LOGIN_WORDS_THIRD) return SCAN_UNCHECKED;
    if (!scan_login_open_file(words[SCAN_LOGIN_FILE_WORD])) return SCAN_UNCHECKED;
    pair = scan_login_pair(words[SCAN_LOGIN_PATCH_WORD], words[SCAN_LOGIN_REPORT_WORD]);
    return count == SCAN_LOGIN_WORDS ? pair : scan_worse(pair, scan_login_one(words[SCAN_LOGIN_THIRD_WORD], false));
}

static uint8_t scan_key_files(int32_t count, char *const *words) {
    size_t len = 0;
    uint8_t pair;
    if (count != SCAN_WORDS && count != SCAN_WORDS_THIRD) return SCAN_UNCHECKED;
    if (!load(words[SCAN_KEY_WORD], SCAN_KEY_FILE_MAX, &len)) return SCAN_UNCHECKED;
    if (!scan_key_take(scan_file, len, &scan_wanted)) return SCAN_UNCHECKED;
    pair = scan_pair(words[SCAN_PATCH_WORD], words[SCAN_REPORT_WORD]);
    return count == SCAN_WORDS ? pair : scan_worse(pair, scan_one(words[SCAN_THIRD_WORD], false));
}

uint8_t scan_files(int32_t count, char *const *words) {
    if (count < 2 || words == NULL) return SCAN_UNCHECKED;
    if (strcmp(words[SCAN_KEY_WORD], scan_login_flag) == 0) {
        return scan_has_login_flag(count, words, SCAN_LOGIN_FILE_WORD) ? SCAN_UNCHECKED : scan_login_files(count, words);
    }
    if (scan_has_login_flag(count, words, SCAN_KEY_WORD)) return SCAN_UNCHECKED;
    return scan_key_files(count, words);
}
