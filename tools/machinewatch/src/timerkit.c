#include "tools/machinewatch/timerkit.h"

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "lib/base/core/parse.h"
#include "lib/io/posix_fs/posix_fs.h"

static unsigned char tk_chunk[TK_CHUNK];
static char tk_path_buf[TK_PATH_ROOM];

bool tk_is_ws(char byte) {
    return byte == ' ' || byte == '\t' || byte == '\n' || byte == '\r';
}

bool tk_is_digits(const char *text) {
    if (text[0] == '\0') return false;
    for (size_t idx = 0; text[idx] != '\0'; idx++) {
        if (!core_ascii_digit((unsigned char)text[idx])) return false;
    }
    return true;
}

bool tk_join_path(const char *dir, const char *name, char *out, size_t cap) {
    size_t dlen = strlen(dir);
    size_t nlen = strlen(name);
    bool slash = dlen > 0u && dir[dlen - 1u] != '/';
    if (dlen + (slash ? 1u : 0u) + nlen + 1u > cap) return false;
    memcpy(out, dir, dlen);
    size_t pos = dlen;
    if (slash) out[pos++] = '/';
    memcpy(out + pos, name, nlen + 1u);
    return true;
}

bool tk_mkdir_p(const char *path, uint32_t mode) {
    size_t len = strlen(path);
    if (len == 0u || len >= sizeof tk_path_buf) return false;
    memcpy(tk_path_buf, path, len + 1u);
    for (size_t idx = 1; idx < len; idx++) {
        if (tk_path_buf[idx] != '/') continue;
        tk_path_buf[idx] = '\0';
        if (mkdir(tk_path_buf, (mode_t)mode) != 0 && errno != EEXIST) return false;
        tk_path_buf[idx] = '/';
    }
    return mkdir(tk_path_buf, (mode_t)mode) == 0 || errno == EEXIST;
}

bool tk_file_size(const char *path, uint64_t *size_out) {
    struct stat info;
    if (stat(path, &info) != 0) return false;
    *size_out = (uint64_t)info.st_size;
    return true;
}

static ssize_t read_some(int32_t desc, void *data, size_t ask) {
    ssize_t got = -1;
    do {
        got = read(desc, data, ask);
    } while (got < 0 && errno == EINTR);
    return got;
}

bool tk_read_text(const char *path, char *buf, size_t cap, size_t *len_out) {
    int32_t desc = open(path, O_RDONLY);
    if (desc < 0) return false;
    size_t used = 0;
    ssize_t got = 1;
    while (got > 0 && used < cap) {
        got = read_some(desc, buf + used, cap - used);
        if (got > 0) used += (size_t)got;
    }
    (void)close(desc);
    if (got < 0) return false;
    bool whole = used < cap;
    if (!whole) used--;
    buf[used] = '\0';
    *len_out = used;
    if (!whole) errno = EFBIG;
    return whole;
}

bool tk_write_all(int32_t desc, const void *data, size_t len) {
    const unsigned char *bytes = (const unsigned char *)data;
    size_t sent = 0;
    while (sent < len) {
        ssize_t put = write(desc, bytes + sent, len - sent);
        if (put < 0 && errno == EINTR) continue;
        if (put <= 0) return false;
        sent += (size_t)put;
    }
    return true;
}

bool tk_read_exact(int32_t desc, void *data, size_t len) {
    unsigned char *bytes = (unsigned char *)data;
    size_t got_all = 0;
    while (got_all < len) {
        ssize_t got = read(desc, bytes + got_all, len - got_all);
        if (got < 0 && errno == EINTR) continue;
        if (got <= 0) return false;
        got_all += (size_t)got;
    }
    return true;
}

bool tk_copy_fd(int32_t src, int32_t dst, uint64_t count, bool has_count) {
    uint64_t left = count;
    while (!has_count || left > 0u) {
        size_t ask = has_count && left < TK_CHUNK ? (size_t)left : TK_CHUNK;
        ssize_t got = read_some(src, tk_chunk, ask);
        if (got == 0) return !has_count;
        if (got < 0 || !tk_write_all(dst, tk_chunk, (size_t)got)) return false;
        left -= has_count ? (uint64_t)got : 0u;
    }
    return true;
}

bool tk_replace_file(const char *path, const void *data, size_t len, bool do_sync) {
    int32_t nlen = snprintf(tk_path_buf, sizeof tk_path_buf, "%s.next", path);
    if (nlen < 0 || (size_t)nlen >= sizeof tk_path_buf) return false;
    int32_t desc = open(tk_path_buf, O_WRONLY | O_CREAT | O_TRUNC, 0600);
    if (desc < 0) return false;
    bool good = tk_write_all(desc, data, len) && (!do_sync || posix_fs_libc_fsync(desc) == 0);
    good = close(desc) == 0 && good && rename(tk_path_buf, path) == 0;
    if (!good) (void)unlink(tk_path_buf);
    return good;
}
